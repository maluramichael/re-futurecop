#include <chrono>
#include <cstdio>
#include <vector>

#include "core/os.h"
#include "platform/decoder_ffmpeg.h"
#include "platform/film.h"
#include "platform/film_sound_ffmpeg.h"

// macOS has no decoder for MPEG-1, so the program ffmpeg from the PATH decodes the film, one process for the pictures
// and one for the sound. Without it the films are skipped.
namespace fcop {
namespace {

// Size and pictures a second from the sequence header, the first bytes 00 00 01 B3 of the file.
bool read_header(const std::wstring& path, int& width, int& height, double& rate) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    std::vector<unsigned char> b(1 << 16);
    b.resize(std::fread(b.data(), 1, b.size(), f));
    std::fclose(f);
    constexpr double kRates[] = {0, 24000 / 1001.0, 24, 25, 30000 / 1001.0, 30, 50, 60000 / 1001.0, 60};
    for (std::size_t i = 0; i + 8 <= b.size(); ++i) {
        if (b[i] || b[i + 1] || b[i + 2] != 1 || b[i + 3] != 0xB3) continue;
        width = b[i + 4] << 4 | b[i + 5] >> 4;
        height = (b[i + 5] & 15) << 8 | b[i + 6];
        const int code = b[i + 7] & 15;
        rate = code <= 8 ? kRates[code] : 0;
        return width > 0 && height > 0 && rate > 0;
    }
    return false;
}

}  // namespace

struct Film::Graph {
    Graph(const std::string& file, int film_width, int film_height, double film_rate)
        : width(film_width),
          height(film_height),
          rate(film_rate),
          decoder(file, {"-an", "-f", "rawvideo", "-pix_fmt", "bgr0"}),
          picture(static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {}

    int width, height;
    double rate;
    Decoder decoder;
    std::unique_ptr<FilmSound> sound;  // null: the film was opened without
    std::chrono::steady_clock::time_point start;
    long long shown = 0;  // pictures read so far
    bool ended = false;
    std::vector<std::uint32_t> picture;

    double due() const {
        if (sound) return sound->seconds() * rate;
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() * rate;
    }
    // The next picture; at the end of the film the last one stays.
    void next() {
        std::vector<std::uint32_t> in(picture.size());
        ended = !decoder.read_all(in.data(), in.size() * sizeof(std::uint32_t));
        if (ended) return;
        picture.swap(in);
        ++shown;
    }
    void catch_up() {
        while (!ended && static_cast<double>(shown) <= due()) next();
    }
};

Film::Film(std::unique_ptr<Graph> graph) : graph_(std::move(graph)) {}

Film::~Film() = default;

std::unique_ptr<Film> Film::open(const std::wstring& path, bool with_sound, float volume) {
    int width = 0, height = 0;
    double rate = 0;
    if (!read_header(path, width, height, rate)) return nullptr;
    const std::string file = utf8(full_path(path));
    auto g = std::make_unique<Graph>(file, width, height, rate);
    if (!g->decoder.started()) return nullptr;
    if (with_sound) g->sound = std::make_unique<FilmSound>(file, volume);
    g->next();
    if (g->ended) return nullptr;
    g->start = std::chrono::steady_clock::now();
    if (g->sound) g->sound->start();
    return std::unique_ptr<Film>(new Film(std::move(g)));
}

bool Film::frame(Image& out) {
    Graph& g = *graph_;
    g.catch_up();
    out.width = g.width;
    out.height = g.height;
    out.pixels = g.picture;
    for (std::uint32_t& p : out.pixels) p &= 0xFFFFFF;
    return true;
}

Film::Sound Film::sound() const {
    return graph_->sound ? graph_->sound->given() : Sound{};
}

void Film::set_volume(float volume) {
    if (graph_->sound) graph_->sound->set_volume(volume);
}

bool Film::finished() {
    Graph& g = *graph_;
    g.catch_up();
    return g.ended && g.due() >= static_cast<double>(g.shown) && (!g.sound || g.sound->finished());
}

}  // namespace fcop

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <vector>

#include "core/os.h"
#include "platform/film.h"

extern char** environ;

// macOS has no decoder for MPEG-1, so the program ffmpeg from the PATH decodes the video into a pipe. Without it the
// films are skipped. ponytail: no sound, a decoder of our own would bring both.
namespace fcop {
namespace {

constexpr int kStallMs = 10 * 1000;  // the decoder delivers nothing for this long: the film is over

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
    int width = 0, height = 0;
    double rate = 0;
    pid_t decoder = 0;
    int pipe = -1;
    std::chrono::steady_clock::time_point start;
    long long shown = 0;  // pictures read so far
    bool ended = false;
    std::vector<std::uint32_t> picture;

    double due() const {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() * rate;
    }
    // The next picture; at the end of the film the last one stays.
    void next() {
        std::vector<std::uint32_t> in(picture.size());
        auto* bytes = reinterpret_cast<char*>(in.data());
        const std::size_t size = in.size() * sizeof(std::uint32_t);
        for (std::size_t at = 0; at < size;) {
            pollfd ready = {pipe, POLLIN, 0};
            if (::poll(&ready, 1, kStallMs) == 0) {
                ended = true;
                return;
            }
            const ssize_t n = ::read(pipe, bytes + at, size - at);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) {
                ended = true;
                return;
            }
            at += static_cast<std::size_t>(n);
        }
        picture.swap(in);
        ++shown;
    }
};

Film::Film(std::unique_ptr<Graph> graph) : graph_(std::move(graph)) {}

Film::~Film() {
    ::kill(graph_->decoder, SIGKILL);  // before the pipe goes, or it complains
    ::close(graph_->pipe);
    ::waitpid(graph_->decoder, nullptr, 0);
}

std::unique_ptr<Film> Film::open(const std::wstring& path, bool /*with_sound*/, float /*volume*/) {
    auto g = std::make_unique<Graph>();
    if (!read_header(path, g->width, g->height, g->rate)) return nullptr;
    int ends[2];
    if (::pipe(ends) != 0) return nullptr;
    ::fcntl(ends[0], F_SETFD, FD_CLOEXEC);
    ::fcntl(ends[1], F_SETFD, FD_CLOEXEC);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2(&actions, ends[1], 1);
    std::string file = utf8(full_path(path));
    std::vector<std::string> words = {"ffmpeg", "-v",       "error",    "-i",   file, "-an",
                                      "-f",     "rawvideo", "-pix_fmt", "bgr0", "-"};
    std::vector<char*> args;
    for (std::string& word : words) args.push_back(word.data());
    args.push_back(nullptr);
    const bool started = posix_spawnp(&g->decoder, "ffmpeg", &actions, nullptr, args.data(), environ) == 0;
    posix_spawn_file_actions_destroy(&actions);
    ::close(ends[1]);
    if (!started) {
        ::close(ends[0]);
        return nullptr;
    }
    g->pipe = ends[0];
    g->picture.resize(static_cast<std::size_t>(g->width) * static_cast<std::size_t>(g->height));
    auto film = std::unique_ptr<Film>(new Film(std::move(g)));
    film->graph_->next();
    if (film->graph_->ended) return nullptr;
    film->graph_->start = std::chrono::steady_clock::now();
    return film;
}

bool Film::frame(Image& out) {
    Graph& g = *graph_;
    while (!g.ended && static_cast<double>(g.shown) <= g.due()) g.next();
    out.width = g.width;
    out.height = g.height;
    out.pixels = g.picture;
    for (std::uint32_t& p : out.pixels) p &= 0xFFFFFF;
    return true;
}

Film::Sound Film::sound() const {
    return {};
}

void Film::set_volume(float /*volume*/) {}

bool Film::finished() {
    Graph& g = *graph_;
    while (!g.ended && static_cast<double>(g.shown) <= g.due()) g.next();
    return g.ended && g.due() >= static_cast<double>(g.shown);
}

}  // namespace fcop

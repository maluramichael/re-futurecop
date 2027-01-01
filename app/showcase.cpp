// The autopilot run as a video (playbook: autopilot video). The same routes and commands as the tests: Mission::command
// takes them, the picture is taken after the logic steps, so recording changes nothing about the run. The video shows
// no films, its sound is that of the missions: effects, radio and, unless left out, their music.
#include "showcase.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <stdexcept>

#include "core/os.h"
#include "data/font.h"
#include "data/mission_file.h"
#include "hud/hud.h"
#include "mission.h"
#include "platform/mixer.h"
#include "platform/window.h"
#include "re/video_recorder.h"
#include "stages.h"

#define ROUTE(n)                                     \
    extern const unsigned char futurecop_route##n[]; \
    extern const unsigned int futurecop_route##n##_size
ROUTE(0);
ROUTE(1);
ROUTE(2);
ROUTE(3);
ROUTE(4);
ROUTE(5);
ROUTE(6);
ROUTE(7);
ROUTE(8);
#undef ROUTE

namespace {

constexpr int kWidth = 1920, kHeight = 1080, kFps = 30, kRate = 48000;
constexpr double kStepsPerSecond = 37.5;  // of a mission: 8 ticks of 1/300 s each (app/mission.cpp)
constexpr int kCardPictures = 2 * kFps, kTailPictures = 5 * kFps;
// A screen saver or a locked session takes the Direct3D device away: the run waits, no picture gets lost.
constexpr int kDeviceTries = 600;  // one a second
constexpr float kText = 2.25f;     // the font at 1080 of 480 lines

std::vector<std::string> route_of(int stage) {
    const struct {
        const unsigned char* data;
        unsigned int size;
    } routes[] = {
        {futurecop_route0, futurecop_route0_size}, {futurecop_route1, futurecop_route1_size},
        {futurecop_route2, futurecop_route2_size}, {futurecop_route3, futurecop_route3_size},
        {futurecop_route4, futurecop_route4_size}, {futurecop_route5, futurecop_route5_size},
        {futurecop_route6, futurecop_route6_size}, {futurecop_route7, futurecop_route7_size},
        {futurecop_route8, futurecop_route8_size},
    };
    static_assert(sizeof(routes) / sizeof(routes[0]) == fcop::kStageCount, "a route for every stage");
    return {std::string(reinterpret_cast<const char*>(routes[stage].data), routes[stage].size)};
}

// Without empty lines and comments.
std::vector<std::string> commands(const std::vector<std::string>& text) {
    std::vector<std::string> out;
    for (const std::string& part : text) {
        std::size_t from = 0;
        while (from <= part.size()) {
            const std::size_t to = std::min(part.find('\n', from), part.size());
            std::string line = part.substr(from, to - from);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty() && line[0] != '#') out.push_back(line);
            from = to + 1;
        }
    }
    return out;
}

// What the caption says about a command; empty for one that only changes how the autopilot plays.
std::string describe(const std::string& line) {
    const std::string verb = line.substr(0, line.find(' '));
    if (verb == "goto") return "walking";
    if (verb == "drive") return "hovering";
    if (verb == "kill" || verb == "blast") return "destroying a target";
    if (verb == "clear") return "fighting";
    if (verb == "won") return "mission complete";
    if (verb != "hold") return {};
    if (line.find("action") != std::string::npos) return "using";
    if (line.find("hold none") == 0) return "waiting";
    return "moving";
}

std::string clock_text(double seconds) {
    const int s = static_cast<int>(seconds);
    char text[16];
    std::snprintf(text, sizeof(text), "%02d:%02d", s / 60, s % 60);
    return text;
}

class Recording {
public:
    Recording(fcop::Window& window, fcop::Font font, double speed)
        : window_(window), font_(std::move(font)), pacer_(speed * kStepsPerSecond / kFps) {
        fcop::Mixer::recording = &mixer_;
    }
    ~Recording() { fcop::Mixer::recording = nullptr; }
    Recording(const Recording&) = delete;
    Recording& operator=(const Recording&) = delete;

    bool open(const std::wstring& path) {
        re::VideoFormat format;
        format.width = kWidth;
        format.height = kHeight;
        format.fps = kFps;
        format.audio_rate = kRate;
        if (video_.open(fcop::utf8(path), format)) return true;
        why_ = video_.error();
        return false;
    }

    // Once per logic step of a mission.
    void step(const std::string& caption) {
        ++steps_;
        if (!why_.empty() || !pacer_.step()) return;
        fcop::Image picture;
        if (!grab(picture)) return;
        const float x = picture.width - (fcop::text_width(font_, caption) + 12) * kText;
        box(picture, static_cast<int>(x - 6 * kText), static_cast<int>(6 * kText), picture.width,
            static_cast<int>(24 * kText));
        fcop::draw_text(picture, font_, x, 10 * kText, kText, caption, 0xFFFFFFFF);
        put(picture, true);
        last_ = std::move(picture);
    }

    // Black with a title, silent: between the stages.
    void card(const std::string& title) {
        fcop::Image picture{kWidth, kHeight, std::vector<std::uint32_t>(std::size_t{kWidth} * kHeight, 0)};
        const float scale = 2 * kText;
        fcop::draw_text(picture, font_, (kWidth - fcop::text_width(font_, title) * scale) / 2,
                        kHeight / 2.0f - 8 * scale, scale, title, 0xFFFFFFFF);
        for (int i = 0; i < kCardPictures; ++i) put(picture, false);
    }

    // The last picture stays while what still sounds plays out, and until the radio has said everything.
    void tail() {
        for (int i = 0; (i < kTailPictures || mixer_.talking()) && why_.empty() && !last_.pixels.empty(); ++i)
            put(last_, true);
    }

    bool finish() {
        if (video_.finish()) return true;
        if (why_.empty()) why_ = video_.error();
        return false;
    }

    double seconds() const { return static_cast<double>(video_.frames()) / kFps; }
    double seconds_at_1x() const { return steps_ / kStepsPerSecond; }
    const std::string& error() const { return why_; }

private:
    static void box(fcop::Image& picture, int x0, int y0, int x1, int y1) {
        for (int y = std::max(y0, 0); y < std::min(y1, picture.height); ++y)
            for (int x = std::max(x0, 0); x < std::min(x1, picture.width); ++x) {
                std::uint32_t& p = picture.pixels[static_cast<std::size_t>(y) * picture.width + x];
                p = fcop::mix(p, 0xA0000000);
            }
    }

    bool grab(fcop::Image& out) {
        for (int i = 0; i < kDeviceTries; ++i) {
            if (!window_.pump()) break;
            if (window_.capture(out)) {
                if (out.width == kWidth && out.height == kHeight) return true;
                why_ = "the window is " + std::to_string(out.width) + "x" + std::to_string(out.height);
                return false;
            }
            Sleep(1000);
        }
        why_ = "no picture from Direct3D";
        return false;
    }

    void put(const fcop::Image& picture, bool sound) {
        if (!why_.empty()) return;
        samples_.assign(video_.samples_due() * 2, 0);
        if (sound) mixer_.render(samples_.data(), samples_.size() / 2);
        if (!video_.frame(picture.pixels.data(), picture.pixels.size() * sizeof(std::uint32_t), samples_.data()))
            why_ = video_.error();
    }

    fcop::Window& window_;
    fcop::Font font_;
    re::VideoPacer pacer_;
    fcop::Mixer mixer_{kRate, 0.3};  // the sum of all voices at full volume clips
    re::VideoRecorder video_;
    std::vector<std::int16_t> samples_;
    fcop::Image last_;
    std::string why_;
    long long steps_ = 0;
};

}  // namespace

int run_showcase(const Showcase& options, const fcop::GameData& game, void (*say)(const std::string&)) {
    // Which stages, with which lines.
    std::vector<int> stages;
    for (int i = 0; i < fcop::kStageCount; ++i)
        if (options.level.empty() || options.level == fcop::kStages[i].map) stages.push_back(i);
    if (!options.script.empty() && options.level.empty()) {
        say("-showcase-record with -script needs -level");
        return 2;
    }
    if (stages.empty() && options.script.empty()) {
        say("no route for the map " + fcop::utf8(options.level));
        return 2;
    }
    if (stages.empty()) stages.push_back(-1);  // a map without a route, with the lines of the script

    fcop::hud::Art art;
    if (!fcop::hud::load_art(fcop::load_mission(game.root + L"\\missions\\GlblData"), art)) {
        say("cannot read the font from GlblData");
        return 1;
    }
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"Future Cop: L.A.P.D.", kWidth, kHeight, black);
    Recording recording(window, std::move(art.font), options.speed);
    const std::wstring video = fcop::full_path(options.video);
    if (!recording.open(video)) {
        say("video: " + recording.error());
        return 2;
    }
    say(options.music ? "background music: of the missions" : "background music: left out");

    std::string chapters, helps;
    int helped = 0, code = 0;
    std::string end = "no mission";
    for (const int index : stages) {
        const fcop::Stage* stage = index < 0 ? nullptr : &fcop::kStages[index];
        const std::wstring map = stage ? stage->map : options.level;
        const std::string name = stage ? stage->name : fcop::utf8(map);
        Level level;
        const std::wstring error = load_level(game, map, level);
        if (!error.empty() || !Mission::has_player(level)) {
            say(fcop::utf8(error.empty() ? map + L" has no player" : error));
            code = 1;
            break;
        }
        if (!options.music) level.music.clear();
        const std::string title = stage ? "Mission " + std::to_string(stage->mission) + ": " + name : name;
        chapters += clock_text(recording.seconds()) + " " + title + "\n";
        say("showcase: " + title);
        recording.card(title);
        const int picked[3] = {stage ? stage->weapons[0] : 0, stage ? stage->weapons[1] : 0,
                               stage ? stage->weapons[2] : 0};
        Mission mission(window, std::move(level), false, say, fcop::loadout(picked), 0,
                        stage ? stage->difficulty : fcop::kNormal);

        const std::vector<std::string> lines = commands(options.script.empty() ? route_of(index) : options.script);
        std::size_t at = 0;
        std::string caption = title;
        mission.film([&] { recording.step(caption); }, 1);
        for (; at < lines.size() && recording.error().empty(); ++at) {
            const std::string& line = lines[at];
            const std::string what = describe(line);
            if (!what.empty())
                caption = name + "  " + std::to_string(at + 1) + "/" + std::to_string(lines.size()) + "  " + what;
            if (line == "tough") {
                ++helped;
                helps += title + ": no combat damage from line " + std::to_string(at + 1) + " on\n";
            }
            if (line == "where") {
                say(mission.where());
            } else if (!mission.command(line)) {
                say("failed: " + line + " " + mission.where());
                code = 2;
                break;
            }
        }
        end = title + (code ? ", stopped at line " + std::to_string(at + 1) : mission.won() ? ", won" : ", run ended");
        say("showcase end: " + name + " " + mission.where());
        recording.tail();
        if (code || !recording.error().empty()) break;
    }

    if (!recording.error().empty()) {
        say("video: " + recording.error());
        code = 2;
    }
    if (!recording.finish()) {
        say("video: " + recording.error());
        return 2;
    }

    const std::string notes = "Future Cop autopilot run, engine " FUTURECOP_VERSION "\nlength " +
                              clock_text(recording.seconds()) + " at speed " + std::to_string(options.speed) + ", " +
                              clock_text(recording.seconds_at_1x()) + " of play\nend: " + end +
                              "\nhelps: " + std::to_string(helped) + "\n" + helps + "\n" + chapters;
    const std::wstring::size_type dot = video.rfind(L'.');
    const std::wstring beside = video.substr(0, dot) + L".txt";
    if (FILE* f = _wfopen(beside.c_str(), L"wb")) {
        std::fwrite(notes.data(), 1, notes.size(), f);
        std::fclose(f);
    } else {
        say("cannot write " + fcop::utf8(beside));
        code = 2;
    }
    say("video: " + fcop::utf8(video) + " " + clock_text(recording.seconds()));
    return code;
}

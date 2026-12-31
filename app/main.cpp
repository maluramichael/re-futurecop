// futurecop.exe [switches], started without any it uses the data next to it and opens the menu.
//   -data <folder>     folder with the game data, default: data= in futurecop.ini, else the folder of the exe
//   -level <file>      developer: the ground of one mission file (M2C is the first) with a free camera: W A S D
//                      move, E and Q up and down, arrows or left drag look around, Shift faster, Escape ends
//   -model <number>    developer, with -level: only this model (Cobj) of the mission, at the origin; Enter or
//                      space shows the next one
//   -time <seconds>    developer, with -level: the animations start this far in
//   -camera <x,y,z,yaw,pitch[,fov]>  where the free camera starts (cells, degrees), default: above the middle of the
//                             map with a vertical field of view of 60
//   -play              developer, with -level: play the mission without the menu
//   -opponent <0-9>    developer, with -play: the level of the opponent in Precinct Assault
//   -controls <kind>   modern or original (controls=original in futurecop.ini)
//   -skipintro         no legal notice, logo or intro film (skip_intro=1 in futurecop.ini)
//   -res <W>x<H>       size of the window
//   -fullscreen        borderless on the current monitor (Alt+Enter toggles)
//   -windowed          in a window
//   -integer           scale by whole numbers only
//   -borders <kind>    blur or black
//   -cheats            the menu behind F10 has a teleporter into every level (cheats=1 in futurecop.ini)
//   -menukey <F1-F12>  the key of that menu (menu_key= in futurecop.ini)
//   -background        window off all screens, no focus, no sound, no message boxes, futurecop.ini not read but for
//   data= -script <file>     play the inputs in the file and end (implies -background), one command per line:
//                      wait <ms> | heard <film> <seconds> (waits for so much sound of that film, or the
//                      menu) | click <x> <y> | key <name> (down and up) | keydown <name> | keyrepeat <name> |
//                      keyup <name>, name one of escape enter space tab up down left right pageup pagedown f1 to f12,
//                      | shot <file.bmp> | quit |
//                      litshot <file.bmp> (as shot, but waits for a picture that is not black), # begins a
//                      comment line, with -level
//                      also camera <x> <y> <z> <yaw> <pitch>, in a mission also hold <buttons> <steps> (forward,
//                      back, left, right, jump, action, jinkleft, jinkright, transform, view, map, gun, heavy,
//                      special, target, none, joined with +), goto <x> <z>, kill <actor> (turns, locks on and fires
//                      until it is gone), blast <actor> (with the heavy weapon too), drive <x> <z> (a hover, straight
//                      on), clear <steps> (fights until nobody is in sight for so long), thrift (from here on it
//                      fires only with a clear line), won (fails unless the mission is won), place <x> <z> (puts the
//                      walker there, also where no way leads), radio <stream> (asks for that radio message), die
//                      (armour to zero), film <steps> <folder> (from here on a picture every so many steps into the
//                      folder) and where; through the menu also mission (waits until the chosen mission runs)
//   -showcase-record <file.mp4>  the autopilot run as a video of 1920x1080, unseen, needs ffmpeg in PATH: every
//                      mission with its route (app/stages.h), or with -level only that map, or with -level and
//                      -script the lines of that file (implies -background). Beside the video a .txt with its notes
//   -showcase-speed <n>  the video runs that much faster, 1 to 1000
//   -showcase-nomusic  no background music in the video
//   -shot <file.bmp>   write the first picture to a BMP and end (implies -background)
//   -quit              end after the first picture
// Unseen the menu behind F10 (internal_menu.h) stays shut, only a test opens it with FUTURECOP_MENU_TEST=1.
// Exit codes: 0 ok, 1 game data unusable, 2 window, renderer, output or script failed.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/background.h"
#include "core/os.h"
#include "core/settings.h"
#include "data/game_data.h"
#include "data/menu_art.h"
#include "data/mission_file.h"
#include "data/scene.h"
#include "data/terrain.h"
#include "flow/flow.h"
#include "flow/start_log.h"
#include "internal_menu.h"
#include "mission.h"
#include "platform/controls.h"
#include "platform/controls_file.h"
#include "platform/film.h"
#include "platform/sound.h"
#include "platform/terrain_view.h"
#include "platform/window.h"
#include "re/key_names.h"
#include "re/log.h"
#include "re/user_dir.h"
#include "showcase.h"
#include "system.h"

namespace {

std::wstring settings_path() {
    return fcop::wide(re::data_file(fcop::kAppId, fcop::utf8(fcop::exe_folder()), "futurecop.ini"));
}

// The loading picture stays at least this long.
constexpr DWORD kLoadingMs = 1500;

void say(const std::string& line) {
    re::log_line("%s", line.c_str());  // goes to the debugger on Windows, to stderr elsewhere
#ifdef _WIN32
    std::fprintf(stderr, "%s\n", line.c_str());
#endif
}

// A message the log already has.
int stop(int code, const std::wstring& message) {
    if (!fcop::background_mode()) show_message(nullptr, message, true);
    return code;
}

int fail(int code, const std::wstring& message) {
    say(fcop::utf8(message));
    return stop(code, message);
}

// The largest whole multiple of the menu that fits the work area with the window frame.
SIZE default_size() {
    const SIZE room = largest_window();
    const int n = std::max(1, static_cast<int>(std::min(room.cx / fcop::kMenuWidth, room.cy / fcop::kMenuHeight)));
    return {n * fcop::kMenuWidth, n * fcop::kMenuHeight};
}

// At most a few pixels above near black.
bool black(const fcop::Image& frame) {
    return std::count_if(frame.pixels.begin(), frame.pixels.end(), [](uint32_t p) {
               return (p & 0xFF) > 40 || ((p >> 8) & 0xFF) > 40 || ((p >> 16) & 0xFF) > 40;
           }) <= 1000;
}

struct Script {
    std::deque<std::string> lines;
    fcop::Camera* camera = nullptr;  // -level only
    Mission* mission = nullptr;      // while one is played
    bool mission_won = false;        // one was, and the menu follows
    bool part_won = false;           // without the menu: the first part of mission 7 was won, the second one runs
    bool part_two = false;           // of mission 7, its second map is being loaded
    fcop::Pause wait;
    std::function<bool(const std::string&, float)> heard;  // only where films play

    bool load(const std::wstring& path) {
        FILE* f = _wfopen(path.c_str(), L"rb");
        if (!f) return false;
        std::string line;
        for (int c; (c = std::fgetc(f)) != EOF;) {
            if (c == '\n') {
                lines.push_back(line);
                line.clear();
            } else if (c != '\r') {
                line += static_cast<char>(c);
            }
        }
        lines.push_back(line);
        std::fclose(f);
        return true;
    }

    // Every so many steps of the mission a picture into the folder, numbered from 0.
    void film(fcop::Window& window, const std::wstring& folder, int every) {
        const std::wstring into = fcop::full_path(folder);
        mission->film(
            [&window, into, number = 0]() mutable {
                char name[16];
                std::snprintf(name, sizeof(name), "\\%06d.bmp", number++);
                fcop::Image frame;
                if (window.capture(frame)) fcop::save_bmp(into + fcop::wide(name), frame);
            },
            every);
    }

    // Runs the next command through the same messages the player's mouse and keys send. 0 go on, 1 end, 2 error.
    int step(fcop::Window& window) {
        if (wait.running(GetTickCount())) return 0;
        while (!lines.empty() && (lines.front().empty() || lines.front()[0] == '#')) lines.pop_front();
        if (lines.empty()) return 1;
        const std::string line = lines.front();
        lines.pop_front();
        if (line == "quit") return 1;
        if (waits(line)) return 0;
        const int done = mission ? mission_line(line, window) : -1;
        return done >= 0 ? done : window_line(line, window);
    }

    // A line that waits for the game: put back until it has come, or dropped. false for every other line.
    bool waits(const std::string& line) {
        char word[64] = {};
        float seconds = 0;
        // A loaded machine gets to a film late, so a fixed wait would end before its sound.
        if (heard && std::sscanf(line.c_str(), "heard %63s %f", word, &seconds) == 2) {
            if (!heard(word, seconds)) lines.push_front(line);
            return true;
        }
        // Through the menu: waits for the mission behind the loading picture. A won mission is already gone when the
        // route asks for it.
        // The lines after the first part of mission 7 are for the second one.
        if (!mission && part_two) {
            lines.push_front(line);
            return true;
        }
        if (line == "mission") {
            if (!mission) lines.push_front(line);
            return true;
        }
        if (!mission && mission_won && line == "won") return true;
        if (mission && part_won && line == "won") {
            part_won = false;
            return true;
        }
        return false;
    }

    // A command of the mission: 0 done, 2 failed, -1 no such command.
    int mission_line(const std::string& line, fcop::Window& window) {
        int x = 0, y = 0;
        char word[64] = {};
        float east = 0, north = 0;
        int heading = -1;
        if (Mission::is_command(line)) {
            if (mission->command(line)) return 0;
            say("failed: " + line + " " + mission->where());
            return 2;
        }
        if (std::sscanf(line.c_str(), "place %f %f %d", &east, &north, &heading) >= 2) {
            mission->place(east, north, heading);
        } else if (std::sscanf(line.c_str(), "radio %63s", word) == 1) {
            if (!mission->radio(word)) return 2;
        } else if (std::sscanf(line.c_str(), "film %d %n", &x, &y) == 1 && x > 0 && line[y]) {
            film(window, fcop::wide(line.c_str() + y), x);
        } else if (line == "die") {
            mission->die();
        } else if (line == "boost") {
            mission->boost();
        } else if (line == "where") {
            say(mission->where());
        } else {
            return -1;
        }
        return 0;
    }

    // A command of the camera, the clock, the mouse, the keys or the pictures: 0 done, 2 failed or unknown.
    int window_line(const std::string& line, fcop::Window& window) {
        int x = 0, y = 0;
        char word[64] = {}, name[16] = {};
        fcop::Camera c;
        if (camera && std::sscanf(line.c_str(), "camera %f %f %f %f %f", &c.x, &c.y, &c.z, &c.yaw, &c.pitch) == 5) {
            *camera = c;
        } else if (std::sscanf(line.c_str(), "wait %d", &x) == 1) {
            wait = {GetTickCount(), static_cast<DWORD>(std::max(x, 0))};
        } else if (std::sscanf(line.c_str(), "click %d %d", &x, &y) == 2) {
            const POINT at = window.to_client(x, y);
            for (const auto type : {fcop::Input::Move, fcop::Input::Press, fcop::Input::Release})
                window.post_mouse(type, at);
        } else if (std::sscanf(line.c_str(), "%15s %15s", word, name) == 2 && std::strncmp(word, "key", 3) == 0) {
            const std::string kind = word;
            const int vk = re::key_from_name(name);
            if (!vk || (kind != "key" && kind != "keydown" && kind != "keyrepeat" && kind != "keyup")) return 2;
            if (kind != "keyup") window.post_key(vk, true, kind == "keyrepeat");
            if (kind == "key" || kind == "keyup") window.post_key(vk, false);
        } else if (line.rfind("shot ", 0) == 0 || line.rfind("litshot ", 0) == 0) {
            fcop::Image frame;
            if (!window.capture(frame)) return 2;
            // A film starts black and on a loaded machine its first frame is late: try again with the next one.
            if (line[0] == 'l' && black(frame)) {
                lines.push_front(line);
                return 0;
            }
            if (!fcop::save_bmp(fcop::full_path(fcop::wide(line.c_str() + line.find(' ') + 1)), frame)) return 2;
        } else {
            return 2;
        }
        return 0;
    }
};

struct Options {
    std::wstring data, shot, script, borders, level, record;
    double speed = 1;
    bool nomusic = false;
    bool has_camera = false;
    int model = -1;
    float time = 0;
    fcop::Camera camera;
    bool background = false, quit = false, skip_intro = false, integer = false, play = false, cheats = false;
    int menu_key = 0;  // 0: as in futurecop.ini
    std::wstring controls;
    bool has_weapons = false;
    int weapons[fcop::kWeapons] = {};  // as the menu counts them
    int opponent = 0;                  // the level of Sky Captain
    int difficulty = -1;               // -1: as chosen in the menu, else normal
    int fullscreen = -1;               // -1: as in futurecop.ini
    int width = 0, height = 0;
};

// false with the offending argument in bad.
bool parse(const std::vector<std::wstring>& args, Options& o, std::wstring& bad) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::wstring& arg = args[i];
        const bool more = i + 1 < args.size();
        bad = arg;
        if (arg == L"-data" && more) {
            o.data = args[++i];
        } else if (arg == L"-level" && more) {
            o.level = args[++i];
        } else if (arg == L"-play") {
            o.play = true;
        } else if (arg == L"-controls" && more) {
            o.controls = args[++i];
            if (o.controls != L"modern" && o.controls != L"original") return false;
        } else if (arg == L"-opponent" && more) {
            if (swscanf_s(args[++i].c_str(), L"%d", &o.opponent) != 1 || o.opponent < 0 || o.opponent > 9) return false;
        } else if (arg == L"-difficulty" && more) {
            if (swscanf_s(args[++i].c_str(), L"%d", &o.difficulty) != 1 || o.difficulty < 0 || o.difficulty > 2)
                return false;
        } else if (arg == L"-weapons" && args.size() - i > fcop::kWeapons) {
            for (int& w : o.weapons)
                if (swscanf_s(args[++i].c_str(), L"%d", &w) != 1 || w < 0 || w >= fcop::kChoices) return false;
            o.has_weapons = true;
        } else if (arg == L"-model" && more) {
            if (swscanf_s(args[++i].c_str(), L"%d", &o.model) != 1 || o.model < 0) return false;
        } else if (arg == L"-time" && more) {
            if (swscanf_s(args[++i].c_str(), L"%f", &o.time) != 1 || !(o.time >= 0)) return false;
        } else if (arg == L"-camera" && more) {
            fcop::Camera& c = o.camera;
            const int read =
                swscanf_s(args[++i].c_str(), L"%f,%f,%f,%f,%f,%f", &c.x, &c.y, &c.z, &c.yaw, &c.pitch, &c.fov);
            if (read < 5 || !(c.fov > 0 && c.fov < 180)) return false;
            o.has_camera = true;
        } else if (arg == L"-shot" && more) {
            o.shot = args[++i];
            o.background = o.quit = true;
        } else if (arg == L"-script" && more) {
            o.script = args[++i];
            o.background = true;
        } else if (arg == L"-showcase-record" && more) {
            o.record = args[++i];
            o.background = true;
        } else if (arg == L"-showcase-speed" && more) {
            if (swscanf_s(args[++i].c_str(), L"%lf", &o.speed) != 1 || !(o.speed >= 1 && o.speed <= 1000)) return false;
        } else if (arg == L"-showcase-nomusic") {
            o.nomusic = true;
        } else if (arg == L"-background") {
            o.background = true;
        } else if (arg == L"-quit") {
            o.quit = true;
        } else if (arg == L"-skipintro") {
            o.skip_intro = true;
        } else if (arg == L"-integer") {
            o.integer = true;
        } else if (arg == L"-cheats") {
            o.cheats = true;
        } else if (arg == L"-menukey" && more) {
            if (swscanf_s(args[++i].c_str(), L"F%d", &o.menu_key) != 1 || o.menu_key < 1 || o.menu_key > 12)
                return false;
        } else if (arg == L"-fullscreen") {
            o.fullscreen = 1;
        } else if (arg == L"-windowed") {
            o.fullscreen = 0;
        } else if (arg == L"-borders" && more) {
            o.borders = args[++i];
            if (o.borders != L"blur" && o.borders != L"black") return false;
        } else if (arg == L"-res" && more) {
            if (swscanf_s(args[++i].c_str(), L"%dx%d", &o.width, &o.height) != 2 || o.width <= 0 || o.height <= 0)
                return false;
        } else {
            return false;
        }
    }
    return true;
}

// Window options and size from the command line, else from futurecop.ini.
// settings has to outlive the window: the key of the performance display changes it.
SIZE window_setup(const Options& o, fcop::Settings& settings, fcop::WindowOptions& view) {
    say("step: opening the window");
    view.performance = settings.performance;
    view.performance_corner = settings.performance_corner;
    view.performance_changed = [&settings](re::perf::Level level) {
        settings.performance = level;
        const std::wstring ini = settings_path();
        const std::wstring name = fcop::wide(re::perf::kLevelNames[static_cast<int>(level)]);
        if (!fcop::save_value(ini, fcop::wide(re::perf::kLevelKey), name)) say("cannot write " + fcop::utf8(ini));
    };
    view.integer_scale = o.integer || settings.integer_scale;
    view.blur_borders = o.borders.empty() ? settings.blur_borders : o.borders == L"blur";
    view.fullscreen = o.fullscreen < 0 ? settings.fullscreen : o.fullscreen == 1;
    SIZE size = {o.width ? o.width : settings.width, o.height ? o.height : settings.height};
    if (size.cx <= 0 || size.cy <= 0) size = o.background ? SIZE{fcop::kMenuWidth, fcop::kMenuHeight} : default_size();
    return size;
}

// -shot: the first picture. false when it was asked for and cannot be written.
bool save_shot(fcop::Window& window, const Options& o) {
    fcop::Image frame;
    return o.shot.empty() || (window.capture(frame) && fcop::save_bmp(o.shot, frame));
}

bool original_controls(const Options& o, const fcop::Settings& settings) {
    return o.controls.empty() ? settings.original_controls : o.controls == L"original";
}

// The keys and buttons of the original, with what the player chose there. A broken file changes nothing.
fcop::Bindings original_layout(const fcop::GameData& game) {
    try {
        if (const auto chosen = fcop::load_controls(game.root + L"\\controls.txt")) return *chosen;
    } catch (const std::runtime_error& e) {
        say(e.what());
    }
    return fcop::layout_bindings(fcop::Layout::Original);
}

// original: from original_layout().
fcop::Bindings bindings(const Options& o, const fcop::Settings& settings, const fcop::Bindings& original) {
    return original_controls(o, settings) ? fcop::bindings_of(settings, original)
                                          : fcop::bindings_of(settings, fcop::Layout::Modern);
}

// The weapons of player 1: from the command line, else the choice of the menu.
fcop::Loadout weapons(const Options& o, const fcop::Choice& choice) {
    // Not as one conditional expression: the compiler of the XP build turns the arrays into pointers there.
    if (o.has_weapons) return fcop::loadout(o.weapons);
    return fcop::loadout(choice.weapon[0]);
}

// Of player 1: from the command line, else the choice of the menu.
int difficulty(const Options& o, const fcop::Choice& choice) {
    return o.difficulty >= 0 ? o.difficulty : choice.difficulty[0];
}

// -level -play: the mission itself, without the menu.
int run_play(const Options& o, const fcop::GameData& game, fcop::Settings& settings) {
    Level level;
    const std::wstring error = load_level(game, o.level, level);
    if (!error.empty()) return fail(1, error);
    if (!Mission::has_player(level)) return fail(2, o.level + L" has no player");
    Script script;
    if (!o.script.empty() && !script.load(o.script)) return fail(2, L"Cannot read " + o.script);

    fcop::WindowOptions view;
    const SIZE size = window_setup(o, settings, view);
    const fcop::Image black{fcop::kMenuWidth, fcop::kMenuHeight,
                            std::vector<uint32_t>(static_cast<size_t>(fcop::kMenuWidth) * fcop::kMenuHeight, 0)};
    fcop::Window window(L"Future Cop: L.A.P.D.", size.cx, size.cy, black, view);
    const fcop::Bindings original = original_layout(game);
    std::wstring name = o.level;
    const auto start = [&](Level next) {
        auto made = std::make_unique<Mission>(window, std::move(next), original_controls(o, settings), say,
                                              weapons(o, {}), o.opponent, difficulty(o, {}));
        made->set_controls(bindings(o, settings, original));
        made->set_volumes(fcop::volumes_of(settings));
        return made;
    };
    auto mission = start(std::move(level));
    script.mission = mission.get();
    if (!save_shot(window, o)) return fail(2, L"Cannot write " + o.shot);
    DWORD last = GetTickCount();
    while (window.pump()) {
        const std::vector<fcop::Input> inputs = window.take_input();
        if (std::any_of(inputs.begin(), inputs.end(),
                        [](const fcop::Input& in) { return in.type == fcop::Input::Escape; }))
            break;
        const DWORD now = GetTickCount();
        // A script moves the player only through its own commands.
        if (o.script.empty()) mission->update(fcop::passed_ms(now, last), inputs, !o.background);
        last = now;
        window.present();
        // Without the menu there is nothing to go back to.
        // The second part of mission 7 takes over; what has been found goes along.
        if (const fcop::MissionFiles* next = mission->won() ? fcop::second_part(name) : nullptr) {
            bool found[3];
            for (int i = 0; i < 3; ++i) found[i] = mission->found(i);
            Level second;
            name = next->container;
            const std::wstring failed = load_level(game, name, second);
            if (!failed.empty()) return fail(1, failed);
            mission.reset();
            mission = start(std::move(second));
            mission->secrets(found);
            script.mission = mission.get();
            script.part_won = true;
        }
        if (o.quit || (mission->precinct() ? mission->leaving() : mission->won())) break;
        if (!o.script.empty()) {
            const int result = script.step(window);
            if (result == 2) return fail(2, L"Script failed: " + o.script);
            if (result == 1) break;
        }
        Sleep(10);
    }
    return 0;
}

// -level: one mission's ground and actors with a free camera.
int run_level(const Options& o, const fcop::GameData& game, fcop::Settings& settings) {
    Level level;
    const std::wstring error = load_level(game, o.level, level);
    if (!error.empty()) return fail(1, error);
    fcop::Terrain& terrain = level.terrain;
    say("level " + fcop::utf8(o.level) + ": " + std::to_string(terrain.pieces) + " pieces, " +
        std::to_string(terrain.faces) + " faces, " + std::to_string(terrain.width) + "x" +
        std::to_string(terrain.depth) + " cells");

    const fcop::Scene& scene = level.scene;
    std::map<int, int> classes;
    for (const fcop::Actor& a : scene.actors) ++classes[a.kind];
    say("level " + fcop::utf8(o.level) + ": " + std::to_string(scene.models.size()) + " models, " +
        std::to_string(scene.actors.size()) + " actors, " + std::to_string(scene.instances.size()) + " placed");
    for (const auto& [kind, count] : classes) {
        const char* name = fcop::class_name(kind);
        say("class " + std::to_string(kind) + " (" + (name ? name : "unknown") + "): " + std::to_string(count));
    }

    // -model: one model alone, on no ground but with the mission's textures.
    fcop::Terrain bare;
    bare.pages = terrain.pages;
    auto shown = scene.models.end();
    if (o.model >= 0) {
        shown = scene.models.find(static_cast<std::uint32_t>(o.model));
        if (shown == scene.models.end()) return fail(2, L"The mission has no model " + std::to_wstring(o.model));
    }

    // South of the middle, looking north and down; a single model from close by.
    fcop::Camera camera{terrain.width / 2.0f, 24, -terrain.depth / 2.0f - 30, 0, -40};
    if (o.model >= 0) camera = {0, 1.5f, -3, 0, -20};
    if (o.has_camera) camera = o.camera;
    Script script;
    script.camera = &camera;
    if (!o.script.empty() && !script.load(o.script)) return fail(2, L"Cannot read " + o.script);

    fcop::WindowOptions view;
    const SIZE size = window_setup(o, settings, view);
    const fcop::Image black{fcop::kMenuWidth, fcop::kMenuHeight,
                            std::vector<uint32_t>(static_cast<size_t>(fcop::kMenuWidth) * fcop::kMenuHeight, 0)};
    fcop::Window window(L"Future Cop: L.A.P.D.", size.cx, size.cy, black, view);
    const fcop::TerrainView view_of_level(window.device(), o.model >= 0 ? bare : terrain);
    fcop::SceneMesh still, moving, sorted;
    const DWORD start = GetTickCount();
    const auto animate = [&] {
        const float time = o.time + (o.script.empty() && o.shot.empty() ? (GetTickCount() - start) / 1000.0f : 0);
        if (o.model < 0) {
            fcop::animate_terrain(terrain, time);
            moving = fcop::scene_mesh(scene, true, time, camera);
            fcop::cover_standing(moving, sorted, camera);
        } else {
            moving = {};
            fcop::add_model(moving, shown->second, {}, time, camera);
        }
    };
    if (o.model < 0) still = fcop::scene_mesh(scene, false, 0, camera, &sorted);
    animate();
    window.set_scene([&](int width, int height) { return view_of_level.draw(width, height, camera, &still, &moving); });

    if (!save_shot(window, o)) return fail(2, L"Cannot write " + o.shot);
    DWORD last = GetTickCount();
    bool dragging = false;
    int drag_x = 0, drag_y = 0;
    while (window.pump()) {
        float turn = 0, tilt = 0;
        bool leave = false;
        for (const fcop::Input& in : window.take_input()) {
            if (in.type == fcop::Input::Escape) leave = true;
            if (in.type == fcop::Input::Confirm && o.model >= 0) {
                if (++shown == scene.models.end()) shown = scene.models.begin();
                say("model " + std::to_string(shown->first));
            }
            if (in.type == fcop::Input::Press) dragging = true;
            if (in.type == fcop::Input::Release) dragging = false;
            if (in.type == fcop::Input::Move && dragging) {
                turn += (in.x - drag_x) * 0.3f;
                tilt -= (in.y - drag_y) * 0.3f;
            }
            if (in.type == fcop::Input::Move || in.type == fcop::Input::Press || in.type == fcop::Input::Release) {
                drag_x = in.x;
                drag_y = in.y;
            }
        }
        if (leave) break;
        const DWORD now = GetTickCount();
        const float seconds = std::min(0.1f, fcop::passed_ms(now, last) / 1000.0f);
        last = now;
        const auto axis = [&window](int plus, int minus) {
            return static_cast<float>(window.held(plus)) - static_cast<float>(window.held(minus));
        };
        const float step = (window.held(VK_SHIFT) ? 48.0f : 16.0f) * seconds, swing = 90.0f * seconds;
        fcop::fly(camera, axis('W', 'S') * step, axis('D', 'A') * step, axis('E', 'Q') * step,
                  turn + axis(VK_RIGHT, VK_LEFT) * swing, tilt + axis(VK_UP, VK_DOWN) * swing);

        animate();
        window.present();
        if (o.quit) break;
        if (!o.script.empty()) {
            const int result = script.step(window);
            if (result == 2) return fail(2, L"Script failed: " + o.script);
            if (result == 1) break;
        }
        Sleep(10);
    }
    window.set_scene({});
    return 0;
}

int record(const Options& o, const fcop::GameData& game) {
    Showcase showcase;
    showcase.video = o.record;
    showcase.level = o.level;
    showcase.speed = o.speed;
    showcase.music = !o.nomusic;
    if (!o.script.empty()) {
        const std::wstring notes = o.record.substr(0, o.record.rfind(L'.')) + L".txt";
        if (fcop::full_path(notes) == fcop::full_path(o.script))
            return fail(2, L"The notes of the video would overwrite the script " + o.script);
        Script script;
        if (!script.load(o.script)) return fail(2, L"Cannot read " + o.script);
        showcase.script.assign(script.lines.begin(), script.lines.end());
    }
    return run_showcase(showcase, game, say);
}

// The film the menu flow shows, and for the log what sound it had.
struct FilmShow {
    std::unique_ptr<fcop::Film> film;
    std::string name;

    void end() {
        if (!film) return;
        const fcop::Film::Sound sound = film->sound();
        char line[96];
        std::snprintf(line, sizeof line, "film %s sound: %.1f s, peak %d", name.c_str(), sound.seconds, sound.peak);
        say(line);
        film.reset();
    }
    // Opens the film of the screen when it changes and shows its frame. false when it is over or cannot be played: the
    // flow has been told.
    bool step(fcop::Flow& flow, fcop::Window& window, fcop::Image& picture, const std::wstring& films,
              const fcop::Settings& settings) {
        if (!film || name != flow.film()) {
            end();
            name = flow.film();
            const std::wstring path = films + L"\\" + std::wstring(name.begin(), name.end()) + L".mpg";
            film = fcop::Film::open(path, true, fcop::volumes_of(settings).films);
            flow.compose(picture);  // black until the first frame
            window.set_picture(picture);
            if (!film) {
                say("cannot play " + fcop::utf8(path));
                flow.film_finished();
                return false;
            }
        }
        if (film->frame(picture)) window.set_picture(picture);
        if (!film->finished()) return true;
        end();
        flow.film_finished();
        return false;
    }
};

// The player's mouse and keys on the screens around the missions.
void pass_to_flow(fcop::Flow& flow, const std::vector<fcop::Input>& inputs) {
    for (const fcop::Input& in : inputs) {
        switch (in.type) {
            case fcop::Input::Move:
                flow.move(in.x, in.y);
                break;
            case fcop::Input::Press:
                flow.press(in.x, in.y);
                break;
            case fcop::Input::Release:
                flow.release(in.x, in.y);
                break;
            case fcop::Input::Confirm:
                flow.confirm_key();
                break;
            case fcop::Input::Escape:
                flow.escape();
                break;
            case fcop::Input::Key:
            case fcop::Input::KeyUp:
                break;
        }
    }
}

// For the log.
std::string screen_name(const fcop::Flow& flow) {
    switch (flow.screen()) {
        case fcop::Screen::Legal:
            return "legal";
        case fcop::Screen::Film:
            return "film " + flow.film();
        case fcop::Screen::Menu:
            return "menu";
        case fcop::Screen::Loading:
            return "loading " + fcop::utf8(flow.files().container);
        case fcop::Screen::Done:
            break;
    }
    return "";
}

int run(Options o, const fcop::GameData& game, fcop::Settings& settings) {  // o by value: the menu takes switches back
    say("step: reading the menu pictures");
    const std::wstring art_path = game.root + L"\\febmp.bin";
    fcop::MenuArt art;
    if (!fcop::load_menu_art(art_path, art) || art.size() < 177) return fail(1, L"Cannot read " + art_path);
    const std::wstring films = fcop::full_path(game.films);

    Script script;
    if (!o.script.empty() && !script.load(o.script)) return fail(2, L"Cannot read " + o.script);

    fcop::WindowOptions view;
    const SIZE size = window_setup(o, settings, view);

    fcop::Window* shown = nullptr;
    const auto confirm = [&](fcop::Question q) {
        if (o.background) return true;
        const wchar_t* text =
            q == fcop::Question::Quit ? L"Quit the game?" : L"Start a new game? The current choice is lost.";
        return ask(*shown, text);
    };
    // An unattended run plays the start as the original does unless told otherwise.
    fcop::Flow flow(art, game.root, o.skip_intro || settings.skip_intro, confirm);
    flow.save_path = fcop::exe_folder() + L"\\futurecop.sav";
    const std::wstring ini = settings_path();

    fcop::Image picture;
    flow.compose(picture);
    fcop::Window window(L"Future Cop: L.A.P.D.", size.cx, size.cy, picture, view);
    shown = &window;
    if (!save_shot(window, o)) return fail(2, L"Cannot write " + o.shot);

    std::unique_ptr<Mission> mission;
    std::unique_ptr<Level> loaded;  // read, waiting for the loading picture to have been seen
    DWORD loading_since = 0;        // 0: not on the loading picture
    fcop::MenuSounds sounds(game.root + L"\\FCopLAPD.exe");
    FilmShow show;
    std::string state;
    script.heard = [&](const std::string& name, float seconds) {
        // The menu: every film is over, with or without sound.
        return flow.screen() == fcop::Screen::Menu ||
               (show.film && show.name == name && show.film->sound().seconds >= seconds);
    };
    const fcop::Bindings original = original_layout(game);
    // The menu behind F10. Unseen it stays shut, as nobody could close it; a test may ask for it.
    std::unique_ptr<InternalMenu> internal;
    if (!o.background || std::getenv("FUTURECOP_MENU_TEST")) {
        fcop::hud::Art glyphs;
        if (!fcop::hud::load_art(fcop::load_mission(game.root + L"\\missions\\GlblData"), glyphs))
            return fail(1, L"Cannot read the font from " + game.root + L"\\missions\\GlblData");
        internal = std::make_unique<InternalMenu>(std::move(glyphs.font), fcop::destinations(game.root), original);
    }
    fcop::Image behind;  // the frame the open menu stands on, empty while it is closed
    std::string row = "closed";
    fcop::Choice own;  // the choice of the player, while a level of the teleporter is played
    bool jumped = false, boosted = false;
    re::GamepadState pad;
    // The settings as they count: a switch of the command line goes before futurecop.ini.
    const auto now_set = [&] {
        fcop::Settings s = settings;
        s.original_controls = original_controls(o, settings);
        s.fullscreen = window.fullscreen();
        s.integer_scale = window.options().integer_scale;
        s.blur_borders = window.options().blur_borders;
        s.cheats = o.cheats || settings.cheats;
        if (o.menu_key) s.menu_key = o.menu_key;
        return s;
    };
    // What was changed in that menu counts at once and is kept.
    const auto apply = [&] {
        const auto changes = internal->take_changes();
        if (changes.empty()) return;
        const fcop::Settings was = now_set();
        for (const auto& [key, value] : changes)
            if (!fcop::save_value(ini, key, value)) say("cannot write " + fcop::utf8(ini));
        const bool cheats = settings.cheats;
        settings = internal->settings();
        settings.cheats = cheats;  // -cheats is for this start only
        o.controls.clear();
        o.menu_key = 0;
        window.set_scaling(settings.integer_scale, settings.blur_borders);
        window.performance().set_level(settings.performance);
        window.performance().set_corner(settings.performance_corner);
        // Only what was changed: Alt+Enter may have toggled the window while the menu was open.
        if (std::any_of(changes.begin(), changes.end(), [](const auto& c) { return c.first == L"window"; }))
            window.set_fullscreen(settings.fullscreen);
        if (settings.width != was.width || settings.height != was.height) {
            const SIZE to =
                settings.width > 0 && settings.height > 0 ? SIZE{settings.width, settings.height} : default_size();
            window.resize(to.cx, to.cy);
        }
        if (mission) {
            mission->set_controls(bindings(o, settings, original));
            mission->set_volumes(fcop::volumes_of(settings));
        }
        if (show.film) show.film->set_volume(fcop::volumes_of(settings).films);
        say("setting changed");
    };
    DWORD last = GetTickCount();
    while (window.pump()) {
        std::vector<fcop::Input> inputs = window.take_input();
        if (o.script.empty()) {
            const re::GamepadState before = std::exchange(pad, window.gamepad());
            // In a mission the pad plays, unless the menu lies over it.
            if (!mission || (internal && internal->is_open()))
                for (const fcop::Input& key : fcop::pad_menu_keys(before, pad))
                    // The menu waits for a key of the keyboard: of the pad only B counts, which stops the waiting.
                    if (!(internal && internal->capturing()) || key.type == fcop::Input::Escape) inputs.push_back(key);
        }
        if (jumped && !mission && flow.screen() == fcop::Screen::Menu) {
            flow.menu.choice = own;  // a jump changes nothing of the player's game
            jumped = false;
        }
        if (internal) {
            const bool may = mission || flow.screen() == fcop::Screen::Menu;
            std::vector<fcop::Input> rest;
            for (const fcop::Input& in : inputs)
                if (!internal->input(in, may, now_set())) rest.push_back(in);
            inputs.swap(rest);
            if (const std::string at = internal->selected(); at != row) say("internal menu: " + (row = at));
            apply();
            // Ctrl+F11 while the menu is open.
            if (internal->is_open() && internal->settings().performance != settings.performance)
                internal->refresh(now_set());
            if (const std::optional<Jump> jump = internal->take_jump()) {
                if (mission) {
                    for (int i = 0; i < 3; ++i) flow.menu.choice.secret[i] = mission->found(i);
                    script.mission = nullptr;
                    mission.reset();
                }
                if (!jumped) own = flow.menu.choice;
                jumped = true;
                boosted = jump->kit == fcop::Kit::Full;
                say("teleport to " + jump->to.name);
                flow.jump(fcop::jump_choice(flow.menu.choice, jump->to, jump->kit), jump->to.second);
                loaded.reset();
                loading_since = 0;
                script.part_two = false;
            }
            if (internal->is_open()) {
                // The game stands still behind it.
                if (behind.pixels.empty()) {
                    if (!window.capture(behind)) flow.compose(behind);
                    if (mission) mission->menu_opened();
                }
                fcop::Image over = behind;
                internal->draw(over);
                window.set_cover(std::move(over));
                window.present();
                if (!o.script.empty()) {
                    const int result = script.step(window);
                    if (result == 2) return fail(2, L"Script failed: " + o.script);
                    if (result == 1) break;
                }
                Sleep(10);
                last = GetTickCount();
                continue;
            }
            if (!behind.pixels.empty()) {
                behind = {};
                window.set_cover({});
            }
        }
        if (mission) {
            const bool leave = std::any_of(inputs.begin(), inputs.end(),
                                           [](const fcop::Input& in) { return in.type == fcop::Input::Escape; });
            if (!leave) {
                const DWORD now = GetTickCount();
                // A script moves the player only through its own commands.
                if (o.script.empty()) mission->update(fcop::passed_ms(now, last), inputs, !o.background);
                last = now;
                window.present();
                if (!o.script.empty()) {
                    const int result = script.step(window);
                    if (result == 2) return fail(2, L"Script failed: " + o.script);
                    if (result == 1) break;
                }
                Sleep(10);
                const int level = mission->take_win();
                if (level >= 0) {
                    script.mission_won = true;
                    if (flow.arena_won(level)) mission->last_match();
                }
                // A match of Precinct Assault stays on its result screen until the player leaves it.
                if (mission->precinct() ? !mission->leaving() : !mission->won()) continue;
                last = GetTickCount();
            }
            // As the program on its way back to the menu: what has been found is kept, won or not.
            for (int i = 0; i < 3; ++i) flow.menu.choice.secret[i] = mission->found(i);
            // ponytail: no question and no pause menu yet (S8), Escape goes back to the main screen.
            if (!leave && !mission->precinct()) {
                script.mission_won = true;
                flow.mission_won();  // the film of the zone, then the menu, or the second part
                script.part_two = flow.screen() == fcop::Screen::Loading;
            } else {
                flow.leave_mission();
            }
            script.mission = nullptr;
            mission.reset();
            continue;  // the key that left is used up
        }
        pass_to_flow(flow, inputs);
        const DWORD now = GetTickCount();
        int passed = fcop::passed_ms(now, last);
        // On a loaded machine one turn takes seconds: the legal notice must not run out before a script's first key.
        if (!o.script.empty() && flow.screen() == fcop::Screen::Legal) passed = std::min(passed, 100);
        flow.tick(passed);
        last = now;
        if (const std::wstring message = flow.take_message(); !message.empty()) {
            say(fcop::utf8(message));
            if (!o.background) show_message(&window, message, false);
            last = GetTickCount();
        }
        if (flow.take_preferences() && !o.background) {
            // Unattended runs cannot answer a dialog.
            if (edit_settings(window, settings, ini) && !fcop::save_settings(ini, settings))
                say("cannot write " + fcop::utf8(ini));
            last = GetTickCount();
        }
        if (flow.screen() == fcop::Screen::Done) break;

        if (flow.screen() == fcop::Screen::Film) {
            if (!show.step(flow, window, picture, films, settings)) continue;
        } else {
            show.end();
            flow.compose(picture);
            window.set_picture(picture);
        }

        if (const std::string next = screen_name(flow); next != state) say("screen " + (state = next));
        const int sound = flow.take_sound();
        if (sound >= 0 && !o.background) sounds.play(sound);

        window.present();
        if (o.quit) break;

        // The mission is read behind the loading picture and starts once both are done.
        if (flow.screen() != fcop::Screen::Loading) {
            loading_since = 0;
            loaded.reset();
        } else if (!loading_since) {
            const std::wstring name = flow.files().container;
            loaded = std::make_unique<Level>();
            const std::wstring error = load_level(game, name, *loaded);
            // A mission that cannot be played leaves the loading picture up; Escape goes back.
            if (!error.empty() || !Mission::has_player(*loaded)) {
                say(fcop::utf8(error.empty() ? name + L" has no player" : error));
                loaded.reset();
            }
            // Counted from here, so a slow disk does not eat the time the picture is seen.
            loading_since = std::max<DWORD>(GetTickCount(), 1);
        } else if (loaded && GetTickCount() - loading_since >= kLoadingMs) {
            mission = std::make_unique<Mission>(
                window, std::move(*loaded), original_controls(o, settings), say, weapons(o, flow.menu.choice),
                flow.menu.choice.opponent[flow.menu.choice.arena], difficulty(o, flow.menu.choice));
            mission->set_controls(bindings(o, settings, original));
            mission->set_volumes(fcop::volumes_of(settings));
            mission->secrets(flow.menu.choice.secret);
            if (std::exchange(boosted, false)) mission->boost();
            loaded.reset();
            loading_since = 0;  // the second part of mission 7 comes with a loading picture of its own
            script.mission = mission.get();
            script.part_two = false;
            say("mission " + mission->where());
            last = GetTickCount();
        }

        if (!o.script.empty()) {
            const int result = script.step(window);
            if (result == 2) return fail(2, L"Script failed: " + o.script);
            if (result == 1) break;
        }
        Sleep(10);
    }
    show.end();
    return 0;
}

}  // namespace

int run_program(const std::vector<std::wstring>& args) {
    Options o;
    std::wstring bad;
    const bool parsed = parse(args, o, bad);
    if (o.background) _putenv_s("FUTURECOP_BACKGROUND", "1");
    o.background = fcop::background_mode();
    fcop::open_log(fcop::kAppId, fcop::exe_folder(), o.background);
    if (!parsed) return fail(2, L"Unknown option or bad value: " + bad);
    set_dpi_aware();

    // -data, else the folder the launcher or setup wrote into futurecop.ini, else the folder of the exe.
    const std::wstring ini = settings_path();
    if (o.data.empty()) o.data = fcop::data_folder(ini);
    if (o.data.empty()) o.data = fcop::exe_folder();
    const fcop::GameData game = fcop::start_game_data(o.data, FUTURECOP_VERSION, say);
    if (!game.error.empty()) return stop(1, game.error);
    fcop::Settings settings;
    if (o.background)
        settings.skip_intro = false;
    else
        settings = fcop::load_settings(ini);

    if (!o.level.empty()) say("step: level " + fcop::utf8(o.level));
    say("step: starting the media system");
    if (!start_media()) return fail(2, L"COM is not available.");
    int code = 2;
    try {
        code = !o.record.empty() ? record(o, game)
               : o.level.empty() ? run(o, game, settings)
               : o.play          ? run_play(o, game, settings)
                                 : run_level(o, game, settings);
    } catch (const std::exception& e) {
        const std::string what = e.what();
        code = fail(2, std::wstring(what.begin(), what.end()));
    }
    stop_media();
    return code;
}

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
//   -controls <kind>   modern or original (controls=original in futurecop.ini)
//   -skipintro         no legal notice, logo or intro film (skip_intro=1 in futurecop.ini)
//   -res <W>x<H>       size of the window
//   -fullscreen        borderless on the current monitor (Alt+Enter toggles)
//   -windowed          in a window
//   -integer           scale by whole numbers only
//   -borders <kind>    blur or black
//   -background        window off all screens, no focus, no sound, no message boxes, futurecop.ini not read but for
//   data= -script <file>     play the inputs in the file and end (implies -background), one command per line:
//                      wait <ms> | click <x> <y> | key escape|enter|space | shot <file.bmp> | quit, # begins a
//                      comment line, with -level
//                      also camera <x> <y> <z> <yaw> <pitch>, in a mission also hold <buttons> <steps> (forward,
//                      back, left, right, jump, action, jinkleft, jinkright, transform, view, map, gun, heavy,
//                      special, target, none, joined with +), goto <x> <z>, kill <actor> (turns, locks on and fires
//                      until it is gone), won (fails unless the mission is won), place <x> <z> (puts the walker there,
//                      also where no way leads), radio <stream> (asks for that radio message), die (armour to zero),
//                      film <steps> <folder> (from here on a picture every so many steps into the folder) and where;
//                      through the menu also mission (waits until the chosen mission runs)
//   -shot <file.bmp>   write the first picture to a BMP and end (implies -background)
//   -quit              end after the first picture
// Exit codes: 0 ok, 1 game data unusable, 2 window, renderer, output or script failed.
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <exception>
#include <map>
#include <memory>
#include <string>

#include "core/background.h"
#include "core/settings.h"
#include "data/game_data.h"
#include "data/menu_art.h"
#include "data/mission_file.h"
#include "data/scene.h"
#include "data/terrain.h"
#include "dialog.h"
#include "flow/flow.h"
#include "mission.h"
#include "platform/film.h"
#include "platform/sound.h"
#include "platform/terrain_view.h"
#include "platform/window.h"
#include "re/log.h"
#include "settings_dialog.h"

namespace {

constexpr wchar_t kTitle[] = L"re-futurecop";
// The loading picture stays at least this long.
constexpr DWORD kLoadingMs = 1500;

std::string utf8(const std::wstring& text) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, out.data(), n, nullptr, nullptr);
    return out;
}

void say(const std::string& line) {
    re::log_line("%s", line.c_str());
    std::fprintf(stderr, "%s\n", line.c_str());
}

int fail(int code, const std::wstring& message) {
    say(utf8(message));
    if (!fcop::background_mode()) MessageBoxW(nullptr, message.c_str(), kTitle, MB_OK | MB_ICONERROR);
    return code;
}

std::wstring exe_folder() {
    wchar_t path[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring full(path, n);
    return full.substr(0, full.find_last_of(L'\\'));
}

std::wstring full_path(const std::wstring& path) {
    wchar_t out[MAX_PATH] = {};
    GetFullPathNameW(path.c_str(), MAX_PATH, out, nullptr);
    return out;
}

// Vista and later scale windows of programs that do not opt in; XP has no such function.
void set_dpi_aware() {
    using Fn = BOOL(WINAPI*)();
    const auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware"));
    if (fn) fn();
}

// The largest whole multiple of the menu that fits the work area with the window frame.
SIZE default_size() {
    RECT work = {}, frame = {0, 0, 0, 0};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, FALSE);
    const int w = (work.right - work.left) - (frame.right - frame.left);
    const int h = (work.bottom - work.top) - (frame.bottom - frame.top);
    const int n = std::max(1, std::min(w / fcop::kMenuWidth, h / fcop::kMenuHeight));
    return {n * fcop::kMenuWidth, n * fcop::kMenuHeight};
}

// A path as a script file spells it.
std::wstring wide(const char* text) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    std::wstring out(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, text, -1, out.data(), n);
    return out;
}

struct Script {
    std::deque<std::string> lines;
    fcop::Camera* camera = nullptr;  // -level only
    Mission* mission = nullptr;      // while one is played
    bool mission_won = false;        // one was, and the menu follows
    DWORD wait_until = 0;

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
        const std::wstring into = full_path(folder);
        mission->film(
            [&window, into, number = 0]() mutable {
                wchar_t name[16];
                swprintf_s(name, L"\\%06d.bmp", number++);
                fcop::Image frame;
                if (window.capture(frame)) fcop::save_bmp(into + name, frame);
            },
            every);
    }

    // Runs the next command through the same messages the player's mouse and keys send. 0 go on, 1 end, 2 error.
    int step(fcop::Window& window) {
        if (GetTickCount() < wait_until) return 0;
        while (!lines.empty() && (lines.front().empty() || lines.front()[0] == '#')) lines.pop_front();
        if (lines.empty()) return 1;
        const std::string line = lines.front();
        lines.pop_front();
        int x = 0, y = 0;
        char word[64] = {};
        float east = 0, north = 0;
        if (line == "quit") return 1;
        // Through the menu: waits for the mission behind the loading picture. A won mission is already gone when the
        // route asks for it.
        if (line == "mission") {
            if (!mission) lines.push_front(line);
            return 0;
        }
        if (!mission && mission_won && line == "won") return 0;
        fcop::Camera c;
        if (mission && (line.rfind("hold ", 0) == 0 || line.rfind("goto ", 0) == 0 || line.rfind("kill ", 0) == 0 ||
                        line == "won")) {
            if (!mission->command(line)) {
                say("failed: " + line + " " + mission->where());
                return 2;
            }
        } else if (mission && std::sscanf(line.c_str(), "place %f %f", &east, &north) == 2) {
            mission->place(east, north);
        } else if (mission && std::sscanf(line.c_str(), "radio %63s", word) == 1) {
            if (!mission->radio(word)) return 2;
        } else if (mission && std::sscanf(line.c_str(), "film %d %n", &x, &y) == 1 && x > 0 && line[y]) {
            film(window, wide(line.c_str() + y), x);
        } else if (mission && line == "die") {
            mission->die();
        } else if (mission && line == "where") {
            say(mission->where());
        } else if (camera &&
                   std::sscanf(line.c_str(), "camera %f %f %f %f %f", &c.x, &c.y, &c.z, &c.yaw, &c.pitch) == 5) {
            *camera = c;
        } else if (std::sscanf(line.c_str(), "wait %d", &x) == 1) {
            wait_until = GetTickCount() + x;
        } else if (std::sscanf(line.c_str(), "click %d %d", &x, &y) == 2) {
            const POINT at = window.to_client(x, y);
            const LPARAM position = MAKELPARAM(at.x, at.y);
            PostMessageW(window.handle(), WM_MOUSEMOVE, 0, position);
            PostMessageW(window.handle(), WM_LBUTTONDOWN, MK_LBUTTON, position);
            PostMessageW(window.handle(), WM_LBUTTONUP, 0, position);
        } else if (std::sscanf(line.c_str(), "key %15s", word) == 1) {
            const std::string key = word;
            const WPARAM vk = key == "escape" ? VK_ESCAPE : key == "enter" ? VK_RETURN : key == "space" ? VK_SPACE : 0;
            if (!vk) return 2;
            PostMessageW(window.handle(), WM_KEYDOWN, vk, 0);
        } else if (line.rfind("shot ", 0) == 0) {
            fcop::Image frame;
            if (!window.capture(frame) || !fcop::save_bmp(full_path(wide(line.c_str() + 5)), frame)) return 2;
        } else {
            return 2;
        }
        return 0;
    }
};

struct Options {
    std::wstring data, shot, script, borders, level;
    bool has_camera = false;
    int model = -1;
    float time = 0;
    fcop::Camera camera;
    bool background = false, quit = false, skip_intro = false, integer = false, play = false;
    std::wstring controls;
    int fullscreen = -1;  // -1: as in futurecop.ini
    int width = 0, height = 0;
};

// false with the offending argument in bad.
bool parse(Options& o, std::wstring& bad) {
    for (int i = 1; i < __argc; ++i) {
        const std::wstring arg = __wargv[i];
        const bool more = i + 1 < __argc;
        bad = arg;
        if (arg == L"-data" && more) {
            o.data = __wargv[++i];
        } else if (arg == L"-level" && more) {
            o.level = __wargv[++i];
        } else if (arg == L"-play") {
            o.play = true;
        } else if (arg == L"-controls" && more) {
            o.controls = __wargv[++i];
            if (o.controls != L"modern" && o.controls != L"original") return false;
        } else if (arg == L"-model" && more) {
            if (swscanf_s(__wargv[++i], L"%d", &o.model) != 1 || o.model < 0) return false;
        } else if (arg == L"-time" && more) {
            if (swscanf_s(__wargv[++i], L"%f", &o.time) != 1 || !(o.time >= 0)) return false;
        } else if (arg == L"-camera" && more) {
            fcop::Camera& c = o.camera;
            const int read = swscanf_s(__wargv[++i], L"%f,%f,%f,%f,%f,%f", &c.x, &c.y, &c.z, &c.yaw, &c.pitch, &c.fov);
            if (read < 5 || !(c.fov > 0 && c.fov < 180)) return false;
            o.has_camera = true;
        } else if (arg == L"-shot" && more) {
            o.shot = __wargv[++i];
            o.background = o.quit = true;
        } else if (arg == L"-script" && more) {
            o.script = __wargv[++i];
            o.background = true;
        } else if (arg == L"-background") {
            o.background = true;
        } else if (arg == L"-quit") {
            o.quit = true;
        } else if (arg == L"-skipintro") {
            o.skip_intro = true;
        } else if (arg == L"-integer") {
            o.integer = true;
        } else if (arg == L"-fullscreen") {
            o.fullscreen = 1;
        } else if (arg == L"-windowed") {
            o.fullscreen = 0;
        } else if (arg == L"-borders" && more) {
            o.borders = __wargv[++i];
            if (o.borders != L"blur" && o.borders != L"black") return false;
        } else if (arg == L"-res" && more) {
            if (swscanf_s(__wargv[++i], L"%dx%d", &o.width, &o.height) != 2 || o.width <= 0 || o.height <= 0)
                return false;
        } else {
            return false;
        }
    }
    return true;
}

// Window options and size from the command line, else from futurecop.ini.
SIZE window_setup(const Options& o, const fcop::Settings& settings, fcop::WindowOptions& view) {
    view.integer_scale = o.integer || settings.integer_scale;
    view.blur_borders = o.borders.empty() ? settings.blur_borders : o.borders == L"blur";
    view.fullscreen = o.fullscreen < 0 ? settings.fullscreen : o.fullscreen == 1;
    SIZE size = {o.width ? o.width : settings.width, o.height ? o.height : settings.height};
    if (size.cx <= 0 || size.cy <= 0) size = o.background ? SIZE{fcop::kMenuWidth, fcop::kMenuHeight} : default_size();
    return size;
}

bool original_controls(const Options& o, const fcop::Settings& settings) {
    return o.controls.empty() ? settings.original_controls : o.controls == L"original";
}

// -level -play: the mission itself, without the menu.
int run_play(const Options& o, const fcop::GameData& game, const fcop::Settings& settings) {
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
    Mission mission(window, std::move(level), original_controls(o, settings), say);
    script.mission = &mission;
    if (!o.shot.empty()) {
        fcop::Image frame;
        if (!window.capture(frame) || !fcop::save_bmp(o.shot, frame)) return fail(2, L"Cannot write " + o.shot);
    }
    DWORD last = GetTickCount();
    while (window.pump()) {
        const std::vector<fcop::Input> inputs = window.take_input();
        if (std::any_of(inputs.begin(), inputs.end(),
                        [](const fcop::Input& in) { return in.type == fcop::Input::Escape; }))
            break;
        const DWORD now = GetTickCount();
        // A script moves the player only through its own commands.
        if (o.script.empty()) mission.update(static_cast<int>(now - last), inputs, !o.background);
        last = now;
        window.present();
        // Without the menu there is nothing to go back to.
        if (o.quit || mission.won()) break;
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
int run_level(const Options& o, const fcop::GameData& game, const fcop::Settings& settings) {
    Level level;
    const std::wstring error = load_level(game, o.level, level);
    if (!error.empty()) return fail(1, error);
    fcop::Terrain& terrain = level.terrain;
    say("level " + utf8(o.level) + ": " + std::to_string(terrain.pieces) + " pieces, " + std::to_string(terrain.faces) +
        " faces, " + std::to_string(terrain.width) + "x" + std::to_string(terrain.depth) + " cells");

    const fcop::Scene& scene = level.scene;
    std::map<int, int> classes;
    for (const fcop::Actor& a : scene.actors) ++classes[a.kind];
    say("level " + utf8(o.level) + ": " + std::to_string(scene.models.size()) + " models, " +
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
    fcop::SceneMesh still, moving;
    const DWORD start = GetTickCount();
    const auto animate = [&] {
        const float time = o.time + (o.script.empty() && o.shot.empty() ? (GetTickCount() - start) / 1000.0f : 0);
        if (o.model < 0) {
            fcop::animate_terrain(terrain, time);
            moving = fcop::scene_mesh(scene, true, time, camera);
        } else {
            moving = {};
            fcop::add_model(moving, shown->second, {}, time, camera);
        }
    };
    if (o.model < 0) still = fcop::scene_mesh(scene, false, 0, camera);
    animate();
    window.set_scene([&](int width, int height) { return view_of_level.draw(width, height, camera, &still, &moving); });

    if (!o.shot.empty()) {
        fcop::Image frame;
        if (!window.capture(frame) || !fcop::save_bmp(o.shot, frame)) return fail(2, L"Cannot write " + o.shot);
    }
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
            if (in.type != fcop::Input::Escape && in.type != fcop::Input::Confirm) {
                drag_x = in.x;
                drag_y = in.y;
            }
        }
        if (leave) break;
        const DWORD now = GetTickCount();
        const float seconds = std::min(0.1f, (now - last) / 1000.0f);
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

// The Preferences button. Unattended runs cannot answer a dialog.
void preferences(const fcop::Window& window, fcop::Settings& settings, const std::wstring& ini) {
    fcop::SettingsDialog state;
    state.settings = settings;
    state.exe_folder = exe_folder();
    const HWND dlg = fcop::create_settings_dialog(window.handle(), state);
    if (!dlg) return;
    fcop::run_dialog(dlg, window.handle());
    if (state.result == fcop::DialogResult::Cancel) return;
    settings = state.settings;
    if (!fcop::save_settings(ini, settings)) say("cannot write " + utf8(ini));
}

int run(const Options& o, const fcop::GameData& game, fcop::Settings& settings) {
    const std::wstring art_path = game.root + L"\\febmp.bin";
    fcop::MenuArt art;
    if (!fcop::load_menu_art(art_path, art) || art.size() < 177) return fail(1, L"Cannot read " + art_path);
    std::wstring films = game.root + L"\\Video";
    if (GetFileAttributesW(films.c_str()) == INVALID_FILE_ATTRIBUTES) films = game.root + L"\\..\\Video";
    films = full_path(films);

    Script script;
    if (!o.script.empty() && !script.load(o.script)) return fail(2, L"Cannot read " + o.script);

    fcop::WindowOptions view;
    const SIZE size = window_setup(o, settings, view);

    fcop::Window* shown = nullptr;
    const auto confirm = [&](fcop::Question q) {
        if (o.background) return true;
        const wchar_t* text =
            q == fcop::Question::Quit ? L"Quit the game?" : L"Start a new game? The current choice is lost.";
        return MessageBoxW(shown->handle(), text, kTitle, MB_YESNO | MB_ICONQUESTION) == IDYES;
    };
    // An unattended run plays the start as the original does unless told otherwise.
    fcop::Flow flow(art, game.root, o.skip_intro || settings.skip_intro, confirm);
    flow.save_path = exe_folder() + L"\\futurecop.sav";
    const std::wstring ini = exe_folder() + L"\\futurecop.ini";

    fcop::Image picture;
    flow.compose(picture);
    fcop::Window window(L"Future Cop: L.A.P.D.", size.cx, size.cy, picture, view);
    shown = &window;
    if (!o.shot.empty()) {
        fcop::Image frame;
        if (!window.capture(frame) || !fcop::save_bmp(o.shot, frame)) return fail(2, L"Cannot write " + o.shot);
    }

    std::unique_ptr<Mission> mission;
    std::unique_ptr<Level> loaded;  // read, waiting for the loading picture to have been seen
    DWORD loading_since = 0;        // 0: not on the loading picture
    fcop::MenuSounds sounds(game.root + L"\\FCopLAPD.exe");
    std::unique_ptr<fcop::Film> film;
    std::string film_name, state;
    DWORD last = GetTickCount();
    while (window.pump()) {
        const std::vector<fcop::Input> inputs = window.take_input();
        if (mission) {
            const bool leave = std::any_of(inputs.begin(), inputs.end(),
                                           [](const fcop::Input& in) { return in.type == fcop::Input::Escape; });
            if (!leave) {
                const DWORD now = GetTickCount();
                // A script moves the player only through its own commands.
                if (o.script.empty()) mission->update(static_cast<int>(now - last), inputs, !o.background);
                last = now;
                window.present();
                if (!o.script.empty()) {
                    const int result = script.step(window);
                    if (result == 2) return fail(2, L"Script failed: " + o.script);
                    if (result == 1) break;
                }
                Sleep(10);
                if (!mission->won()) continue;
                flow.mission_won();
                script.mission_won = true;
                last = GetTickCount();
            }
            // ponytail: no question and no pause menu yet (S8), Escape goes back to the main screen.
            script.mission = nullptr;
            mission.reset();
        }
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
            }
        }
        const DWORD now = GetTickCount();
        flow.tick(static_cast<int>(now - last));
        last = now;
        if (const std::wstring message = flow.take_message(); !message.empty()) {
            say(utf8(message));
            if (!o.background) MessageBoxW(window.handle(), message.c_str(), kTitle, MB_OK | MB_ICONINFORMATION);
            last = GetTickCount();
        }
        if (flow.take_preferences() && !o.background) {
            preferences(window, settings, ini);
            last = GetTickCount();
        }
        if (flow.screen() == fcop::Screen::Done) break;

        if (flow.screen() == fcop::Screen::Film) {
            if (!film || film_name != flow.film()) {
                film.reset();
                film_name = flow.film();
                const std::wstring path = films + L"\\" + std::wstring(film_name.begin(), film_name.end()) + L".mpg";
                film = fcop::Film::open(path, !o.background);
                flow.compose(picture);  // black until the first frame
                window.set_picture(picture);
                if (!film) {
                    say("cannot play " + utf8(path));
                    flow.film_finished();
                    continue;
                }
            }
            if (film->frame(picture)) window.set_picture(picture);
            if (film->finished()) {
                film.reset();
                flow.film_finished();
                continue;
            }
        } else {
            film.reset();
            flow.compose(picture);
            window.set_picture(picture);
        }

        std::string next;
        switch (flow.screen()) {
            case fcop::Screen::Legal:
                next = "legal";
                break;
            case fcop::Screen::Film:
                next = "film " + flow.film();
                break;
            case fcop::Screen::Menu:
                next = "menu";
                break;
            case fcop::Screen::Loading:
                next = "loading " + utf8(fcop::mission_files(flow.menu.choice).container);
                break;
            case fcop::Screen::Done:
                break;
        }
        if (next != state) say("screen " + (state = next));
        const int sound = flow.take_sound();
        if (sound >= 0 && !o.background) sounds.play(sound);

        window.present();
        if (o.quit) break;

        // The mission is read behind the loading picture and starts once both are done.
        if (flow.screen() != fcop::Screen::Loading) {
            loading_since = 0;
            loaded.reset();
        } else if (!loading_since) {
            const std::wstring name = fcop::mission_files(flow.menu.choice).container;
            loaded = std::make_unique<Level>();
            const std::wstring error = load_level(game, name, *loaded);
            // A mission that cannot be played leaves the loading picture up; Escape goes back.
            if (!error.empty() || !Mission::has_player(*loaded)) {
                say(utf8(error.empty() ? name + L" has no player" : error));
                loaded.reset();
            }
            // Counted from here, so a slow disk does not eat the time the picture is seen.
            loading_since = std::max<DWORD>(GetTickCount(), 1);
        } else if (loaded && GetTickCount() - loading_since >= kLoadingMs) {
            mission = std::make_unique<Mission>(window, std::move(*loaded), original_controls(o, settings), say);
            loaded.reset();
            script.mission = mission.get();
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
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    Options o;
    std::wstring bad;
    const bool parsed = parse(o, bad);
    if (o.background) _wputenv_s(L"FUTURECOP_BACKGROUND", L"1");
    o.background = fcop::background_mode();
    if (!parsed) return fail(2, L"Unknown option or bad value: " + bad);
    set_dpi_aware();

    // -data, else the folder the launcher or setup wrote into futurecop.ini, else the folder of the exe.
    const std::wstring ini = exe_folder() + L"\\futurecop.ini";
    if (o.data.empty()) o.data = fcop::data_folder(ini);
    if (o.data.empty()) o.data = exe_folder();
    const fcop::GameData game = fcop::find_game_data(o.data);
    if (!game.error.empty()) return fail(1, game.error);
    fcop::Settings settings;
    if (o.background)
        settings.skip_intro = false;
    else
        settings = fcop::load_settings(ini);

    if (FAILED(CoInitialize(nullptr))) return fail(2, L"COM is not available.");
    int code = 2;
    try {
        code = o.level.empty() ? run(o, game, settings)
               : o.play        ? run_play(o, game, settings)
                               : run_level(o, game, settings);
    } catch (const std::exception& e) {
        const std::string what = e.what();
        code = fail(2, std::wstring(what.begin(), what.end()));
    }
    CoUninitialize();
    return code;
}

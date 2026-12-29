#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "data/game_data.h"
#include "data/menu_art.h"
#include "data/mission_file.h"
#include "data/speech.h"
#include "flow/save.h"
#include "menu/menu.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

#ifndef _WIN32
#include <SDL.h>
#endif

using re::test::check;

namespace {

// Largest difference of any colour channel.
int difference(uint32_t a, uint32_t b) {
    int worst = 0;
    for (const int shift : {0, 8, 16}) {
        const int d = std::abs(static_cast<int>((a >> shift) & 0xFF) - static_cast<int>((b >> shift) & 0xFF));
        if (d > worst) worst = d;
    }
    return worst;
}

size_t differing(const fcop::Image& a, const fcop::Image& b, int tolerance) {
    if (a.width != b.width || a.height != b.height) return a.pixels.size() + 1;
    size_t n = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i) n += difference(a.pixels[i], b.pixels[i]) > tolerance;
    return n;
}

fcop::Image gradient(int w, int h) {
    fcop::Image image{w, h, std::vector<uint32_t>(static_cast<size_t>(w) * h)};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            image.pixels[static_cast<size_t>(y) * w + x] = ((x * 255 / w) << 16) | ((y * 255 / h) << 8) | 0x80;
    return image;
}

// Runs futurecop.exe next to the test, its stderr goes into text. Returns the exit code, -1 when it did not start.
int run_app(const std::wstring& args, std::string& text) {
    return fcop::test::run_program(fcop::test::exe_folder() + L"\\futurecop.exe", args, text);
}

}  // namespace

RE_TEST(window_shows_picture_with_black_borders_off_screen) {
    const fcop::Image source = gradient(320, 240);
    fcop::Window window(L"test", 400, 240, source);
#ifdef _WIN32
    check(MonitorFromWindow(window.handle(), MONITOR_DEFAULTTONULL) == nullptr, "background window is off all screens");
#else
    check((SDL_GetWindowFlags(static_cast<SDL_Window*>(window.handle())) & SDL_WINDOW_HIDDEN) != 0,
          "background window is hidden");
#endif
    fcop::Image frame;
    check(window.capture(frame) && frame.width == 400 && frame.height == 240, "capture has the client size");
    if (frame.pixels.size() != 400u * 240u) return;
    size_t borders = 0, inner = 0;
    for (int y = 0; y < 240; ++y)
        for (int x = 0; x < 400; ++x) {
            const uint32_t got = frame.pixels[static_cast<size_t>(y) * 400 + x];
            if (x < 40 || x >= 360)
                borders += difference(got, 0) > 0;
            else
                inner += difference(got, source.pixels[static_cast<size_t>(y) * 320 + x - 40]) > 2;
        }
    check(borders == 0, "borders are black");
    check(inner == 0, "picture is 1:1 in the middle");
}

RE_TEST_DATA(loading_picture_decodes_like_the_file) {
    const std::wstring path = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\Load.BMP";
    fcop::Image image;
    check(fcop::load_bmp(fcop::test::full_path(path), image), "Load.BMP loads");
    check(image.width == 640 && image.height == 480, "640x480");
    // Independent of load_bmp: the file is uncompressed 16 bit X1R5G5B5, rows bottom to top.
    FILE* f = _wfopen(path.c_str(), L"rb");
    check(f != nullptr, "open Load.BMP");
    if (!f || image.pixels.size() != 640u * 480u) return;
    unsigned char header[54] = {};
    std::vector<uint16_t> raw(640u * 480u);
    const bool read = std::fread(header, 1, 54, f) == 54 && header[28] == 16 && header[30] == 0 &&
                      std::fread(raw.data(), 2, raw.size(), f) == raw.size();
    std::fclose(f);
    check(read, "16 bit uncompressed");
    fcop::Image expected{640, 480, std::vector<uint32_t>(640u * 480u)};
    for (int y = 0; y < 480; ++y)
        for (int x = 0; x < 640; ++x) {
            const uint16_t v = raw[static_cast<size_t>(479 - y) * 640 + x];
            expected.pixels[static_cast<size_t>(y) * 640 + x] =
                (((v >> 10) & 31) << 19) | (((v >> 5) & 31) << 11) | ((v & 31) << 3);
        }
    check(differing(image, expected, 7) == 0, "every pixel matches the file");
}

RE_TEST_DATA(headless_shot_of_a_skipped_intro_is_the_menu) {
    const std::wstring dir = fcop::test::full_path(fcop::test::wide(game_dir));
    const std::wstring shot = fcop::test::exe_folder() + L"\\test-shot.bmp";
    DeleteFileW(shot.c_str());
    std::string text;
    const int code = run_app(L"-data \"" + dir + L"\" -skipintro -shot \"" + shot + L"\"", text);
    check(code == 0, "futurecop.exe -shot ends with 0: " + text);
    fcop::MenuArt art;
    check(fcop::load_menu_art(dir + L"\\FCopLAPD\\febmp.bin", art), "febmp.bin");
    fcop::Image frame, expected;
    fcop::Menu(art).compose(expected);
    check(fcop::load_bmp(shot, frame) && differing(frame, expected, 0) == 0, "shot equals the menu");
    DeleteFileW(shot.c_str());
}

RE_TEST_DATA(level_switch_jumps_to_the_ground_of_a_mission) {
    const std::wstring dir = fcop::test::full_path(fcop::test::wide(game_dir));
    const std::wstring shot = fcop::test::exe_folder() + L"\\test-level.bmp";
    DeleteFileW(shot.c_str());
    std::string text;
    const int code = run_app(L"-data \"" + dir + L"\" -level M2C -shot \"" + shot + L"\"", text);
    check(code == 0, "futurecop.exe -level ends with 0: " + text);
    check(text.find("level M2C: 169 pieces") != std::string::npos, "it says what it loaded: " + text);
    fcop::Image frame;
    check(fcop::load_bmp(shot, frame) && frame.width == 640 && frame.height == 480, "a picture of the level");
    DeleteFileW(shot.c_str());

    check(text.find("class 1 (player walker): 2") != std::string::npos, "it counts the actors: " + text);
    check(run_app(L"-data \"" + dir + L"\" -level M2C -model 19 -shot \"" + shot + L"\"", text) == 0,
          "one model alone: " + text);
    check(fcop::load_bmp(shot, frame) && std::any_of(frame.pixels.begin(), frame.pixels.end(),
                                                     [&](std::uint32_t p) { return p != frame.pixels[0]; }),
          "the model is in the picture");
    DeleteFileW(shot.c_str());
    check(run_app(L"-data \"" + dir + L"\" -level M2C -model 9999 -shot \"" + shot + L"\"", text) == 2,
          "a model the mission does not have: " + text);
}

// FUT-5477: the house front below the lamp in M2C had a light row where two faces meet (Direct3D 9 pixel centres, a
// bright last texel row of the face above); without it the row is not brighter than both its neighbours.
RE_TEST_DATA(no_light_row_between_two_faces_of_a_house_front) {
    const std::wstring dir = fcop::test::full_path(fcop::test::wide(game_dir));
    const std::wstring shot = fcop::test::exe_folder() + L"\\test-seam.bmp";
    DeleteFileW(shot.c_str());
    std::string text;
    check(run_app(L"-data \"" + dir + L"\" -level M2C -camera 116,6,-149.92,0,-29,26.4 -res 640x480 -shot \"" + shot +
                      L"\"",
                  text) == 0,
          "the picture: " + text);
    fcop::Image frame;
    check(fcop::load_bmp(shot, frame) && frame.width == 640 && frame.height == 480, "a picture of the house front");
    if (frame.width == 640 && frame.height == 480) {
        const auto light = [&](int x, int y) {
            const std::uint32_t p = frame.pixels[static_cast<std::size_t>(y) * 640 + x];
            return static_cast<int>(p >> 16 & 255) + static_cast<int>(p >> 8 & 255) + static_cast<int>(p & 255);
        };
        int brighter = 0;
        for (int x = 330; x < 386; ++x)
            if (light(x, 164) > std::max(light(x, 163), light(x, 165)) + 30) ++brighter;
        check(brighter < 15, "row 164 is not a light line: " + std::to_string(brighter) + " of 56 columns");
    }
    DeleteFileW(shot.c_str());
}

// The whole way from the start of the program to the start of the first mission, driven only by clicks and keys.
RE_TEST_DATA(start_to_mission_with_player_inputs) {
    const std::wstring dir = fcop::test::full_path(fcop::test::wide(game_dir));
    const std::wstring out = fcop::test::exe_folder() + L"\\test-walk";
    CreateDirectoryW(out.c_str(), nullptr);
    const char* const steps[] = {"wait 300", "shot 1-legal", "key enter", "litshot 2-logo", "click 320 240",
                                 "wait 2500", "litshot 3-intro", "key escape", "wait 300", "shot 4-menu",
                                 // Briefing, then harder, then start.
                                 "click 325 305", "wait 2000", "litshot 5-briefing", "key space", "wait 300",
                                 "click 90 462", "wait 300", "shot 6-weapons", "click 450 300", "shot 7-loading",
                                 // The mission starts by itself; run a little, then back to the menu.
                                 "wait 4000", "shot 8-mission", "hold forward 40", "where", "shot 9-ran", "key escape",
                                 "wait 500", "shot 10-menu"};
    std::string script;
    for (const char* step : steps) {
        if (const char* name = std::strstr(step, "shot "))  // shot and litshot
            script += std::string(step, name + 5) + fcop::test::utf8(out) + "\\" + (name + 5) + ".bmp\n";
        else
            script += std::string(step) + "\n";
    }
    const std::wstring file = out + L"\\walk.txt";
    FILE* f = _wfopen(file.c_str(), L"wb");
    check(f != nullptr, "write the script");
    if (!f) return;
    std::fputs(script.c_str(), f);
    std::fclose(f);

    std::string text;
    const int code = run_app(L"-data \"" + dir + L"\" -script \"" + file + L"\"", text);
    check(code == 0, "the run ends with 0: " + text);
    size_t at = 0;
    for (const char* screen :
         {"screen legal", "screen film ea_logo", "screen film intro", "screen menu", "screen film brief1",
          "screen menu", "screen loading M2C", "mission at 141.46", "at 141.46 -0.22 -127.71", "screen menu"}) {
        at = text.find(screen, at);
        check(at != std::string::npos, std::string("in this order: ") + screen + "\n" + text);
        if (at == std::string::npos) return;
        ++at;
    }

    fcop::MenuArt art;
    check(fcop::load_menu_art(dir + L"\\FCopLAPD\\febmp.bin", art), "febmp.bin");
    const auto shot = [&](const wchar_t* name) {
        fcop::Image image;
        check(fcop::load_bmp(out + L"\\" + name + L".bmp", image) && image.width == 640 && image.height == 480,
              "every step has its picture");
        return image;
    };
    for (const wchar_t* name : {L"1-legal", L"2-logo", L"3-intro", L"5-briefing"}) {
        const fcop::Image image = shot(name);
        size_t lit = 0;
        for (const uint32_t p : image.pixels) lit += difference(p, 0) > 40;
        check(lit > 1000, "the picture is not black");
    }
    // The menu differs from a fresh one only by the running weapon animations.
    fcop::Image expected;
    fcop::Menu menu(art);
    menu.compose(expected);
    check(differing(shot(L"4-menu"), expected, 0) < 3 * 18 * 19, "menu picture");
    menu.choice.difficulty[0] = 0;
    menu.compose(expected);
    check(differing(shot(L"6-weapons"), expected, 0) < 3 * 18 * 19, "weapon panel with hard picked");
    fcop::Image loading, picture = shot(L"7-loading");
    check(fcop::load_bmp(dir + L"\\FCopLAPD\\missions\\LdGrf.BMP", loading), "LdGrf.BMP");
    // Label and progress bar cover the middle; the upper third is the mission's picture alone.
    size_t other = 0;
    for (size_t i = 0; i < 640u * 160u && picture.pixels.size() == loading.pixels.size(); ++i)
        other += picture.pixels[i] != loading.pixels[i];
    check(other == 0, "loading picture of the first mission");
}

// A saved game with other weapons, loaded and started in the menu: they are the ones of the mission. Then the switch.
RE_TEST_DATA(menu_weapons_reach_the_mission) {
    const std::wstring folder = fcop::test::exe_folder(), save = folder + L"\\futurecop.sav";
    const std::wstring file = folder + L"\\test-weapons.txt";
    const std::wstring data = fcop::test::full_path(fcop::test::wide(game_dir));
    const auto run = [&](const std::string& script, const std::wstring& args) {
        FILE* f = _wfopen(file.c_str(), L"wb");
        check(f != nullptr, "write the script");
        if (!f) return std::string();
        std::fputs(script.c_str(), f);
        std::fclose(f);
        std::string text;
        check(run_app(args + L" -data \"" + data + L"\" -script \"" + file + L"\"", text) == 0, "ends with 0: " + text);
        DeleteFileW(file.c_str());
        return text;
    };
    fcop::Choice choice;
    choice.progress = 7;
    choice.weapon[0][0] = 2;
    choice.weapon[0][1] = 1;
    choice.weapon[0][2] = 3;
    check(fcop::save_game(save, choice), "saved");
    const std::string menu =
        run("wait 300\nclick 80 72\nwait 300\nclick 450 300\nmission\nhold gun 1\nwhere\nquit\n", L"-skipintro");
    DeleteFileW(save.c_str());
    check(menu.find("weapons 1 18 35") != std::string::npos, "the weapons of the menu: " + menu);
    const std::string direct = run("where\nquit\n", L"-background -level M2C -play -weapons 4 0 2");
    check(direct.find("weapons 5 16 33") != std::string::npos, "the weapons of the switch: " + direct);
    std::string text;
    check(run_app(L"-background -level M2C -play -weapons 5 0 0 -data \"" + data + L"\"", text) == 2,
          "no sixth weapon");
}

// M2C by script: at the armoured turret the player dies and the mission begins again, then they destroy actor 193.
RE_TEST_DATA(mission_death_restarts_and_enemies_fall) {
    const std::wstring file = fcop::test::exe_folder() + L"\\test-fight.txt";
    FILE* f = _wfopen(file.c_str(), L"wb");
    check(f != nullptr, "write the script");
    if (!f) return;
    std::fputs("goto 134 -114\nhold none 3000\nwhere\ngoto 139.0 -137.9\nhold left 2\nhold gun 20\nquit\n", f);
    std::fclose(f);
    std::string text;
    const std::wstring dir = fcop::test::full_path(fcop::test::wide(game_dir));
    const int code = run_app(L"-background -level M2C -play -data \"" + dir + L"\" -script \"" + file + L"\"", text);
    DeleteFileW(file.c_str());
    check(code == 0, "the run ends with 0: " + text);
    size_t at = 0;
    for (const char* line : {"damage, health", "mission restarted", "at 141.46", "destroyed actor 193"}) {
        at = text.find(line, at);
        check(at != std::string::npos, std::string("in this order: ") + line + "\n" + text);
        if (at == std::string::npos) return;
    }
}

// M2C by script, a picture after 1, 3 and 9 steps of the mini-gun: shot, hit and fall of actor 193, a foot soldier
// without a damage table. It falls over without a blast and is destroyed when it lies there.
RE_TEST_DATA(mission_shot_hit_and_fall_show_and_sound) {
    const std::wstring folder = fcop::test::exe_folder();
    const std::wstring file = folder + L"\\test-effects.txt";
    const std::wstring shots[] = {folder + L"\\test-shot.bmp", folder + L"\\test-hit.bmp", folder + L"\\test-fall.bmp"};
    FILE* f = _wfopen(file.c_str(), L"wb");
    check(f != nullptr, "write the script");
    if (!f) return;
    const int steps[] = {1, 2, 6};
    std::fputs("goto 139.0 -137.9\nhold left 2\n", f);
    for (int i = 0; i < 3; ++i) std::fprintf(f, "hold gun %d\nshot %ls\n", steps[i], shots[i].c_str());
    std::fputs("hold none 90\nquit\n", f);
    std::fclose(f);
    std::string text;
    const std::wstring dir = fcop::test::full_path(fcop::test::wide(game_dir));
    const int code = run_app(L"-background -level M2C -play -data \"" + dir + L"\" -script \"" + file + L"\"", text);
    DeleteFileW(file.c_str());
    check(code == 0, "the run ends with 0: " + text);
    check(text.find("sound 22 wave 128") == std::string::npos, "no blast: " + text);
    size_t at = 0;
    for (const char* line : {"sound 26 wave 63", "destroyed actor 193"}) {
        at = text.find(line, at);
        check(at != std::string::npos, std::string("in this order: ") + line + "\n" + text);
        if (at == std::string::npos) break;
    }
    std::string pictures[3];
    for (int i = 0; i < 3; ++i) {
        if (FILE* bmp = _wfopen(shots[i].c_str(), L"rb")) {
            char buf[4096];
            for (size_t n; (n = std::fread(buf, 1, sizeof(buf), bmp)) > 0;) pictures[i].append(buf, n);
            std::fclose(bmp);
        }
        DeleteFileW(shots[i].c_str());
        check(!pictures[i].empty(), "a picture was written");
    }
    check(pictures[0] != pictures[1] && pictures[1] != pictures[2], "the three moments look different");
}

RE_TEST(app_without_data_explains_itself) {
    std::string text;
    const int code = run_app(L"-background -data \"" + fcop::test::exe_folder() + L"\\no-such-folder\"", text);
    check(code == 1, "exit code 1");
    check(text.find("No Future Cop data found") != std::string::npos && text.find("-data") != std::string::npos,
          "message on stderr: " + text);
}

// The dispatcher's window: the opening of mission 1 at a fixed tick, twice its size from (508, 380).
RE_TEST_DATA(headless_shot_of_a_mission_shows_the_radio_picture) {
    const std::wstring folder = fcop::test::exe_folder();
    const std::wstring shot = folder + L"\\test-radio.bmp", script = folder + L"\\test-radio.txt";
    DeleteFileW(shot.c_str());
    FILE* f = _wfopen(script.c_str(), L"wb");
    check(f != nullptr, "write the script");
    if (!f) return;
    // 8 steps of 8 ticks: 64 ticks, the third picture.
    std::fprintf(f, "hold none 8\nshot %s\n", fcop::test::utf8(shot).c_str());
    std::fclose(f);
    std::string text;
    const std::wstring data = fcop::test::full_path(fcop::test::wide(game_dir));
    check(run_app(L"-data \"" + data + L"\" -level M2C -play -res 640x480 -script \"" + script + L"\"", text) == 0,
          "exit 0: " + text);
    check(text.find("radio 1_01_04") != std::string::npos, "the message is said: " + text);
    const std::vector<fcop::SpeechClip> clips =
        fcop::load_speech(fcop::load_mission(data + L"\\FCopLAPD\\missions\\M2C"));
    fcop::Image image;
    check(clips.size() > 3 && fcop::load_bmp(shot, image) && image.width == 640 && image.height == 480, "shot written");
    if (clips.size() > 3 && clips[3].frames > 2 && image.pixels.size() == 640u * 480u) {
        size_t wrong = 0;
        for (int y = 0; y < 96; ++y)
            for (int x = 0; x < 128; ++x) {
                const uint32_t want = clips[3].picture[(2 * 48 + y / 2) * 64 + x / 2];
                wrong += difference(image.pixels[(380 + y) * 640 + 508 + x], want) > 2;
            }
        check(wrong == 0, std::to_string(wrong) + " pixels differ from the third picture");
    }
    DeleteFileW(shot.c_str());
    DeleteFileW(script.c_str());
}

#ifdef _WIN32
// The films of the real start, not of a viewer: the program hands their sound to the audio device (muted here). Films
// elsewhere have no sound (docs/macos.md), and a machine without a sound device fails this.
RE_TEST_DATA(the_films_of_the_start_have_sound) {
    const std::wstring script = fcop::test::exe_folder() + L"\\film-sound.txt";
    FILE* f = _wfopen(script.c_str(), L"w");
    check(f != nullptr, "script written");
    if (!f) return;
    // Legal notice, then the logo; Escape goes on to the intro. Waits for the sound, not for the clock.
    std::fputs("heard ea_logo 1.5\nkey escape\nheard intro 1.5\nquit\n", f);
    std::fclose(f);
    std::string text;
    check(run_app(L"-data \"" + fcop::test::full_path(fcop::test::wide(game_dir)) + L"\" -script \"" + script + L"\"",
                  text) == 0,
          "the program runs: " + text);
    for (const std::string name : {"ea_logo", "intro"}) {
        const size_t at = text.find("film " + name + " sound: ");
        float seconds = 0;
        int peak = 0;
        const bool read = at != std::string::npos &&
                          std::sscanf(text.c_str() + at + name.size() + 13, "%f s, peak %d", &seconds, &peak) == 2;
        check(read && seconds >= 1 && peak > 100, name + " has sound: " + text);
    }
}
#endif

// The menu behind F10 and its teleporter (app/internal_menu.h), driven with the messages the keyboard sends.
namespace {

std::string content(const std::wstring& path) {
    std::string out;
    if (FILE* f = _wfopen(path.c_str(), L"rb")) {
        for (int c; (c = std::fgetc(f)) != EOF;) out += static_cast<char>(c);
        std::fclose(f);
    }
    return out;
}

void put(const std::wstring& path, const std::string& bytes) {
    if (bytes.empty()) {
        DeleteFileW(path.c_str());
    } else if (FILE* f = _wfopen(path.c_str(), L"wb")) {
        std::fwrite(bytes.data(), 1, bytes.size(), f);
        std::fclose(f);
    }
}

// A file next to the exe that a run may write, as it was afterwards.
struct Kept {
    std::wstring path;
    std::string before;
    explicit Kept(const wchar_t* name) : path(fcop::test::exe_folder() + name), before(content(path)) {}
    ~Kept() { put(path, before); }
    Kept(const Kept&) = delete;
    Kept& operator=(const Kept&) = delete;
};

// Runs the game unseen with a script of the menu, the lines separated by ';'. FUTURECOP_MENU_TEST lets the menu open.
int run_menu(const std::string& game, const std::string& script, const std::wstring& switches, std::string& text,
             bool allowed = true) {
    const std::wstring route = fcop::test::exe_folder() + L"\\test-menu.route";
    std::string lines = script;
    std::replace(lines.begin(), lines.end(), ';', '\n');
    put(route, lines);
    _putenv_s("FUTURECOP_MENU_TEST", allowed ? "1" : "");
    const int code = run_app(L"-data \"" + fcop::test::full_path(fcop::test::wide(game)) + L"\" -skipintro " +
                                 switches + L" -script \"" + route + L"\"",
                             text);
    _putenv_s("FUTURECOP_MENU_TEST", "");
    DeleteFileW(route.c_str());
    return code;
}

size_t times(const std::string& text, const std::string& part) {
    size_t n = 0;
    for (size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1)) ++n;
    return n;
}

std::string repeated(const std::string& line, int n) {
    std::string out;
    for (int i = 0; i < n; ++i) out += line;
    return out;
}

}  // namespace

RE_TEST_DATA(menu_teleporter_reaches_every_level_of_the_data) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const std::vector<fcop::Destination> all = fcop::destinations(root);
    check(all.size() == 15, "15 levels: " + std::to_string(all.size()));
#ifdef _WIN32
    // Every mission file of the folder is one of them.
    WIN32_FIND_DATAW found;
    const HANDLE list = FindFirstFileW((root + L"\\missions\\*").c_str(), &found);
    for (bool more = list != INVALID_HANDLE_VALUE; more; more = FindNextFileW(list, &found) != 0) {
        const std::wstring name = found.cFileName;
        if (name.find(L'.') != std::wstring::npos || _wcsicmp(name.c_str(), L"GlblData") == 0) continue;
        check(std::any_of(all.begin(), all.end(),
                          [&](const fcop::Destination& d) { return _wcsicmp(d.container.c_str(), name.c_str()) == 0; }),
              "in the teleporter: " + fcop::utf8(name));
    }
    FindClose(list);
#endif
    // From the main menu into the first level, from each into the next: every one is loaded and played once.
    std::string script = "wait 300;key f10;key pageup;key down;key down;key enter;mission;where;";
    for (size_t i = 1; i < all.size(); ++i)
        script += "key f10;key up;key up;key right;key down;key down;key enter;mission;where;";
    const Kept save(L"\\futurecop.sav");
    put(save.path, "my game");
    std::string text;
    const int code = run_menu(game_dir, script + "quit", L"-cheats", text);
    check(code == 0, "exit " + std::to_string(code) + ": " + text);
    for (const fcop::Destination& d : all) check(times(text, "teleport to " + d.name) == 1, "reached " + d.name);
    check(times(text, "screen loading ") >= 1 && times(text, "\nmission at ") == all.size(), "each level runs");
    check(content(save.path) == "my game", "no jump writes the saved game");
}

RE_TEST_DATA(menu_takes_its_keys_and_changes_settings_at_once) {
    const Kept ini(L"\\futurecop.ini"), save(L"\\futurecop.sav");
    put(ini.path, "");
    put(save.path, "");
    const std::wstring shot = fcop::test::exe_folder() + L"\\test-menu.bmp";
    std::string text;
    // LAX1 (six to the right), won by the cheat of the original: the second map follows with its loading picture.
    // There F10 with F1 types a cheat and opens nothing, F10 alone opens the menu. Everything: the hidden weapons.
    // Escape closes and held down does nothing in the game.
    int code = run_menu(game_dir,
                        "wait 300;key f10;key pageup;" + repeated("key right;", 6) +
                            "key down;key down;key enter;mission;cheat 24243131;mission;where;"
                            "keydown f10;key f1;keyup f10;where;key f10;key up;key right;key right;key up;" +
                            repeated("key right;", 3) +
                            "key down;key down;key enter;mission;where;"
                            "key f10;keydown escape;keyrepeat escape;keyrepeat escape;keyup escape;where;"
                            "key escape;wait 500;click 100 102;quit",
                        L"-cheats", text);
    check(code == 0, "exit " + std::to_string(code) + ": " + text);
    check(times(text, "screen loading LAX2") == 1 && times(text, "teleport to ") == 2, "both parts of mission 7");
    check(times(text, "teleport to Arena: Proving Grounds (Slim)") == 1, "from a level into an arena: " + text);
    check(times(text, "weapons 5 21 36") >= 1, "everything: the fifth weapon of every slot: " + text);
    check(times(text, "internal menu: closed") == 3, "opened and closed three times, the cheat keys opened nothing");
    fcop::Choice choice;
    choice.progress = 7;
    check(fcop::load_game(save.path, choice) && choice.progress == 0 && choice.mission == 0 && choice.crime_war &&
              !choice.secret[0] && choice.weapon[0][0] == 0,
          "after the jumps the menu holds the game of the player again");
    // Without cheats there is no teleporter. A setting counts at once and is kept: the key, then, on the tab the mouse
    // chooses, the window size.
    DeleteFileW(shot.c_str());
    code = run_menu(game_dir,
                    "wait 300;key f10;key pageup;key down;key right;key f11;key f10;key f11;click 184 151;"
                    "key right;key right;wait 100;shot " +
                        fcop::utf8(shot) + ";key f11;quit",
                    L"", text);
    check(code == 0, "exit " + std::to_string(code) + ": " + text);
    check(times(text, "Teleporter") == 0, "no teleporter without cheats: " + text);
    check(times(text, "internal menu: Controls menu_key F11") == 2, "F11 opens it now, F10 does not: " + text);
    check(times(text, "internal menu: closed") == 2, "F11 closes it as well: " + text);
    fcop::Image frame;
    check(fcop::load_bmp(shot, frame) && frame.width == 960 && frame.height == 720,
          "the window has the chosen size: " + std::to_string(frame.width) + "x" + std::to_string(frame.height));
    const std::string kept = fcop::test::ascii(content(ini.path));
    check(kept.find("menu_key=F11") != std::string::npos && kept.find("width=960") != std::string::npos &&
              kept.find("height=720") != std::string::npos,
          "both are in the ini: " + kept);
    DeleteFileW(shot.c_str());
    // Unseen and not asked for, the menu stays shut.
    code = run_menu(game_dir, "wait 300;key f10;wait 100;quit", L"-cheats", text, false);
    check(code == 0 && times(text, "internal menu") == 0, "shut in background mode: " + text);
}

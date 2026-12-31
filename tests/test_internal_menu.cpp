// The menu behind F10 and its teleporter (app/internal_menu.h), driven with the messages the keyboard sends.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/settings.h"
#include "flow/flow.h"
#include "flow/save.h"
#include "internal_menu.h"
#include "re/menu_standard.h"
#include "re/test.h"
#include "support.h"

using fcop::test::put;
using fcop::test::run_app;
using re::test::check;

namespace {

std::string content(const std::wstring& path) {
    std::string out;
    if (FILE* f = _wfopen(path.c_str(), L"rb")) {
        for (int c; (c = std::fgetc(f)) != EOF;) out += static_cast<char>(c);
        std::fclose(f);
    }
    return out;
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

// Whether FUTURECOP_MENU_TEST lets the menu open unseen.
enum class Asked { No, Yes };

// Runs the game unseen with a script of the menu, the lines separated by ';'.
int run_menu(const std::string& game, const std::string& script, const std::wstring& switches, std::string& text,
             Asked asked = Asked::Yes) {
    const std::wstring route = fcop::test::exe_folder() + L"\\test-menu.route";
    std::string lines = script;
    std::replace(lines.begin(), lines.end(), ';', '\n');
    put(route, lines);
    _putenv_s("FUTURECOP_MENU_TEST", asked == Asked::Yes ? "1" : "");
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

RE_TEST(menu_has_the_standard_tabs) {
    const std::vector<re::menu::Entry> entries = InternalMenu::entries({"one level"});
    std::string found;
    for (const std::string& problem : re::menu::standard_problems(entries.data(), entries.size())) found += problem;
    check(found.empty(), found);
    check(std::any_of(entries.begin(), entries.end(),
                      [](const re::menu::Entry& e) { return std::string_view(e.tab) == re::menu::kTabCheats; }),
          "the teleporter is in the tab Cheats");
}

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
    // Without cheats there is no tab Cheats. A setting counts at once and is kept: the key, then, on the tab the mouse
    // chooses, the window size.
    DeleteFileW(shot.c_str());
    code = run_menu(game_dir,
                    "wait 300;key f10;" + repeated("key pagedown;", 3) +
                        "key down;key enter;key i;key f11;key f11;key f10;key f11;click 200 22;"
                        "key down;key right;key right;wait 100;shot " +
                        fcop::utf8(shot) + ";key f11;quit",
                    L"", text);
    check(code == 0, "exit " + std::to_string(code) + ": " + text);
    check(times(text, "internal menu: Cheats") == 0, "no tab Cheats without cheats: " + text);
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
    code = run_menu(game_dir, "wait 300;key f10;wait 100;quit", L"-cheats", text, Asked::No);
    check(code == 0 && times(text, "internal menu") == 0, "shut in background mode: " + text);
}

// The tab Sound is the third.
RE_TEST_DATA(menu_and_ini_hold_the_volumes) {
    const Kept ini(L"\\futurecop.ini"), save(L"\\futurecop.sav");
    put(ini.path, "");
    std::string text;
    const int code = run_menu(game_dir,
                              "wait 300;key f10;key pagedown;key pagedown;key left;key down;key right;key right;"
                              "key down;" +
                                  repeated("key left;", 11) + "key f10;wait 100;quit",
                              L"", text);
    check(code == 0, "exit " + std::to_string(code) + ": " + text);
    check(times(text, "internal menu: Sound master_volume 95") == 1 &&
              times(text, "internal menu: Sound music_volume 60") == 1 &&
              times(text, "internal menu: Sound sfx_volume 0") == 1,
          "the menu shows them: " + text);
    check(times(text, "setting changed") == 13, "each counts at once: " + text);
    const fcop::Settings kept = fcop::load_settings(ini.path);
    check(kept.master_volume == 95 && kept.music_volume == 60 && kept.sfx_volume == 0 && kept.voice_volume == 50 &&
              kept.movie_volume == 50,
          "and the ini holds them: " + fcop::test::ascii(content(ini.path)));
}

// The keys and buttons stand in the tab Controls, the fourth: after the key layout and the menu key, forward, back.
RE_TEST_DATA(menu_captures_a_binding) {
    const Kept ini(L"\\futurecop.ini"), save(L"\\futurecop.sav");
    put(ini.path, "");
    std::string text;
    const int code = run_menu(game_dir,
                              "wait 300;key f10;" + repeated("key pagedown;", 3) + "key down;key down;" +
                                  "key enter;key f1;key i;"                   // F1 is refused, it waits on
                                  "key down;key enter;key escape;"            // the old key stays
                                  "key enter;key s;key delete;"               // and back to the layout
                                  "key down;key enter;key enter;key down;" +  // Enter itself, for turning right
                                  repeated("key down;", 12) +                 // to the button for forward
                                  "key right;key right;key f10;"              // forward on B
                                  "wait 100;quit",
                              L"", text);
    check(code == 0, "exit " + std::to_string(code) + ": " + text);
    const auto shown = [&](const char* row) { return times(text, std::string("internal menu: ") + row + "\n"); };
    check(shown("Controls key_forward W,Up") == 1 && shown("Controls key_forward ...") == 1 &&
              shown("Controls key_forward I") == 1,
          "the keys of the layout, then the new one: " + text);
    check(shown("Controls key_back S") == 1 && shown("Controls key_back S,Down") >= 2,
          "one key, then the layout: " + text);
    check(shown("Controls key_right Enter") == 1, "Enter as a key: " + text);
    check(shown("Controls pad_forward A") == 1 && shown("Controls pad_forward B") == 1, "and the gamepad: " + text);
    check(times(text, "setting changed") == 6, "each counts at once: " + text);
    fcop::Settings kept = fcop::load_settings(ini.path);
    check(kept.keys[0] == "I" && kept.keys[1].empty() && kept.keys[2] == "Enter" && kept.pad_buttons[0] == "B",
          "and the ini holds them: " + fcop::test::ascii(content(ini.path)));
}

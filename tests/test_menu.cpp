// Menu pictures, menu logic, mouse mapping, settings, films and sounds.
#ifndef _WIN32
#include <sys/wait.h>
#endif

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/settings.h"
#include "data/menu_art.h"
#include "flow/flow.h"
#include "flow/save.h"
#include "menu/menu.h"
#include "platform/film.h"
#include "platform/sound.h"
#include "platform/window.h"
#include "re/test.h"
#include "sim/combat.h"
#include "support.h"

using re::test::check;

namespace {

void put(std::vector<uint8_t>& out, uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

// A bottom-up 2x2 BMP with 16 or 24 bits: red, green on top, blue, white below.
std::vector<uint8_t> tiny_bmp(int bits) {
    const uint32_t pixels16[4] = {0x001F, 0x7FFF, 0x7C00, 0x03E0};  // bottom row first
    const uint32_t pixels24[4] = {0x0000FF, 0xFFFFFF, 0xFF0000, 0x00FF00};
    const int row = (2 * bits + 31) / 32 * 4;
    std::vector<uint8_t> out = {'B', 'M'};
    put(out, 54 + row * 2, 4);
    put(out, 0, 4);
    put(out, 54, 4);
    for (const uint32_t v : {40u, 2u, 2u}) put(out, v, 4);
    put(out, 1, 2);
    put(out, static_cast<uint32_t>(bits), 2);
    for (int i = 0; i < 6; ++i) put(out, 0, 4);
    for (int y = 0; y < 2; ++y) {
        const size_t start = out.size();
        for (int x = 0; x < 2; ++x) put(out, (bits == 16 ? pixels16 : pixels24)[y * 2 + x], bits / 8);
        out.resize(start + row, 0);
    }
    return out;
}

std::wstring data_root(const std::string& game_dir) {
    return fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
}

fcop::MenuArt real_art(const std::string& game_dir) {
    fcop::MenuArt art;
    check(fcop::load_menu_art(data_root(game_dir) + L"\\febmp.bin", art), "febmp.bin loads");
    return art;
}

// Press and release on the middle of a widget.
fcop::MenuResult click(fcop::Menu& menu, int id) {
    for (const fcop::Widget& w : menu.widgets())
        if (w.id == id) {
            const int x = w.x + w.w / 2, y = w.y + w.h / 2;
            const fcop::MenuResult pressed = menu.press(x, y);
            const fcop::MenuResult released = menu.release(x, y);
            return released.sound >= 0 ? released : pressed;
        }
    check(false, "widget " + std::to_string(id) + " is on the screen");
    return {};
}

bool plays(const fcop::MenuResult& result, const char* film) {
    return result.action == fcop::MenuAction::Film && result.film && std::strcmp(result.film, film) == 0;
}

bool has(const fcop::Menu& menu, int id) {
    for (const fcop::Widget& w : menu.widgets())
        if (w.id == id) return true;
    return false;
}

}  // namespace

RE_TEST(bmp_rows_and_colours_of_16_and_24_bit) {
    for (const int bits : {16, 24}) {
        const std::vector<uint8_t> file = tiny_bmp(bits);
        fcop::Image image;
        check(fcop::decode_bmp(file.data(), file.size(), image) && image.width == 2 && image.height == 2, "decodes");
        if (image.pixels.size() != 4) return;
        check(image.pixels[0] == 0xFF0000 && image.pixels[1] == 0x00FF00 && image.pixels[2] == 0x0000FF &&
                  image.pixels[3] == 0xFFFFFF,
              "top row first, full range colours, " + std::to_string(bits) + " bit");
        check(!fcop::decode_bmp(file.data(), file.size() - 1, image), "cut off data is rejected");
    }
}

RE_TEST(menu_art_container_is_checked) {
    std::vector<uint8_t> file;
    put(file, 2, 4);
    for (const int bits : {16, 24}) {
        const std::vector<uint8_t> picture = tiny_bmp(bits);
        file.insert(file.end(), picture.begin(), picture.end());
    }
    fcop::MenuArt art;
    check(fcop::parse_menu_art(file.data(), file.size(), art) && art.size() == 2, "two pictures");
    check(fcop::menu_picture(art, 0) == nullptr && fcop::menu_picture(art, 1) == &art[0] &&
              fcop::menu_picture(art, 3) == nullptr,
          "ids count from 1");
    check(!fcop::parse_menu_art(file.data(), file.size() - 1, art), "cut off");
    file.push_back(0);
    check(!fcop::parse_menu_art(file.data(), file.size(), art), "spare bytes");
}

RE_TEST(settings_file_is_written_once_and_read_back) {
    const std::wstring path = fcop::test::exe_folder() + L"\\test-settings.ini";
    DeleteFileW(path.c_str());
    fcop::Settings s = fcop::load_settings(path);
    check(s.skip_intro && s.blur_borders && !s.fullscreen && !s.integer_scale && s.width == 0, "defaults");
    check(GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES, "the file is created");
    check(fcop::load_settings(path).skip_intro, "the written file says the same");
    if (FILE* f = _wfopen(path.c_str(), L"wb")) {
        std::fputs(
            "[futurecop]\nskip_intro=0\nwindow=Borderless\nwidth=1280\nheight=960\ninteger_scale=1\nborders=black\n",
            f);
        std::fclose(f);
    }
    s = fcop::load_settings(path);
    check(!s.skip_intro && s.fullscreen && s.width == 1280 && s.height == 960 && s.integer_scale && !s.blur_borders,
          "values are read");
    DeleteFileW(path.c_str());
}

RE_TEST(mouse_arrives_in_picture_coordinates_at_any_window_size) {
    const fcop::Image picture{640, 480, std::vector<uint32_t>(640u * 480u, 0x808080)};
    // The second size scales by less than 2, as on a small screen.
    for (const auto& [width, integer] : {std::pair<int, bool>{1700, false}, {1700, true}, {1028, false}}) {
        fcop::WindowOptions options;
        options.integer_scale = integer;
        options.blur_borders = true;
        fcop::Window window(L"test", width, width == 1700 ? 1000 : 749, picture, options);
        window.pump();
        window.take_input();
        for (const POINT want : {POINT{0, 0}, POINT{68, 32}, POINT{639, 479}}) {
            const POINT at = window.to_client(want.x, want.y);
            window.post_mouse(fcop::Input::Press, at);
            window.pump();
            const std::vector<fcop::Input> input = window.take_input();
            check(input.size() == 1 && input[0].type == fcop::Input::Press && input[0].x == want.x &&
                      input[0].y == want.y,
                  "click maps back to " + std::to_string(want.x) + "," + std::to_string(want.y));
        }
        fcop::Image frame;
        check(window.capture(frame) && frame.width > 0, "capture");
        if (width != 1700) continue;
        // 1700x1000 around 640x480: 2.08 fits, whole numbers give 2. The borders show the picture dimmed.
        const uint32_t side = frame.pixels[static_cast<size_t>(frame.height / 2) * frame.width + 5];
        const int grey = static_cast<int>(side & 0xFF);
        check(grey > 0x30 && grey < 0x50, "blurred border at half brightness, got " + std::to_string(grey));
    }
}

RE_TEST_DATA(menu_pictures_of_the_cd) {
    const fcop::MenuArt art = real_art(game_dir);
    check(art.size() == 178, "178 pictures");
}

RE_TEST_DATA(menu_new_game_state_and_clicks) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Menu menu(art);

    for (const fcop::Widget& w : menu.widgets())
        check(w.w > 0 && w.h > 0, "widget " + std::to_string(w.id) + " has a size");
    check(!has(menu, fcop::kZoneFilm), "no film before the first completed mission");
    check(has(menu, fcop::kBriefing) && !has(menu, fcop::kHarder + 1), "one player, Crime War");

    check(click(menu, fcop::kStart).action == fcop::MenuAction::Start, "start");
    check(std::wcscmp(fcop::mission_files(menu.choice).container, L"M2C") == 0, "first mission is M2C");
    const fcop::MenuResult briefing = click(menu, fcop::kBriefing);
    check(plays(briefing, "brief1"), "briefing 1");

    // A zone that is not reached yet stays unselected.
    check(click(menu, fcop::kZone + 1).sound == 3 && menu.choice.mission == 0, "zone 2 is locked");
    // Nothing to switch to with one weapon per slot.
    check(click(menu, fcop::kWeaponNext).sound == 8 && menu.choice.weapon[0][0] == 0, "one gun at the start");

    menu.choice.progress = 1;
    click(menu, fcop::kZone + 1);
    check(menu.choice.mission == 1, "zone 2 opens after mission 1");
    check(!has(menu, fcop::kZoneFilm), "no film button for the mission still to play");
    click(menu, fcop::kZone);
    const fcop::MenuResult after = click(menu, fcop::kZoneFilm);
    check(plays(after, "po_griff"), "a completed mission has its film");

    // All weapons: four per slot in a circle, the secret fifth stays out.
    menu.choice.progress = 8;
    for (const int slot : {0, 1, 2}) {
        for (const int want : {1, 2, 3, 0}) {
            click(menu, fcop::kWeaponNext + slot);
            check(menu.choice.weapon[0][slot] == want, "next weapon");
        }
        click(menu, fcop::kWeaponPrevious + slot);
        check(menu.choice.weapon[0][slot] == 3, "previous weapon");
    }

    check(menu.choice.difficulty[0] == 1, "normal");
    click(menu, fcop::kHarder);
    check(menu.choice.difficulty[0] == 0, "hard");
    click(menu, fcop::kHarder);
    check(menu.choice.difficulty[0] == 2, "wraps to easy");
    click(menu, fcop::kEasier);
    check(menu.choice.difficulty[0] == 0, "and back");

    click(menu, fcop::kPlayers);
    check(menu.choice.players == 2 && has(menu, fcop::kHarder + 1), "second weapon panel");
    click(menu, fcop::kWeaponNext + 3);
    check(menu.choice.weapon[1][0] == 1, "player 2 picks on the right");
    click(menu, fcop::kPlayers);

    click(menu, fcop::kMap);
    check(!menu.choice.crime_war && !has(menu, fcop::kBriefing) && !has(menu, fcop::kZone + 5),
          "Precinct Assault: no briefing, the sixth map is hidden");
    check(menu.choice.weapon[0][0] == 0, "weapons start over with the other mode");
    check(std::wcscmp(fcop::mission_files(menu.choice).container, L"ConFt") == 0, "ConFt is picked first");
    check(click(menu, fcop::kOpponentUp).sound == 0 && menu.choice.opponent[1] == 0, "no opponent level beaten yet");
    check(plays(click(menu, fcop::kHelp), "multibrf"), "help film of Precinct Assault");

    menu.reset();
    check(menu.choice.crime_war && menu.choice.progress == 0 && menu.choice.difficulty[0] == 1, "new game");
    check(plays(click(menu, fcop::kHelp), "cwrules"), "help film of Crime War");
}

// The secret map (program 0x409630): every one of the five arenas beaten up to Sky Captain at level 10 opens the sixth
// zone. The secret weapons the missions have set can be picked, in both modes.
RE_TEST_DATA(the_secret_map_and_weapons_open_in_the_menu_and_stay_in_the_save) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Flow flow(art, data_root(game_dir), true, [](fcop::Question) { return true; });
    click(flow.menu, fcop::kMap);
    for (int arena = 0; arena < 5; ++arena) {
        check(!has(flow.menu, fcop::kZone + 5), "hidden until the fifth arena is beaten");
        flow.menu.choice.arena = arena;
        for (int level = 0; level < 10; ++level) flow.arena_won(level);
        flow.leave_mission();  // the arena's film
        if (flow.screen() == fcop::Screen::Film) flow.film_finished();
    }
    check(has(flow.menu, fcop::kZone + 5), "the sixth zone is there");

    const std::wstring path = fcop::test::exe_folder() + L"\\test-secret-map.sav";
    fcop::Choice loaded;
    check(fcop::save_game(path, flow.menu.choice) && fcop::load_game(path, loaded), "saved and loaded");
    flow.menu.reset();
    check(flow.menu.choice.beaten[0] == 0, "a new game has not beaten anything");
    flow.menu.choice = loaded;
    flow.menu.choice.crime_war = false;
    click(flow.menu, fcop::kZone + 5);
    check(flow.menu.choice.arena == 5 && std::wcscmp(fcop::mission_files(flow.menu.choice).container, L"JOKE") == 0,
          "and after loading it can be picked");
    flow.press(440, 305);
    flow.release(440, 305);
    check(flow.screen() == fcop::Screen::Loading, "and started");

    for (const bool crime_war : {true, false}) {
        fcop::Menu menu(art);
        if (!crime_war) click(menu, fcop::kMap);
        menu.choice.progress = 8;
        for (const int slot : {0, 1, 2}) {
            menu.choice.secret[slot] = true;
            int seen = 0;
            for (int i = 0; i < 5; ++i) {
                click(menu, fcop::kWeaponNext + slot);
                seen |= 1 << menu.choice.weapon[0][slot];
            }
            check(seen & 16, "the secret weapon of slot " + std::to_string(slot) + " is in the circle");
            check(!crime_war || seen == 31, "all five of Crime War");
        }
    }
}

// Mission 2 won: its film, then the menu with zone 3 open. The weapons that came with zone 2 can be picked.
// A match of Precinct Assault won raises the beaten level of its arena, the tenth plays the arena's film.
RE_TEST_DATA(winning_precinct_assault_raises_the_beaten_level) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Flow flow(art, data_root(game_dir), true, [](fcop::Question) { return true; });
    click(flow.menu, fcop::kMap);
    const int arena = flow.menu.choice.arena;
    int &beaten = flow.menu.choice.beaten[arena], &chosen = flow.menu.choice.opponent[arena];
    check(!flow.arena_won(0) && beaten == 1 && chosen == 1, "level 2 is open and picked");
    check(!flow.arena_won(0) && beaten == 1, "an older level won again changes nothing");
    click(flow.menu, fcop::kOpponentDown);
    check(chosen == 0 && !flow.arena_won(0) && beaten == 1, "also when it is picked");
    chosen = 1;
    for (int level = 1; level < 9; ++level) check(!flow.arena_won(level), "no film yet");
    check(beaten == 9 && chosen == 9, "the last level is left");
    flow.press(440, 305);
    flow.release(440, 305);
    check(flow.screen() == fcop::Screen::Loading, "started from the menu");
    flow.leave_mission();
    check(flow.screen() == fcop::Screen::Menu, "leaving a match comes back to the menu and plays nothing");
    check(flow.arena_won(9) && beaten == 10 && chosen == 9, "the arena is beaten");
    flow.leave_mission();
    check(flow.screen() == fcop::Screen::Film && flow.film() == fcop::mission_files(flow.menu.choice).film, "its film");

    const std::wstring path = fcop::test::exe_folder() + L"\\test-arena.sav";
    fcop::Choice loaded;
    check(fcop::save_game(path, flow.menu.choice) && fcop::load_game(path, loaded), "saved and loaded");
    check(loaded.beaten[arena] == 10 && loaded.opponent[arena] == 9, "the beaten level comes back");
}

RE_TEST_DATA(winning_mission_2_plays_its_film_and_opens_zone_3) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Flow flow(art, data_root(game_dir), true, [](fcop::Question) { return true; });
    flow.menu.choice.progress = 1;
    click(flow.menu, fcop::kZone + 1);
    check(std::wcscmp(fcop::mission_files(flow.menu.choice).container, L"M3A") == 0, "zone 2 is M3A");
    click(flow.menu, fcop::kWeaponNext);
    click(flow.menu, fcop::kWeaponNext + 1);
    const fcop::Loadout picked = fcop::loadout(flow.menu.choice.weapon[0]);
    check(picked[0] == 2 && picked[1] == 18, "Flamethrower and Concussion Beam");
    flow.mission_won();
    check(flow.screen() == fcop::Screen::Film && flow.film() == fcop::mission_files(flow.menu.choice).film,
          "the film of the zone");
    flow.film_finished();
    check(flow.screen() == fcop::Screen::Menu && flow.menu.choice.progress == 2, "then the menu, two zones done");
    click(flow.menu, fcop::kZone + 2);
    check(flow.menu.choice.mission == 2, "zone 3 is open");
}

RE_TEST_DATA(winning_mission_3_plays_its_film_and_opens_zone_4) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Flow flow(art, data_root(game_dir), true, [](fcop::Question) { return true; });
    flow.menu.choice.progress = 2;
    click(flow.menu, fcop::kZone + 2);
    check(std::wcscmp(fcop::mission_files(flow.menu.choice).container, L"M3B") == 0, "zone 3 is M3B");
    const auto film = fcop::mission_files(flow.menu.choice).film;
    flow.mission_won();
    check(flow.screen() == fcop::Screen::Film && flow.film() == film, "the film of the zone");
    flow.film_finished();
    check(flow.screen() == fcop::Screen::Menu && flow.menu.choice.progress == 3, "then the menu, three zones done");
    click(flow.menu, fcop::kZone + 3);
    check(flow.menu.choice.mission == 3, "zone 4 is open");
    check(std::wcscmp(fcop::mission_files(flow.menu.choice).container, L"OV") == 0, "and it is OV");
}

RE_TEST_DATA(winning_mission_4_plays_its_film_and_opens_zone_5) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Flow flow(art, data_root(game_dir), true, [](fcop::Question) { return true; });
    flow.menu.choice.progress = 3;
    click(flow.menu, fcop::kZone + 3);
    check(std::wcscmp(fcop::mission_files(flow.menu.choice).container, L"OV") == 0, "zone 4 is OV");
    const auto film = fcop::mission_files(flow.menu.choice).film;
    flow.mission_won();
    check(flow.screen() == fcop::Screen::Film && flow.film() == film, "the film of the zone");
    flow.film_finished();
    check(flow.screen() == fcop::Screen::Menu && flow.menu.choice.progress == 4, "then the menu, four zones done");
    click(flow.menu, fcop::kZone + 4);
    check(flow.menu.choice.mission == 4, "zone 5 is open");
}

RE_TEST_DATA(winning_mission_5_plays_its_film_and_opens_zone_6) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Flow flow(art, data_root(game_dir), true, [](fcop::Question) { return true; });
    flow.menu.choice.progress = 4;
    click(flow.menu, fcop::kZone + 4);
    check(std::wcscmp(fcop::mission_files(flow.menu.choice).container, L"M1A1") == 0, "zone 5 is M1A1");
    const auto film = fcop::mission_files(flow.menu.choice).film;
    flow.mission_won();
    check(flow.screen() == fcop::Screen::Film && flow.film() == film, "the film of the zone");
    flow.film_finished();
    check(flow.screen() == fcop::Screen::Menu && flow.menu.choice.progress == 5, "then the menu, five zones done");
    click(flow.menu, fcop::kZone + 5);
    check(flow.menu.choice.mission == 5, "zone 6 is open");
}

RE_TEST_DATA(menu_buttons_fire_on_release_over_the_same_button) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Menu menu(art);
    fcop::Image before, held, after;
    menu.compose(before);
    check(menu.press(430, 300).action == fcop::MenuAction::None, "press on START");
    menu.compose(held);
    check(held.pixels != before.pixels, "the pressed picture shows");
    menu.move(10, 10);
    menu.compose(after);
    check(after.pixels == before.pixels, "and goes when the mouse leaves");
    check(menu.release(10, 10).action == fcop::MenuAction::None, "released elsewhere: no click");
    menu.press(430, 300);
    check(menu.release(430, 300).action == fcop::MenuAction::Start, "released on it: click");
    check(menu.press(5, 5).sound == 3, "a click on nothing");
}

RE_TEST_DATA(every_mission_of_the_menu_has_its_files) {
    const std::wstring missions = data_root(game_dir) + L"\\missions\\";
    fcop::Choice c;
    for (const bool crime : {true, false})
        for (int i = 0; i < (crime ? 8 : 6); ++i) {
            c.crime_war = crime;
            (crime ? c.mission : c.arena) = i;
            const fcop::MissionFiles files = fcop::mission_files(c);
            check(GetFileAttributesW((missions + files.container).c_str()) != INVALID_FILE_ATTRIBUTES, "container");
            fcop::Image picture;
            check(fcop::load_bmp(missions + files.loading_picture + L".BMP", picture) && picture.width == 640 &&
                      picture.height == 480,
                  "loading picture");
        }
}

RE_TEST_DATA(menu_sounds_are_in_the_exe_of_the_cd) {
    const fcop::MenuSounds sounds(data_root(game_dir) + L"\\FCopLAPD.exe");
    for (int i = 0; i < 9; ++i) check(sounds.has(i), "sound " + std::to_string(i));
}

RE_TEST_DATA(every_film_of_the_game_decodes) {
    const std::wstring folder = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\Video\\";
    for (const wchar_t* name :
         {L"ea_logo", L"intro",     L"credits",   L"cwrules", L"multibrf",  L"brief1",   L"brief2",
          L"brief3",  L"brief4",    L"brief5",    L"brief6",  L"brief7",    L"brief8",   L"po_griff",
          L"po_zuma", L"po_walka",  L"po_venice", L"po_hell", L"po_studio", L"po_space", L"po_lbeach",
          L"po_slim", L"po_jungle", L"po_hk",     L"po_ovmp", L"po_mp",     L"po_joke"}) {
        const std::string label = fcop::test::utf8(name);
        const auto film = fcop::Film::open(folder + name + L".mpg", false);
        check(film != nullptr, label + ".mpg opens");
        if (!film) continue;
        fcop::Image frame;
        bool got = false;
        for (int i = 0; i < 300 && !got; ++i, Sleep(10)) got = film->frame(frame);
        check(got && frame.width >= 160 && frame.height >= 120, label + ".mpg delivers a picture");
    }
}

RE_TEST_DATA(a_film_reports_its_end) {
    const auto film =
        fcop::Film::open(fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\Video\\ea_logo.mpg", false);
    check(film != nullptr, "opens");
    bool done = false;
    for (int i = 0; i < 3000 && film && !done; ++i, Sleep(10)) done = film->finished();
    check(done, "the end arrives, the program does not stay on the film");
}

#ifdef _WIN32
RE_TEST_DATA(a_film_that_hangs_is_given_up) {
    _putenv_s("FUTURECOP_FILM_HANG", "1");  // its thread stops after the start, as if DirectShow blocked
    const DWORD begin = GetTickCount();
    {
        const auto film =
            fcop::Film::open(fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\Video\\ea_logo.mpg", false);
        check(film != nullptr, "opens");
        bool done = false;
        for (int i = 0; i < 3000 && film && !done; ++i, Sleep(10)) done = film->finished();
        check(done, "without a new picture it counts as finished");
    }
    _putenv_s("FUTURECOP_FILM_HANG", "");
    check(GetTickCount() - begin < 60 * 1000, "closing it does not wait for the stuck thread");
}
#endif

#ifndef _WIN32
// The 5.46 s of the logo and the 67 ms in front of them are all handed out, the pictures wait for the sound, and no
// decoder stays behind.
RE_TEST_DATA(a_film_with_sound_plays_to_its_end_and_leaves_no_process) {
    const std::wstring path = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\Video\\ea_logo.mpg";
    constexpr bool kWithSound = true;
    const DWORD begin = GetTickCount();
    {
        const auto film = fcop::Film::open(path, kWithSound, 0.5F);
        check(film != nullptr, "opens");
        if (!film) return;
        bool done = false;
        for (int i = 0; i < 3000 && !done; ++i, Sleep(10)) done = film->finished();
        const fcop::Film::Sound sound = film->sound();
        check(done && sound.seconds > 5.5 && sound.seconds < 5.55 && sound.peak > 100,
              std::to_string(sound.seconds) + " s of sound, peak " + std::to_string(sound.peak));
        const int ms = fcop::passed_ms(GetTickCount(), begin);
        check(ms > 5400 && ms < 9000, "in its own time: " + std::to_string(ms) + " ms");
    }
    {
        const auto film = fcop::Film::open(path, kWithSound);
        Sleep(300);  // the decoder of the sound waits for room, the one of the pictures too
        check(film != nullptr, "opens again");
    }
    check(waitpid(-1, nullptr, WNOHANG) < 0 && errno == ECHILD, "both decoders are gone");
}

// The sound track cut off: it plays as without sound.
RE_TEST_DATA(a_film_without_a_sound_track_plays) {
    const std::string from =
        fcop::test::utf8(fcop::test::full_path(fcop::test::wide(game_dir) + L"/Video/ea_logo.mpg"));
    const std::wstring silent = fcop::test::exe_folder() + L"\\silent-film.mpg";
    const std::string to = fcop::test::utf8(fcop::test::full_path(silent));
    const std::string command = "ffmpeg -v error -nostdin -y -i '" + from + "' -an -c copy -t 2 -f mpeg '" + to + "'";
    check(std::system(command.c_str()) == 0, "ffmpeg cuts the sound off");
    constexpr bool kWithSound = true;
    const auto film = fcop::Film::open(silent, kWithSound);
    check(film != nullptr, "opens");
    bool done = false;
    const DWORD begin = GetTickCount();
    for (int i = 0; i < 1000 && film && !done; ++i, Sleep(10)) done = film->finished();
    const int ms = fcop::passed_ms(GetTickCount(), begin);
    check(done && ms > 1500 && ms < 5000, "ends in its own time: " + std::to_string(ms) + " ms");
    check(film && film->sound().seconds == 0, "no sound");
    DeleteFileW(silent.c_str());
}
#endif

RE_TEST(missing_film_is_refused) {
    check(fcop::Film::open(fcop::test::exe_folder() + L"\\no-such.mpg", false) == nullptr, "no film");
}

RE_TEST_DATA(winning_mission_6_plays_its_film_and_opens_zone_7) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Flow flow(art, data_root(game_dir), true, [](fcop::Question) { return true; });
    flow.menu.choice.progress = 5;
    click(flow.menu, fcop::kZone + 5);
    check(std::wcscmp(fcop::mission_files(flow.menu.choice).container, L"Un") == 0, "zone 6 is Un");
    const auto film = fcop::mission_files(flow.menu.choice).film;
    flow.mission_won();
    check(flow.screen() == fcop::Screen::Film && flow.film() == film, "the film of the zone");
    flow.film_finished();
    check(flow.screen() == fcop::Screen::Menu && flow.menu.choice.progress == 6, "then the menu, six zones done");
    click(flow.menu, fcop::kZone + 6);
    check(std::wcscmp(fcop::mission_files(flow.menu.choice).container, L"LAX1") == 0, "zone 7 is open");
}

// Mission 7 has two maps: the first one goes over into the second, the film comes after that.
RE_TEST_DATA(winning_mission_7_goes_on_to_its_second_part) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Flow flow(art, data_root(game_dir), true, [](fcop::Question) { return true; });
    flow.menu.choice.progress = 6;
    click(flow.menu, fcop::kZone + 6);
    check(std::wcscmp(flow.files().container, L"LAX1") == 0, "zone 7 begins in LAX1");
    const auto film = fcop::mission_files(flow.menu.choice).film;
    flow.mission_won();
    check(flow.screen() == fcop::Screen::Loading && std::wcscmp(flow.files().container, L"LAX2") == 0, "then LAX2");
    check(flow.menu.choice.progress == 6, "nothing done yet");
    flow.mission_won();
    check(flow.screen() == fcop::Screen::Film && flow.film() == film, "the film of the zone");
    flow.film_finished();
    check(flow.screen() == fcop::Screen::Menu && flow.menu.choice.progress == 7, "then the menu, seven zones done");
}

// The last mission: its film, then the menu with all eight zones done. The film can be watched again from there.
RE_TEST_DATA(winning_mission_8_plays_its_film_and_keeps_it_in_the_menu) {
    const fcop::MenuArt art = real_art(game_dir);
    if (art.size() < 177) return;
    fcop::Flow flow(art, data_root(game_dir), true, [](fcop::Question) { return true; });
    flow.menu.choice.progress = 7;
    click(flow.menu, fcop::kZone + 7);
    check(std::wcscmp(flow.files().container, L"M4A1") == 0, "zone 8 is M4A1");
    flow.mission_won();
    check(flow.screen() == fcop::Screen::Film && flow.film() == "po_lbeach", "the film of the zone");
    flow.film_finished();
    check(flow.screen() == fcop::Screen::Menu && flow.menu.choice.progress == 8, "then the menu, eight zones done");
    check(plays(click(flow.menu, fcop::kZoneFilm), "po_lbeach"), "watched again from the menu");
}

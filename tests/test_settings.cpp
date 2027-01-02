// futurecop.ini, the saved game, the Preferences dialog and the setup (the launcher is in test_launcher.cpp).
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "core/settings.h"
#include "data/menu_art.h"
#include "flow/flow.h"
#include "flow/save.h"
#include "gfx/image.h"
#include "menu/menu.h"
#include "platform/bindings.h"
#include "platform/window.h"
#include "re/key_names.h"
#include "re/test.h"
#include "support.h"

#include "core/background.h"

#ifdef _WIN32
#include "re/png.h"
#include "settings_dialog.h"
#include "settings_ids.h"
#endif

using re::test::check;

namespace {

void write(const std::wstring& path, const char* text) {
    if (FILE* f = _wfopen(path.c_str(), L"wb")) {
        std::fputs(text, f);
        std::fclose(f);
    }
}

std::string read(const std::wstring& path) {
    std::string out;
    if (FILE* f = _wfopen(path.c_str(), L"rb")) {
        for (int c; (c = std::fgetc(f)) != EOF;) out += static_cast<char>(c);
        std::fclose(f);
    }
    return out;
}

bool there(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

fcop::Choice some_progress() {
    fcop::Choice c;
    c.crime_war = false;
    c.players = 2;
    c.difficulty[1] = 0;
    c.weapon[0][1] = 2;
    c.weapon[1][2] = 3;
    c.mission = 2;
    c.arena = 3;
    c.progress = 4;
    c.beaten[3] = 6;
    c.opponent[3] = 5;
    return c;
}

bool same(const fcop::Choice& a, const fcop::Choice& b) {
    bool equal = a.crime_war == b.crime_war && a.players == b.players && a.mission == b.mission && a.arena == b.arena &&
                 a.progress == b.progress;
    for (int p = 0; p < 2; ++p) {
        equal = equal && a.difficulty[p] == b.difficulty[p];
        for (int s = 0; s < 3; ++s) equal = equal && a.weapon[p][s] == b.weapon[p][s];
    }
    for (int i = 0; i < 6; ++i) equal = equal && a.beaten[i] == b.beaten[i] && a.opponent[i] == b.opponent[i];
    return equal;
}

}  // namespace

RE_TEST(settings_are_saved_and_keep_what_the_player_wrote) {
    const std::wstring path = fcop::test::exe_folder() + L"\\test-settings-save.ini";
    write(path, "[futurecop]\r\n; my note\r\nunknown_key=7\r\nlauncher_args=-play\r\nwidth=800\r\n");
    fcop::Settings s = fcop::load_settings(path);
    s.data = L"C:\\games\\Future Cop";
    s.fullscreen = true;
    s.skip_intro = false;
    s.original_controls = true;
    s.blur_borders = false;
    s.integer_scale = true;
    s.width = 1280;
    s.height = 960;
    check(fcop::save_settings(path, s), "saved");
    const fcop::Settings back = fcop::load_settings(path);
    check(back.data == s.data && back.fullscreen && !back.skip_intro && back.original_controls && !back.blur_borders &&
              back.integer_scale && back.width == 1280 && back.height == 960,
          "every value comes back");
    check(fcop::data_folder(path) == s.data, "the data folder alone");
    const std::string text = fcop::test::ascii(read(path));
    check(text.find("; my note") != std::string::npos && text.find("unknown_key=7") != std::string::npos &&
              text.find("launcher_args=-play") != std::string::npos,
          "comments, unknown keys and the switches of the launcher stay");
    DeleteFileW(path.c_str());
    check(fcop::data_folder(path).empty() && GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES,
          "reading the data folder creates nothing");
}

RE_TEST(settings_read_the_words_of_every_launcher) {
    const std::wstring path = fcop::test::exe_folder() + L"\\test-settings-words.ini";
    write(path, "[futurecop]\r\nskip_intro=1\r\ninteger_scale=1\r\ncheats=1\r\n");
    const fcop::Settings digits = fcop::load_settings(path);
    write(path, "[futurecop]\r\nskip_intro=Yes\r\ninteger_scale=on\r\ncheats=true\r\n");
    const fcop::Settings words = fcop::load_settings(path);
    check(digits.skip_intro && words.skip_intro && digits.integer_scale && words.integer_scale && digits.cheats &&
              words.cheats,
          "a word and 1 say the same");
    write(path, "[futurecop]\r\nskip_intro=no\r\nwindow=window\r\n");
    const fcop::Settings old = fcop::load_settings(path);
    check(!old.skip_intro && !old.fullscreen, "no, and the window of an older file");
    check(fcop::save_settings(path, old), "saved");
    const std::string text = fcop::test::ascii(read(path));
    check(text.find("window=windowed") != std::string::npos, "the new word: " + text);
    DeleteFileW(path.c_str());
}

RE_TEST(settings_hold_the_volumes) {
    const std::wstring path = fcop::test::exe_folder() + L"\\test-settings-volumes.ini";
    // From before there were volumes, with one written by hand, one emptied and two out of range.
    write(path,
          "[futurecop]\r\nwidth=800\r\nmusic_volume=20\r\nvoice_volume=\r\nsfx_volume=900\r\nmovie_volume=-3\r\n");
    fcop::Settings s = fcop::load_settings(path);
    check(s.master_volume == 100 && s.music_volume == 20 && s.voice_volume == 50, "read, else the default");
    check(s.sfx_volume == 100 && s.movie_volume == 0, "0 to 100");
    int next = 11;
    for (const fcop::VolumeSetting& v : fcop::kVolumeSettings) s.*v.value = next++;
    check(fcop::save_settings(path, s), "saved");
    const fcop::Settings back = fcop::load_settings(path);
    next = 11;
    for (const fcop::VolumeSetting& v : fcop::kVolumeSettings) check(back.*v.value == next++, v.key);
    DeleteFileW(path.c_str());
    fcop::load_settings(path);  // writes the defaults
    const fcop::Settings fresh = fcop::load_settings(path), built_in;
    for (const fcop::VolumeSetting& v : fcop::kVolumeSettings)
        check(fresh.*v.value == built_in.*v.value, std::string("the new file says the default: ") + v.key);
    DeleteFileW(path.c_str());
}

RE_TEST(settings_hold_the_bindings) {
    const std::wstring path = fcop::test::exe_folder() + L"\\test-settings-bindings.ini";
    DeleteFileW(path.c_str());
    fcop::load_settings(path);  // writes the defaults
    fcop::Settings s = fcop::load_settings(path);
    for (std::size_t i = 0; i < fcop::kActionCount; ++i)
        check(s.keys[i].empty() && s.pad_buttons[i].empty(), std::string("empty: ") + fcop::kActionSettings[i].key);
    // Every key that can be used, spread over the actions, ; and = and ' among them.
    int count = 0;
    for (int key = 1; key <= 0xFF; ++key) {
        if (!fcop::can_bind(key)) continue;
        std::string& value = s.keys[static_cast<std::size_t>(count++) % fcop::kActionCount];
        value += (value.empty() ? "" : ",") + re::key_list_text({key});
    }
    s.keys[fcop::kActionCount - 1] = "'";
    s.pad_buttons[0] = "LT";
    s.pad_buttons[fcop::kActionCount - 1] = "Up";
    check(count > 100 && fcop::save_settings(path, s), "saved");
    const fcop::Settings back = fcop::load_settings(path);
    for (std::size_t i = 0; i < fcop::kActionCount; ++i)
        check(back.keys[i] == s.keys[i] && fcop::own_keys(back.keys[i]) == re::keys_from_list(s.keys[i]) &&
                  back.pad_buttons[i] == s.pad_buttons[i],
              std::string("comes back: ") + fcop::kActionSettings[i].key + "=" + back.keys[i]);
    DeleteFileW(path.c_str());
}

RE_TEST(settings_keep_a_data_folder_in_any_alphabet) {
    const std::wstring path = fcop::test::exe_folder() + L"\\test-settings-alphabet.ini";
    // An older ini: ANSI, with umlauts and a key of the player.
    write(path, "[futurecop]\r\ndata=E:\\Spiele \xE4\xF6\xFC\r\nwidth=800\r\nunknown_key=7\r\n");
    const std::wstring umlauts = fcop::data_folder(path);
    fcop::Settings s = fcop::load_settings(path);
    check(s.data == umlauts && fcop::data_folder(path) == umlauts && s.width == 800, "the old values stay");

    s.data = L"E:\\\u0418\u0433\u0440\u044B \u6E38\u620F";
    check(fcop::save_settings(path, s), "saved");
    check(fcop::load_settings(path).data == s.data && fcop::data_folder(path) == s.data, "Cyrillic and Chinese");
    check(fcop::test::ascii(read(path)).find("unknown_key=7") != std::string::npos, "unknown keys stay");

    DeleteFileW(path.c_str());
    check(fcop::save_settings(path, s) && fcop::data_folder(path) == s.data, "also into a new file");
    DeleteFileW(path.c_str());
}

RE_TEST(saved_game_comes_back_and_a_broken_one_is_refused) {
    const std::wstring path = fcop::test::exe_folder() + L"\\test-save.sav";
    DeleteFileW(path.c_str());
    fcop::Choice loaded;
    check(!fcop::load_game(path, loaded), "no file");
    check(fcop::save_game(path, some_progress()), "saved");
    check(fcop::load_game(path, loaded) && same(loaded, some_progress()), "the same choice");

    const std::string good = read(path);
    fcop::Choice untouched;
    for (const std::string& bad : {std::string("something else\n"), good.substr(0, good.size() / 2),
                                   std::string("re-futurecop save 1\n1\n1\n7\n1\n0\n")}) {
        write(path, bad.c_str());
        check(!fcop::load_game(path, untouched) && same(untouched, fcop::Choice()), "refused, choice stays");
    }
    fcop::Choice impossible = some_progress();
    impossible.progress = 1;  // below the chosen mission
    fcop::save_game(path, impossible);
    check(!fcop::load_game(path, untouched), "a mission that is not reached");
    DeleteFileW(path.c_str());
}

RE_TEST_DATA(save_and_load_buttons_keep_the_progress) {
    fcop::MenuArt art;
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    check(fcop::load_menu_art(root + L"\\febmp.bin", art), "febmp.bin loads");
    if (art.size() < 177) return;
    const std::wstring path = fcop::test::exe_folder() + L"\\test-flow.sav";
    DeleteFileW(path.c_str());

    fcop::Flow flow(art, root, true, [](fcop::Question) { return true; });
    flow.save_path = path;
    for (int i = 0; i < 4 && flow.screen() == fcop::Screen::Film; ++i) flow.film_finished();
    const auto click = [&](int id) {
        for (const fcop::Widget& w : flow.menu.widgets())
            if (w.id == id) {
                flow.press(w.x + w.w / 2, w.y + w.h / 2);
                flow.release(w.x + w.w / 2, w.y + w.h / 2);
                return;
            }
        check(false, "button " + std::to_string(id));
    };
    click(fcop::kLoad);
    check(!flow.take_message().empty(), "loading without a save says so");
    flow.menu.choice.progress = 3;
    click(fcop::kSave);
    check(!flow.take_message().empty(), "saving says so");
    flow.menu.choice.progress = 0;
    click(fcop::kLoad);
    check(flow.menu.choice.progress == 3 && flow.take_message().empty(), "the progress is back");
    click(fcop::kPreferences);
    check(flow.take_preferences() && !flow.take_preferences(), "preferences are asked for once");
    DeleteFileW(path.c_str());
}

// Dialog and setup are for Windows only (docs/macos.md).
#ifdef _WIN32
RE_TEST(settings_dialog_shows_and_returns_the_settings) {
    fcop::SettingsDialog state;
    state.exe_folder = fcop::test::exe_folder();
    state.settings.data = fcop::test::exe_folder() + L"\\no-such-folder";
    state.settings.fullscreen = true;
    state.settings.skip_intro = false;
    state.settings.blur_borders = false;
    state.settings.integer_scale = true;
    state.settings.original_controls = true;
    state.settings.width = 800;  // not in the list: stays selectable
    state.settings.height = 600;
    const HWND dlg = fcop::create_settings_dialog(nullptr, state);
    check(dlg != nullptr, "the dialog is created");
    if (!dlg) return;
    fcop::Settings read_back;
    fcop::read_settings_dialog(dlg, read_back);
    const fcop::Settings& s = state.settings;
    check(read_back.data == s.data && read_back.fullscreen && !read_back.skip_intro && !read_back.blur_borders &&
              read_back.integer_scale && read_back.original_controls && read_back.width == 800 &&
              read_back.height == 600,
          "the controls hold the settings");
    CheckDlgButton(dlg, IDC_SKIPINTRO, BST_CHECKED);
    SendDlgItemMessageW(dlg, IDC_CONTROLS, CB_SETCURSEL, 0, 0);
    SendMessageW(dlg, WM_COMMAND, IDOK, 0);
    check(!IsWindow(dlg) && state.result == fcop::DialogResult::Save && state.settings.skip_intro &&
              !state.settings.original_controls,
          "OK returns what was picked");
}

RE_TEST(setup_window_opens_off_screen) {
    const std::wstring here = fcop::test::exe_folder(), shot = here + L"\\test-window.png";
    DeleteFileW(shot.c_str());
    std::string text;
    check(fcop::test::run_program(here + L"\\re-futurecop-setup.exe",
                                  L"-quit -shot \"" + shot + L"\" /testroot \"" + here + L"\\none\"", text) == 0,
          "ends with 0: " + text);
    const std::string png = read(shot);
    re::Pixels picture;
    check(re::decode_png({reinterpret_cast<const uint8_t*>(png.data()), png.size()}, &picture) && picture.width > 300 &&
              picture.height > 150,
          "a picture of the window");
    DeleteFileW(shot.c_str());
}

RE_TEST_DATA(setup_installs_into_a_fresh_folder_and_the_game_starts_into_the_menu) {
    const std::wstring here = fcop::test::exe_folder(), setup = here + L"\\re-futurecop-setup.exe";
    const std::wstring root = here + L"\\test-setup", app = root + L"\\app", ini = app + L"\\futurecop.ini";
    const std::wstring data = fcop::test::full_path(fcop::test::wide(game_dir));
    const std::wstring test_root = L"/S /testroot \"" + root + L"\" ";
    const auto there = [](const std::wstring& path) {
        return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
    };
    std::string text;
    CreateDirectoryW(root.c_str(), nullptr);
    // The log of the setup stays in the test folder.
    wchar_t tmp[MAX_PATH] = {};
    GetEnvironmentVariableW(L"TMP", tmp, MAX_PATH);
    SetEnvironmentVariableW(L"TMP", root.c_str());

    check(fcop::test::run_program(setup, test_root + L"/game \"" + root + L"\"", text) == 3 && !there(app),
          "a folder without game data: nothing is installed");
    check(fcop::test::run_program(setup, test_root + L"/desktop /game \"" + data + L"\"", text) == 0, "installs");
    for (const wchar_t* file :
         {L"\\app\\futurecop.exe", L"\\app\\re-futurecop-launcher.exe", L"\\app\\re-futurecop-setup.exe",
          L"\\app\\LICENSE.txt", L"\\app\\NOTICE.txt", L"\\app\\OFL.txt",
          L"\\startmenu\\re-futurecop\\re-futurecop.lnk", L"\\desktop\\re-futurecop.lnk"})
        check(there(root + file), "installed " + fcop::test::utf8(file));
    check(fcop::data_folder(ini) == data, "the ini remembers the game data");

    // Only the switches an unattended run needs, no -data: the folder comes from the ini.
    const std::wstring shot = root + L"\\menu.bmp";
    check(fcop::test::run_program(app + L"\\futurecop.exe", L"-skipintro -shot \"" + shot + L"\"", text) == 0,
          "the installed game runs: " + text);
    fcop::MenuArt art;
    fcop::Image frame, menu;
    check(fcop::load_menu_art(data + L"\\FCopLAPD\\febmp.bin", art), "febmp.bin");
    if (art.size() >= 177) fcop::Menu(art).compose(menu);
    check(fcop::load_bmp(shot, frame) && frame.pixels == menu.pixels, "it shows the main menu");

    fcop::Settings mine = fcop::load_settings(ini);
    mine.fullscreen = true;
    fcop::save_settings(ini, mine);
    const std::string before = read(ini);
    check(fcop::test::run_program(setup, test_root + L"/game \"" + data + L"\"", text) == 0, "installs again");
    check(read(ini) == before && fcop::load_settings(ini).fullscreen, "an update keeps the player's settings");

    check(fcop::test::run_program(setup, test_root + L"/uninstall", text) == 0, "uninstalls");
    check(!there(app + L"\\futurecop.exe") && !there(app + L"\\re-futurecop-setup.exe") &&
              !there(root + L"\\desktop\\re-futurecop.lnk") && !there(root + L"\\startmenu\\re-futurecop"),
          "programs and shortcuts are gone");
    check(there(ini), "the settings stay");

    SetEnvironmentVariableW(L"TMP", tmp);
    for (const wchar_t* file : {L"\\app\\futurecop.ini", L"\\menu.bmp", L"\\re-futurecop-setup.log"})
        DeleteFileW((root + file).c_str());
    for (const wchar_t* dir : {L"\\app", L"\\startmenu", L"\\desktop", L""}) RemoveDirectoryW((root + dir).c_str());
}
#endif

// Ctrl+F11 is taken by the window, and what it shows is on the presented picture only.
RE_TEST(settings_the_performance_display_stays_out_of_captures) {
    const fcop::Image grey{64, 48, std::vector<std::uint32_t>(64 * 48, 0x404040)};
    re::perf::Level kept = re::perf::Level::Off;
    fcop::WindowOptions view;
    view.performance_changed = [&kept](re::perf::Level level) { kept = level; };
    fcop::Window window(L"test", 640, 480, grey, view);
    const auto ctrl_f11 = [&window] {
        window.post_key(VK_CONTROL, true);
        window.post_key(VK_F11, true);
        window.post_key(VK_CONTROL, false);
        window.pump();
        const std::vector<fcop::Input> in = window.take_input();
        return std::none_of(in.begin(), in.end(),
                            [](const fcop::Input& i) { return i.type == fcop::Input::Key && i.key == VK_F11; });
    };
    check(!ctrl_f11() && kept == re::perf::Level::Off, "shut in a test run: the key goes to the game");
    window.performance().set_allowed(true);
    fcop::Image off, clean, shown;
    check(window.capture(off), "captured");
    for (const re::perf::Level level : {re::perf::Level::Small, re::perf::Level::Detailed}) {
        check(ctrl_f11() && kept == level && window.performance().level() == level, "the key goes on and is used up");
        for (int i = 0; i < 30; ++i) {
            window.present();
            Sleep(10);
        }
        check(window.capture(clean) && clean.pixels == off.pixels, "a capture does not hold the display");
        check(window.capture(shown, true) && shown.pixels != off.pixels, "the shown picture does");
    }
    check(ctrl_f11() && kept == re::perf::Level::Off, "and off again");
}

RE_TEST(log_for_bug_reports_is_written_only_by_a_seen_run) {
    const std::wstring folder = fcop::test::exe_folder() + L"\\test-log", file = folder + L"\\futurecop.log";
    CreateDirectoryW(folder.c_str(), nullptr);
    DeleteFileW(file.c_str());
    const bool unseen = true, seen = false;
    fcop::open_log("re-futurecop-test-log", folder, unseen);
    check(!there(file), "an unseen run writes no log");

    write(file, "from the start before\n");
    fcop::open_log("re-futurecop-test-log", folder, seen);
    re::log_line("%s", "this start");
    re::log_open("");  // closes the file
    const std::string text = read(file);
    check(text.find("this start") != std::string::npos && text.find("before") == std::string::npos,
          "a new file with this start's lines: " + text);

    DeleteFileW(file.c_str());
    RemoveDirectoryW(folder.c_str());
}

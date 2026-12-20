// futurecop.ini, the saved game and the settings dialog.
#include <windows.h>

#include <cstdio>
#include <string>

#include "core/settings.h"
#include "data/menu_art.h"
#include "flow/flow.h"
#include "flow/save.h"
#include "re/test.h"
#include "settings_dialog.h"
#include "settings_ids.h"
#include "support.h"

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
    write(path, "[futurecop]\r\n; my note\r\nunknown_key=7\r\nwidth=800\r\n");
    fcop::Settings s = fcop::load_settings(path);
    s.data = L"C:\\games\\Future Cop";
    s.fullscreen = true;
    s.skip_intro = false;
    s.original_controls = true;
    s.blur_borders = false;
    s.integer_scale = true;
    s.width = 1280;
    s.height = 960;
    s.launcher_args = L"-level M2C -play";
    check(fcop::save_settings(path, s), "saved");
    const fcop::Settings back = fcop::load_settings(path);
    check(back.data == s.data && back.fullscreen && !back.skip_intro && back.original_controls && !back.blur_borders &&
              back.integer_scale && back.width == 1280 && back.height == 960 && back.launcher_args == s.launcher_args,
          "every value comes back");
    check(fcop::data_folder(path) == s.data, "the data folder alone");
    const std::string text = read(path);
    check(text.find("; my note") != std::string::npos && text.find("unknown_key=7") != std::string::npos,
          "comments and unknown keys stay");
    DeleteFileW(path.c_str());
    check(fcop::data_folder(path).empty() && GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES,
          "reading the data folder creates nothing");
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

RE_TEST(settings_dialog_shows_and_returns_the_settings) {
    fcop::SettingsDialog state;
    state.exe_folder = fcop::test::exe_folder();
    state.launcher = true;
    state.settings.data = fcop::test::exe_folder() + L"\\no-such-folder";
    state.settings.fullscreen = true;
    state.settings.skip_intro = false;
    state.settings.blur_borders = false;
    state.settings.integer_scale = true;
    state.settings.original_controls = true;
    state.settings.width = 800;  // not in the list: stays selectable
    state.settings.height = 600;
    state.settings.launcher_args = L"-level M2C";
    const HWND dlg = fcop::create_settings_dialog(nullptr, state);
    check(dlg != nullptr, "the dialog is created");
    if (!dlg) return;
    check(!IsWindowEnabled(GetDlgItem(dlg, IDOK)), "without game data there is nothing to play");
    fcop::Settings read_back;
    fcop::read_settings_dialog(dlg, read_back);
    const fcop::Settings& s = state.settings;
    check(read_back.data == s.data && read_back.fullscreen && !read_back.skip_intro && !read_back.blur_borders &&
              read_back.integer_scale && read_back.original_controls && read_back.width == 800 &&
              read_back.height == 600 && read_back.launcher_args == s.launcher_args,
          "the controls hold the settings");
    CheckDlgButton(dlg, IDC_SKIPINTRO, BST_CHECKED);
    SendDlgItemMessageW(dlg, IDC_CONTROLS, CB_SETCURSEL, 0, 0);
    SendMessageW(dlg, WM_COMMAND, IDC_SAVE, 0);
    check(!IsWindow(dlg) && state.result == fcop::DialogResult::Save && state.settings.skip_intro &&
              !state.settings.original_controls,
          "Save returns what was picked");
}

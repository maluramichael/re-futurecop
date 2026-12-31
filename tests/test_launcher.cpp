// The launcher: a control for every setting and switch, futurecop.ini as the game reads it, and the game started
// with what was chosen.
#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "core/os.h"
#include "core/settings.h"
#include "futurecop_launcher.h"
#include "gfx/image.h"
#include "platform/bindings.h"
#include "re/launcher/canvas.h"
#include "re/launcher/standard.h"
#include "re/launcher/system.h"
#include "re/test.h"
#include "sim/player.h"
#include "support.h"

using fcop::test::ascii;
using re::test::check;
using namespace re::launcher;

namespace {

std::string content(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// What the first group of `pattern` matches in a source file.
std::set<std::string> in_source(const char* file, const char* pattern) {
    const std::string text = content(std::string(FUTURECOP_SOURCE "/") + file);
    const std::regex expression(pattern);
    std::set<std::string> out;
    for (std::sregex_iterator at(text.begin(), text.end(), expression), end; at != end; ++at) out.insert((*at)[1]);
    return out;
}

std::string listed(const std::vector<std::string>& names) {
    std::string out;
    for (const std::string& name : names) out += " " + name;
    return out;
}

// A folder of its own with a game folder that passes the check: the names the engine looks for, nothing to read.
struct Folder {
    std::string dir, game;

    explicit Folder(const char* name_of_game = "game") {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        dir = join_path(join_path(executable_dir(), "launcher-model"), std::to_string(stamp));
        game = join_path(dir, name_of_game);
        for (const char* name : {"ConFt", "GlblData", "HK", "JOKE", "LAX1", "LAX2", "M1A1", "M2C", "M3A", "M3B", "M4A1",
                                 "Mp", "OV", "OVMP", "Slim", "Un"})
            check(write_file(join_path(game, std::string("missions/") + name), "LRTC"), name);
        check(write_file(join_path(game, "missions/Load.BMP"), "x"), "Load.BMP");
    }
};

// The launcher without a window on that folder.
struct Rig {
    Folder folder;
    fcop::launcher::View view{fcop::launcher::theme()};
    fcop::launcher::Launcher own{fcop::launcher::info(), view};
    std::string ini = join_path(folder.dir, "futurecop.ini");

    // before: the ini as it is at the start, "%game%" in it is the game folder.
    explicit Rig(std::string before = {}, std::vector<std::string> args = {}) {
        const size_t at = before.find("%game%");
        if (at != std::string::npos) before.replace(at, 6, folder.game);
        if (!before.empty()) check(write_file(ini, before), "write the ini");
        std::vector<std::string> all = {"-background", "-ini", ini};
        if (at == std::string::npos) all.insert(all.end(), {"-data", folder.game});
        all.insert(all.end(), args.begin(), args.end());
        view.attach(own);
        own.start(folder.dir, all);
    }
    std::string value(const char* id) const { return own.model.value(id); }
    bool passes(const std::string& words) { return own.command_preview().find(words) != std::string::npos; }
};

struct FailureView : fcop::launcher::View {
    using View::View;
    std::string message, action;

    void offer(Severity severity, const std::string& text, const std::string& button,
               const std::function<void()>& callback) override {
        message = text;
        action = button;
        View::offer(severity, text, button, callback);
    }
};

struct FailureLauncher : fcop::launcher::Launcher {
    using Launcher::Launcher;
    bool watched = false;

protected:
    RunResult run_engine(const Run& run) override {
        watched = run.watch;
        RunResult result;
        result.started = true;
        result.ended = [] { return std::optional<int>{2}; };
        return result;
    }
};

}  // namespace

RE_TEST(launcher_every_switch_has_a_control) {
    const std::set<std::string> read = in_source("app/main.cpp", "arg == L\"(-[a-z-]+)\"");
    // The tools of developers, started by hand or with -set -NAME[=VALUE] through the launcher. -background: the
    // launcher hands it on by itself and a control for it would leave a hidden game behind.
    const std::set<std::string> command_line_only = {"-background",
                                                     "-camera",
                                                     "-difficulty",
                                                     "-level",
                                                     "-model",
                                                     "-opponent",
                                                     "-play",
                                                     "-quit",
                                                     "-script",
                                                     "-shot",
                                                     "-showcase-nomusic",
                                                     "-showcase-record",
                                                     "-showcase-speed",
                                                     "-time",
                                                     "-weapons"};
    std::vector<std::string> switches;
    std::set_difference(read.begin(), read.end(), command_line_only.begin(), command_line_only.end(),
                        std::back_inserter(switches));
    check(read.size() > 20, "the parser of the game was read:" + listed({read.begin(), read.end()}));
    const Rig rig;
    const std::vector<std::string> missing = rig.own.model.uncovered_switches(switches);
    check(missing.empty(), "no control for" + listed(missing));
    for (const Control& control : rig.own.model.controls())
        check(!control.has_arg || control.arg.name.empty() || read.count(control.arg.name),
              "the game does not know " + control.arg.name);
    for (const std::string& name : command_line_only) {
        check(read.count(name), "the game does not know " + name);
        check(rig.own.model.uncovered_switches({name}).size() == 1, "a control for " + name);
    }
}

RE_TEST(launcher_has_the_standard_pages) {
    const Rig rig;
    const std::vector<std::string> problems = standard_problems(rig.own.model);
    check(problems.empty(), "pages:" + listed(problems));
}

RE_TEST(launcher_spells_the_settings_as_every_launcher) {
    Rig rig;
    const std::vector<std::string> problems = setting_problems(rig.own.model);
    check(problems.empty(), "settings:" + listed(problems));
    check(rig.own.set("menu_key", "F11") && rig.own.problems(false).empty() && rig.passes("-menukey F11"),
          "F1 to F12: " + rig.own.command_preview());
    rig.own.set("menu_key", "K");
    check(!rig.own.problems(false).empty(), "no other key opens the menu");
}

// futurecop.ini as release 0.4.0 wrote it, with some values changed by the player.
RE_TEST(launcher_shows_the_values_of_the_last_release) {
    const std::string before =
        "; re-futurecop. Command line switches go before these values.\r\n[futurecop]\r\n"
        "data=%game%\r\nskip_intro=0\r\nwindow=window\r\nwidth=1280\r\nheight=960\r\ninteger_scale=1\r\n"
        "borders=black\r\ncontrols=original\r\nmenu_key=F11\r\ncheats=1\r\nlauncher_args=\r\n";
    Rig rig(before);
    const auto shown = [&] {
        std::string out;
        for (const char* id :
             {"skip_intro", "window", "window_size", "integer_scale", "borders", "controls", "menu_key", "cheats"})
            out += rig.value(id) + " ";
        return out;
    };
    check(shown() == "0 windowed 1280x960 1 black original F11 1 ", "as the player left them: " + shown());
    check(rig.own.save(), "save");
    const std::string expected = ascii(content(rig.ini));
    const size_t at = expected.find("window=windowed\r\n");
    check(at != std::string::npos && expected.find("skip_intro=0") != std::string::npos &&
              expected.find("menu_key=F11") != std::string::npos,
          "the new word, the rest stays: " + expected);
    const fcop::Settings game = fcop::load_settings(fcop::wide(rig.ini));
    check(!game.skip_intro && !game.fullscreen && game.width == 1280 && game.integer_scale && !game.blur_borders &&
              game.original_controls && game.menu_key == 11 && game.cheats,
          "and the game reads them");
}

RE_TEST(launcher_every_key_of_the_ini_has_a_control) {
    const std::set<std::string> written = in_source("engine/core/settings.cpp", "\"([a-z_]+)=[^\"]*\\\\r\\\\n\"");
    check(written.size() == 48, "the keys of the new file:" + listed({written.begin(), written.end()}));
    Rig rig;
    std::set<std::string> held;
    for (const Control& control : rig.own.model.controls())
        for (const IniRef& ref : control.ini) held.insert(ref.key);
    check(written == held, "one control per key of futurecop.ini:" + listed({held.begin(), held.end()}));
}

RE_TEST(launcher_keeps_ini_files_of_players) {
    const std::string before =
        "; my note\r\n[futurecop]\r\ndata=%game%\r\nskip_intro=1\r\nwindow=Borderless\r\nwidth=800\r\n"
        "height=600\r\nunknown_key=7\r\nlauncher_args=-level M2C\r\n";  // the line of an older launcher
    Rig rig(before);
    const std::string as_read = content(rig.ini);
    check(
        rig.value("window") == "borderless" && rig.value("window_size") == "800x600" && rig.value("borders") == "blur",
        "read as the game reads it: " + rig.value("window") + " " + rig.value("window_size"));
    // The engine turns an ANSI file into a Unicode one, nothing else changes.
    check(rig.own.save() && ascii(content(rig.ini)) == ascii(as_read), "nothing changed: " + ascii(content(rig.ini)));
    check(!rig.passes("-level") && rig.passes("-res 800x600"), rig.own.command_preview());

    rig.own.set("window", "windowed");
    rig.own.set("window_size", "1280x960");
    rig.own.set("controls", "original");
    check(rig.own.save(), "save");
    const std::string after = ascii(content(rig.ini));
    check(after.find("; my note") != std::string::npos && after.find("unknown_key=7") != std::string::npos &&
              after.find("launcher_args=-level M2C") != std::string::npos &&
              after.find("window=windowed\r\nwidth=1280\r\nheight=960") != std::string::npos,
          "only the changed values: " + after);
    const fcop::Settings game = fcop::load_settings(fcop::wide(rig.ini));
    check(!game.fullscreen && game.width == 1280 && game.height == 960 && game.original_controls && game.skip_intro &&
              game.data == fcop::wide(rig.folder.game),
          "and the game reads them back");
}

// A game folder outside the code page, typed into an ini from before the file was Unicode.
RE_TEST(launcher_saves_a_game_folder_in_any_alphabet) {
    Rig rig("[futurecop]\r\ndata=%game%\r\n");
    const Folder other("\xD0\x98\xD0\xB3\xD1\x80\xD1\x8B \xE6\xB8\xB8\xE6\x88\x8F");  // UTF-8, as anvil takes it
    rig.own.set("game_dir", other.game);
    check(rig.own.save(), "saved");
    check(fcop::load_settings(fcop::wide(rig.ini)).data == fcop::wide(other.game), "and the game reads it back");
}

RE_TEST(launcher_writes_a_new_ini_with_its_comments) {
    Rig rig;
    check(!file_exists(rig.ini), "nothing is written when the launcher opens");
    rig.own.set("borders", "black");
    check(rig.own.save(), "save");
    const std::string after = ascii(content(rig.ini));
    check(after.find("; re-futurecop.") == 0 && after.find("borders=black") != std::string::npos, "new file: " + after);
}

RE_TEST(launcher_reads_odd_values_as_the_game_does) {
    Rig rig("[futurecop]\r\nskip_intro=yes\r\nwidth=800\r\nborders=none\r\ncontrols=ORIGINAL\r\nsfx_volume=900\r\n");
    check(rig.value("skip_intro") == "1" && rig.value("window_size") == "0x0" && rig.value("borders") == "blur" &&
              rig.value("controls") == "original",
          rig.value("skip_intro") + " " + rig.value("window_size") + " " + rig.value("borders"));
    check(rig.value("sfx_volume") == "100" && rig.value("music_volume") == "50", "volumes " + rig.value("sfx_volume"));
    check(rig.own.problems(false).empty(), "nothing to complain about");
}

RE_TEST(launcher_writes_the_bindings_the_game_reads) {
    // Names of an older spelling, one nobody knows, one that is taken and a button in small letters.
    Rig rig("[futurecop]\r\nkey_jump=return,Nothing,k\r\nkey_gun=F10\r\npad_jump=lb\r\npad_gun=Z\r\n");
    check(rig.value("key_jump") == "Enter,K" && rig.value("key_gun").empty() && rig.value("pad_jump") == "LB" &&
              rig.value("pad_gun").empty(),
          "read as the game reads them: " + rig.value("key_jump") + " " + rig.value("pad_jump"));
    rig.own.set("key_action", "Comma,;");
    rig.own.set("key_map", "=");
    rig.own.set("pad_view", "RT");
    check(rig.own.problems(false).empty() && rig.own.save(), "saved");
    const fcop::Settings game = fcop::load_settings(fcop::wide(rig.ini));
    const fcop::Bindings bindings = fcop::bindings_of(game, fcop::Layout::Modern);
    check(fcop::keys_of(bindings, fcop::kAction) == "Comma,;" && fcop::keys_of(bindings, fcop::kMapKey) == "=" &&
              fcop::keys_of(bindings, fcop::kJump) == "Enter,K" && fcop::pad_of(bindings, fcop::kView) == "RT",
          "and the game reads them back: " + fcop::keys_of(bindings, fcop::kAction));
    const auto pressed = [&](const char* name, int code) {
        ui::KeyInput input;
        input.name = name;
        input.code = code;
        return rig.view.key_name(input);
    };
    check(pressed("\xC3\x96", 0xC0) == "`" && pressed("<", 0xE2) == "0xE2", "keys of a German keyboard by their code");
    check(pressed(",", 0) == "Comma" && pressed("K", 0) == "K", "without a code by the name");
    check(pressed("F1", 0x70) == "F1" && pressed("Escape", 0x1B).empty(), "F1 to F12 for the menu key");
    rig.own.set("key_action", "F1");
    check(!rig.own.problems(false).empty(), "the cheat keys cannot be used");
}

RE_TEST(launcher_passes_the_settings_when_unattended) {
    Rig rig;
    check(rig.passes("-windowed") && rig.passes("-borders blur") && rig.passes("-controls modern") &&
              rig.passes("-data ") && !rig.passes("-res") && !rig.passes("-level"),
          "unattended runs get the settings as switches: " + rig.own.command_preview());
}

// No data= and no -data: the folder of the launcher is the game folder, as a player on Linux puts it together.
RE_TEST(launcher_takes_the_data_beside_it) {
    const Folder folder;
    fcop::launcher::View view{fcop::launcher::theme()};
    fcop::launcher::Launcher own{fcop::launcher::info(), view};
    view.attach(own);
    own.start(folder.game, {"-background", "-ini", join_path(folder.dir, "futurecop.ini")});
    check(own.folder_state().ok, own.folder_state().text);
}

RE_TEST(launcher_reads_ini_beside_the_program) {
    const Folder folder;
    const std::string ini = join_path(folder.dir, "futurecop.ini");
    check(write_file(ini, "[futurecop]\nwidth=1280\nheight=960\n"), "write the old ini beside the launcher");
    fcop::launcher::View view{fcop::launcher::theme()};
    Info info = fcop::launcher::info();
    info.id = "re-futurecop-test-existing-ini";
    fcop::launcher::Launcher own{info, view};
    view.attach(own);
    set_env("FUTURECOP_BACKGROUND", "");
    own.start(folder.dir, {"-data", folder.game});
    check(own.model.value("window_size") == "1280x960", "the existing futurecop.ini beside the program is read");
}

RE_TEST(report_start_failure) {
    const Folder folder;
    FailureView view{fcop::launcher::theme()};
    Info info = fcop::launcher::info();
    check(info.log_file == "futurecop.log", "the launcher names the game log");
    info.id = "re-futurecop-start-failure";
    FailureLauncher own{info, view};
    view.attach(own);
    view.resize(1180, 740, 1);
    set_env("FUTURECOP_BACKGROUND", "");
#ifdef _WIN32
    const char* const game = "futurecop.exe";
#else
    const char* const game = "futurecop";
#endif
    check(write_file(join_path(folder.dir, game), ""), "place the fake game executable");
    own.start(folder.dir, {"-data", folder.game});

    const std::string shots = join_path(FUTURECOP_SOURCE, ".tmp");
    check(make_dirs(shots), "create the local screenshot folder");
    const std::string before = join_path(shots, "futurecop-start-before.png");
    check(write_file(before, re::launcher::ui::encode_png(view.render().picture())), "save launcher before Play");

    check(own.play(), "Play starts the watched game: " + own.play_problem() + " / " +
                          (view.message.empty() ? std::string("no message") : view.message));
    check(own.watched, "the launcher asks the process runner to watch the game");
    view.tick(0.01);

    const std::string expected =
        "The game ended right after the start. The log says why: " + join_path(folder.dir, "futurecop.log");
    check(view.message == expected && view.action == "Open the log", "the error names the log and offers to open it");
    const std::string shot = join_path(shots, "futurecop-start-after.png");
    check(write_file(shot, re::launcher::ui::encode_png(view.render().picture())),
          "save the failed-start launcher image");
}

RE_TEST(launcher_says_what_is_wrong) {
    Rig rig;
    rig.own.set("window_size", "800");
    check(!rig.own.problems(false).empty(), "a size without a height");
    check(write_file(join_path(rig.folder.game, "missions/LAX1"), "CTRL"), "the file of the PlayStation");
    rig.own.recheck();
    check(!rig.own.folder_state().ok && rig.own.folder_state().text.find("big-endian") != std::string::npos,
          rig.own.folder_state().text);
    check(rig.own.set("game_dir", "") && !rig.own.folder_state().ok, "no folder: " + rig.own.folder_state().text);
}

RE_TEST(launcher_box_is_readable) {
    const std::vector<std::string> problems = ui::theme_problems(fcop::launcher::theme());
    check(problems.empty(), "colours:" + listed(problems));
}

RE_TEST(launcher_draws_itself_off_screen) {
    const std::string shot = join_path(executable_dir(), "test-launcher.png");
    std::string text;
    check(fcop::test::run_program(fcop::test::exe_folder() + L"\\re-futurecop-launcher.exe",
                                  L"-shot \"" + fcop::wide(shot) + L"\"", text) == 0,
          "ends with 0: " + text);
    check(content(shot).compare(0, 4, "\x89PNG") == 0, "a picture of the window");
    std::remove(shot.c_str());
}

RE_TEST(launcher_box_has_the_pictures_of_the_game) {
    const ui::Theme t = fcop::launcher::theme();
    check(t.title.width >= 940 && t.title.height >= 1110, "launcher/art/title.png");
    check(!t.lettering.empty() && !t.spine.empty() && !t.icon.empty(), "lettering, spine and icon");
}

RE_TEST_DATA(launcher_starts_the_game_with_the_chosen_settings) {
    const Folder folder;
    const std::string shot = join_path(folder.dir, "menu.bmp"), route = join_path(folder.dir, "menu.route");
    check(write_file(route, "wait 500\nshot " + shot + "\nquit\n"), "write the route");
    const std::wstring args = L"-background -ini \"" + fcop::wide(join_path(folder.dir, "futurecop.ini")) +
                              L"\" -data \"" + fcop::test::full_path(fcop::test::wide(game_dir)) +
                              L"\" -set window_size=1280x960 -set \"-script=" + fcop::wide(route) + L"\" -play";
    std::string text;
    check(fcop::test::run_program(fcop::test::exe_folder() + L"\\re-futurecop-launcher.exe", args, text) == 0,
          "Play waits for the game and returns its code: " + text);
    fcop::Image frame;
    const bool taken = fcop::load_bmp(fcop::wide(shot), frame);
    check(taken && frame.width == 1280 && frame.height == 960,
          "a window of the chosen size: " + std::to_string(frame.width) + "x" + std::to_string(frame.height));
}

// What players of the other game rebuilds reported and this game must not get (docs/building.md). The names
// report_... are looked for by the family check.
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <random>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "core/background.h"
#include "core/os.h"
#include "core/settings.h"
#include "data/game_data.h"
#include "flow/save.h"
#include "flow/start_log.h"
#include "menu/menu.h"
#include "platform/film.h"
#include "platform/window.h"
#include "re/test.h"
#include "re/user_dir.h"
#include "support.h"

using re::test::check;

namespace {

std::string content(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// The engine's paths are spelled with \\, which only _wfopen reads on Linux and macOS too.
using File = std::unique_ptr<FILE, int (*)(FILE*)>;

void write(const std::wstring& path, const std::string& bytes) {
    const File f(_wfopen(path.c_str(), L"wb"), &std::fclose);
    check(f && std::fwrite(bytes.data(), 1, bytes.size(), f.get()) == bytes.size(), "write " + fcop::utf8(path));
}

std::string read(const std::wstring& path) {
    std::string out;
    if (const File f{_wfopen(path.c_str(), L"rb"), &std::fclose})
        for (int c = std::fgetc(f.get()); c != EOF; c = std::fgetc(f.get())) out += static_cast<char>(c);
    return out;
}

// The folders of the path below the test exe, made one by one; the full path comes back.
std::wstring folder(const std::vector<std::wstring>& names) {
    std::wstring path = fcop::test::exe_folder();
    for (const std::wstring& name : names) {
        path += L"\\" + name;
        CreateDirectoryW(path.c_str(), nullptr);
    }
    return path;
}

// The longest list of numbers or run of \x escapes outside comments, and whether there is inline assembly.
struct Scan {
    int table = 0;
    bool assembly = false;
};

bool word(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

// Past the quote that closes what opens at i, counting the \x escapes on the way.
size_t past_quote(const std::string& text, size_t i, int& escapes) {
    const char quote = text[i];
    for (++i; i < text.size() && text[i] != quote && text[i] != '\n'; ++i) {
        if (text[i] != '\\' || i + 1 >= text.size()) continue;
        if (text[++i] == 'x') ++escapes;
    }
    return i + 1;
}

// Past the comment that starts at i, i itself when none does.
size_t past_comment(const std::string& text, size_t i) {
    if (text.compare(i, 2, "//") == 0) return std::min(text.size(), text.find('\n', i));
    if (text.compare(i, 2, "/*") != 0) return i;
    const size_t end = text.find("*/", i + 2);
    return end == std::string::npos ? text.size() : end + 2;
}

Scan scan(const std::string& text) {
    const std::set<std::string> assembly = {"asm", "_asm", "__asm", "__asm__"};
    Scan out;
    int run = 0;
    for (size_t i = 0; i < text.size();) {
        const char c = text[i];
        const size_t after = past_comment(text, i);
        int escapes = 0;
        if (after != i) {
            i = after;
        } else if (c == '"') {
            i = past_quote(text, i, escapes);
            out.table = std::max(out.table, escapes);
            run = 0;
        } else if (c == '\'' || std::isdigit(static_cast<unsigned char>(c))) {
            if (c == '\'') i = past_quote(text, i, escapes);
            while (c != '\'' && i < text.size() && (word(text[i]) || text[i] == '.' || text[i] == '\'')) ++i;
            out.table = std::max(out.table, ++run);
        } else if (word(c)) {
            const size_t from = i;
            while (i < text.size() && word(text[i])) ++i;
            out.assembly = out.assembly || assembly.count(text.substr(from, i - from)) > 0;
            run = 0;
        } else {
            // What may stand between two numbers of a list.
            if (!std::isspace(static_cast<unsigned char>(c)) && std::string(",{}+-").find(c) == std::string::npos)
                run = 0;
            ++i;
        }
    }
    return out;
}

// A made-up game folder with the mission files and nothing else.
struct MadeUp {
    std::wstring game, missions;
    std::vector<std::wstring> files;

    explicit MadeUp(const std::wstring& name, const std::wstring& without = L"")
        : game(folder({name})), missions(folder({name, L"missions"})) {
        for (const wchar_t* mission : {L"ConFt", L"GlblData", L"HK", L"JOKE", L"LAX1", L"LAX2", L"M1A1", L"M2C", L"M3A",
                                       L"M3B", L"M4A1", L"Mp", L"OV", L"OVMP", L"Slim", L"Un"})
            if (mission != without) files.push_back(missions + L"\\" + mission);
        for (const std::wstring& file : files) write(file, "LRTC");
    }
    MadeUp(const MadeUp&) = delete;
    MadeUp(MadeUp&&) = delete;
    MadeUp& operator=(const MadeUp&) = delete;
    MadeUp& operator=(MadeUp&&) = delete;
    ~MadeUp() {
        for (const std::wstring& file : files) DeleteFileW(file.c_str());
        RemoveDirectoryW(missions.c_str());
        RemoveDirectoryW(game.c_str());
    }
};

std::vector<std::string> start_lines(const std::wstring& dir, fcop::GameData& game) {
    std::vector<std::string> lines;
    game = fcop::start_game_data(dir, "1.2.3", [&](const std::string& line) { lines.push_back(line); });
    return lines;
}

bool has(const std::vector<std::string>& lines, const std::string& line) {
    return std::find(lines.begin(), lines.end(), line) != lines.end();
}

}  // namespace

RE_TEST(report_start_failure_log) {
    check(
        fcop::log_head("1.2.3", "Windows 10.0.19045, 64 bit", "English US CD") ==
            std::vector<std::string>{"futurecop 1.2.3", "system: Windows 10.0.19045, 64 bit", "edition: English US CD"},
        "the head of the log");
    const MadeUp data(L"report-start", L"M3A");
    fcop::GameData game;
    const std::vector<std::string> lines = start_lines(data.game, game);
    check(lines.size() == 5 && lines[0] == "futurecop 1.2.3" && lines[1].rfind("system: ", 0) == 0 &&
              lines[2] == "edition: unknown, no game data",
          "head first");
    check(lines[3] == "step: looking for the game data in " + fcop::utf8(data.game) &&
              lines[4].find("M3A is missing.") != std::string::npos,
          "the step and the file name last");
}

RE_TEST(report_other_edition_without_films_and_pictures_the_game_starts) {
    const MadeUp data(L"report-edition");
    fcop::GameData game;
    const std::vector<std::string> lines = start_lines(data.game, game);
    check(game.error.empty() && game.root == data.game, "usable: " + fcop::utf8(game.error));
    check(has(lines, "edition: unknown, no FCopLAPD.exe"), "no program to tell the edition by");
    for (const char* name : {"missions\\Legal_E.BMP", "missions\\Load.BMP", "film intro.mpg", "film brief8.mpg"})
        check(has(lines, std::string("left out, not there: ") + name), name);
}

RE_TEST(report_other_edition_a_missing_mission_file_says_which_and_what_to_do) {
    const MadeUp data(L"report-mission", L"Slim");
    const fcop::GameData game = fcop::find_game_data(data.game);
    check(game.root.empty() && game.error.find(L"Slim is missing.\nCopy it again") != std::wstring::npos,
          fcop::utf8(game.error));
}

RE_TEST(report_long_uptime_frame_time_at_28_days_and_across_the_wrap) {
    const DWORD days28 = 28u * 24 * 60 * 60 * 1000;
    check(fcop::passed_ms(days28 + 16, days28) == 16, "28 days after the start of the system");
    check(fcop::passed_ms(10, 0xFFFFFFF0u) == 26, "across the wrap after 49.7 days");
}

RE_TEST(report_long_uptime_a_script_wait_ends_across_the_wrap) {
    const fcop::Pause none;
    check(!none.running(0) && !none.running(28u * 24 * 60 * 60 * 1000), "no wait, however long the system runs");
    const fcop::Pause pause{0xFFFFFF00u, 1000};
    check(pause.running(0xFFFFFF10u) && pause.running(200), "still waiting on both sides of the wrap");
    check(!pause.running(1000), "and over after its length");
}

RE_TEST(report_wide_screen_the_picture_is_centred_and_the_mouse_reaches_its_corners) {
    // Full screen, and the client area of a maximised window: the title bar and the task bar take some rows.
    for (const SIZE client : {SIZE{3440, 1440}, SIZE{5120, 1440}, SIZE{3440, 1369}, SIZE{5120, 1369}})
        for (const bool whole : {false, true}) {
            const std::string label =
                std::to_string(client.cx) + "x" + std::to_string(client.cy) + (whole ? " integer" : " fitted") + ": ";
            const re::Fit fit = fcop::picture_fit(client, fcop::kMenuWidth, fcop::kMenuHeight, whole);
            const RECT to = fcop::picture_rect(fit, client, fcop::kMenuWidth, fcop::kMenuHeight);
            const LONG w = to.right - to.left, h = to.bottom - to.top;
            check(to.left >= 0 && to.top >= 0 && to.right <= client.cx && to.bottom <= client.cy,
                  label + "inside the client area");
            check(std::abs(to.left - (client.cx - to.right)) <= 1 && std::abs(to.top - (client.cy - to.bottom)) <= 1,
                  label + "centred");
            check(std::abs(3 * w - 4 * h) <= 4, label + "4:3, " + std::to_string(w) + "x" + std::to_string(h));
            for (const int x : {0, fcop::kMenuWidth - 1})
                for (const int y : {0, fcop::kMenuHeight - 1}) {
                    const POINT back = fcop::picture_of(fit, fcop::client_of(fit, x, y));
                    check(back.x == x && back.y == y, label + "a menu corner comes back");
                }
            // The outermost pixels of the drawn picture are the outermost of the menu.
            const POINT first = fcop::picture_of(fit, {to.left, to.top});
            const POINT last = fcop::picture_of(fit, {to.right - 1, to.bottom - 1});
            check(first.x == 0 && first.y == 0 && last.x == fcop::kMenuWidth - 1 && last.y == fcop::kMenuHeight - 1,
                  label + "the edges of the picture are the edges of the menu");
        }
}

RE_TEST(report_portable_the_zip_holds_what_the_setup_installs) {
    const std::string tool = content(std::filesystem::u8path(FUTURECOP_SOURCE) / "tools/build_setup.py");
    const size_t from = tool.find("PORTABLE = (");
    check(from != std::string::npos, "the list of the zip");
    const std::string list = tool.substr(from, tool.find("def has_installer", from) - from);  // CRLF on CI
    const std::regex pair("\"[^\"]+\", \"([^\"]+)\"");
    std::set<std::string> names;
    for (std::sregex_iterator at(list.begin(), list.end(), pair), end; at != end; ++at) names.insert((*at)[1]);
    check(names == std::set<std::string>{"futurecop.exe", "re-futurecop-launcher.exe", "LICENSE.txt", "NOTICE.txt",
                                         "OFL.txt"},
          "the files of the zip: " + std::to_string(names.size()));
}

#ifdef _WIN32
RE_TEST(report_portable_game_and_launcher_write_no_registry_and_ask_for_no_admin) {
    // The import names of the built programs, so anvil and the libraries count too.
    for (const wchar_t* name : {L"futurecop.exe", L"re-futurecop-launcher.exe"}) {
        const std::string exe = read(fcop::test::exe_folder() + L"\\" + name);
        const std::string label = fcop::utf8(name);
        check(exe.size() > 100000, label + " was read");
        for (const char* word : {"RegCreateKey", "RegSetValue", "requireAdministrator", "highestAvailable"})
            check(exe.find(word) == std::string::npos, label + " holds " + word);
    }
}

RE_TEST(report_portable_the_game_starts_alone_and_takes_the_folder_it_lies_in_or_is_given) {
    // Unpacked into the folder of the original, and started without the launcher. A missing mission file ends the start
    // right after the folder was chosen, and the message names it.
    const MadeUp beside(L"report-portable", L"M3A"), given(L"report-portable-given", L"Slim");
    const std::wstring exe = beside.game + L"\\futurecop.exe";
    check(CopyFileW((fcop::test::exe_folder() + L"\\futurecop.exe").c_str(), exe.c_str(), FALSE) != 0, "copy");
    // In background mode no log file is written, the same lines go to stderr.
    std::string alone, told;
    check(fcop::test::run_program(exe, L"-background", alone) == 1, "stops: " + alone);
    check(alone.find(fcop::utf8(beside.missions) + "\\M3A is missing.") != std::string::npos, alone);
    check(fcop::test::run_program(exe, L"-background -data \"" + given.game + L"\"", told) == 1, "-data: " + told);
    check(told.find(fcop::utf8(given.missions) + "\\Slim is missing.") != std::string::npos, told);
    DeleteFileW(exe.c_str());
}
#endif

RE_TEST(report_folder_names_space_and_alphabets) {
    // Umlauts, Cyrillic and a space in one path, for the game and for the program.
    const std::wstring name = L"report \u00C4\u00F6\u00FC \u0418\u0433\u0440\u044B";
    const std::wstring game = folder({name, L"game"}), program = folder({name, L"program"});

    const std::wstring missions = folder({name, L"game", L"missions"});
    std::vector<std::wstring> files = {L"Load.BMP"};
    for (const wchar_t* mission : {L"ConFt", L"GlblData", L"HK", L"JOKE", L"LAX1", L"LAX2", L"M1A1", L"M2C", L"M3A",
                                   L"M3B", L"M4A1", L"Mp", L"OV", L"OVMP", L"Slim", L"Un"})
        files.emplace_back(mission);
    for (const std::wstring& file : files) write(missions + L"\\" + file, "LRTC");
    const fcop::GameData data = fcop::find_game_data(game);
    check(data.error.empty() && data.root == game, "the game is found: " + fcop::utf8(data.error));

    const std::wstring ini = program + L"\\futurecop.ini", sav = program + L"\\futurecop.sav";
    const std::wstring log = program + L"\\futurecop.log";
    fcop::Settings settings = fcop::load_settings(ini);
    settings.data = game;
    check(fcop::save_settings(ini, settings) && fcop::data_folder(ini) == game, "futurecop.ini");
    fcop::Choice choice, loaded;
    choice.progress = 3;
    check(fcop::save_game(sav, choice) && fcop::load_game(sav, loaded) && loaded.progress == 3, "futurecop.sav");

    constexpr bool kUnseen = false;
    fcop::open_log("re-futurecop-report-folder", program, kUnseen);
    re::log_line("report line");
    re::log_open("");  // shuts the file again
    check(read(log).find("report line") != std::string::npos, "futurecop.log");

    for (const std::wstring& path : {ini, sav, log}) DeleteFileW(path.c_str());
    for (const std::wstring& file : files) DeleteFileW((missions + L"\\" + file).c_str());
    for (const std::wstring& dir : {missions, game, program, folder({name})}) RemoveDirectoryW(dir.c_str());
}

RE_TEST(report_folder_names_no_write_rights) {
    const std::wstring base = folder({L"report-no-write"});
    const std::wstring program = folder({L"report-no-write", L"program"});
    const std::wstring user = folder({L"report-no-write", L"user"});
    const std::wstring selected = fcop::wide(re::choose_data_dir(fcop::utf8(program), fcop::utf8(user), false));
    check(selected == user, "a program folder that cannot be written uses the user folder");

    fcop::Settings settings;
    settings.width = 1280;
    settings.height = 960;
    const std::wstring ini = selected + L"\\futurecop.ini";
    check(fcop::save_settings(ini, settings), "settings save in the selected folder");
    const fcop::Settings loaded = fcop::load_settings(ini);
    check(loaded.width == settings.width && loaded.height == settings.height, "settings read back from that folder");

    DeleteFileW(ini.c_str());
    RemoveDirectoryW(user.c_str());
    RemoveDirectoryW(program.c_str());
    RemoveDirectoryW(base.c_str());
}

RE_TEST(report_movies_broken_film_is_skipped) {
    const std::wstring data = folder({L"report-film"}), videos = folder({L"report-film", L"Video"});
    std::mt19937 random(1998);
    std::string noise(1 << 16, '\0');
    for (char& byte : noise) byte = static_cast<char>(random() & 0xFF);
    // Pure noise, and noise behind the start of an MPEG stream: the second gets further into the decoder.
    for (const std::string& bytes : {noise, std::string("\0\0\x01\xBA", 4) + noise}) {
        const std::wstring path = videos + L"\\intro.mpg";
        write(path, bytes);
        const DWORD begin = GetTickCount();
        {
            constexpr bool kWithSound = false;
            const auto film = fcop::Film::open(path, kWithSound);
            // No film at all is the game going on at once. A film has to end by itself.
            bool done = !film;
            for (int i = 0; i < 3000 && !done; ++i, Sleep(10)) done = film->finished();
            check(done, "the film ends, the program does not stay on it");
        }
        check(fcop::passed_ms(GetTickCount(), begin) < 60 * 1000, "and soon, closing it too");
        DeleteFileW(path.c_str());
    }
    RemoveDirectoryW(videos.c_str());
    RemoveDirectoryW(data.c_str());
}

RE_TEST(report_no_original_content_no_assembly_and_no_byte_tables) {
    std::string list;
    for (int i = 0; i < 300; ++i) list += "0x" + std::to_string(i % 10) + ", ";
    check(scan("int a[] = {" + list + "};").table == 300 && scan("__asm { nop }").assembly &&
              scan("// __asm\nint b[] = {1, 2}; /* {" + list + "} */").table == 2,
          "the search finds what it looks for, and not in comments");

    const std::set<std::string> code = {".cpp", ".h", ".c", ".mm", ".inl", ".rc"};
    int files = 0;
    for (const char* top : {"engine", "app", "launcher", "setup"}) {
        const std::filesystem::path root = std::filesystem::u8path(FUTURECOP_SOURCE) / top;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
            const std::string kind = entry.path().extension().string();
            const std::string name = std::string(top) + "/" + entry.path().filename().string();
            check(kind != ".asm" && kind != ".s", name + " is machine code");
            if (!code.count(kind)) continue;
            ++files;
            const Scan found = scan(content(entry.path()));
            check(!found.assembly, name + " has inline assembly");
            check(found.table <= 256, name + " has a table of " + std::to_string(found.table) + " numbers");
        }
    }
    check(files > 50, "the sources were read: " + std::to_string(files));
}

RE_TEST(report_no_original_content_the_setup_carries_only_our_files) {
    // What the setup writes is what it carries, its own copy, futurecop.ini and shortcuts: nothing of the game.
    const std::filesystem::path setup = std::filesystem::u8path(FUTURECOP_SOURCE) / "setup";
    const std::string cmake = content(setup / "CMakeLists.txt");
    const std::regex payload("RCDATA \\\\\"(.*?)\\\\\"");
    std::set<std::string> carried;
    for (std::sregex_iterator at(cmake.begin(), cmake.end(), payload), end; at != end; ++at) carried.insert((*at)[1]);
    const std::set<std::string> ours = {"$<TARGET_FILE:futurecop>", "$<TARGET_FILE:futurecop_launcher>",
                                        "${CMAKE_SOURCE_DIR}/LICENSE", "${CMAKE_SOURCE_DIR}/NOTICE",
                                        "${anvil_SOURCE_DIR}/third_party/archivo/OFL.txt"};
    check(carried == ours, "the payload of the setup: " + std::to_string(carried.size()) + " files");
    check(content(setup / "setup.rc").find("RCDATA") == std::string::npos, "and none in setup.rc");
}

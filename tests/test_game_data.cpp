#include <cstdio>
#include <string>

#include "data/game_data.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

// Stand-ins with only the first four bytes of a mission file, no game content.
const wchar_t* const kNames[] = {L"ConFt", L"GlblData", L"HK",   L"JOKE", L"LAX1", L"LAX2", L"M1A1", L"M2C",
                                 L"M3A",   L"M3B",      L"M4A1", L"Mp",   L"OV",   L"OVMP", L"Slim", L"Un"};

void write(const std::wstring& path, const char* text) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    check(f != nullptr, "write stand-in");
    if (!f) return;
    std::fputs(text, f);
    std::fclose(f);
}

void fill(const std::wstring& missions, const char* magic) {
    for (const wchar_t* name : kNames) write(missions + L"\\" + name, magic);
    write(missions + L"\\Load.BMP", "BM");
}

void remove_all(const std::wstring& missions) {
    for (const wchar_t* name : kNames) DeleteFileW((missions + L"\\" + name).c_str());
    DeleteFileW((missions + L"\\Load.BMP").c_str());
    RemoveDirectoryW(missions.c_str());
}

bool contains(const std::wstring& text, const wchar_t* part) {
    return text.find(part) != std::wstring::npos;
}

}  // namespace

RE_TEST(game_data_messages_and_layouts) {
    const std::wstring base = fcop::test::exe_folder() + L"\\test-data-tree";
    const std::wstring cd = base + L"\\FCopLAPD";
    CreateDirectoryW(base.c_str(), nullptr);

    fcop::GameData data = fcop::find_game_data(base);
    check(data.root.empty() && contains(data.error, L"No Future Cop data") && contains(data.error, L"-data"),
          "empty folder names the problem and the switch");

    CreateDirectoryW((base + L"\\missions").c_str(), nullptr);
    fill(base + L"\\missions", "CTRL");
    check(contains(fcop::find_game_data(base).error, L"big-endian"), "Mac byte order is named");
    fill(base + L"\\missions", "????");
    check(contains(fcop::find_game_data(base).error, L"damaged"), "wrong magic");
    fill(base + L"\\missions", "LRTC");
    data = fcop::find_game_data(base);
    check(data.error.empty() && data.root == base, "installed layout");
    DeleteFileW((base + L"\\missions\\Un").c_str());
    check(contains(fcop::find_game_data(base).error, L"Un is missing"), "missing container is named");

    // The CD: FCopLAPD\missions wins over the big-endian MISSIONS folder next to it.
    fill(base + L"\\missions", "CTRL");
    CreateDirectoryW(cd.c_str(), nullptr);
    CreateDirectoryW((cd + L"\\missions").c_str(), nullptr);
    fill(cd + L"\\missions", "LRTC");
    data = fcop::find_game_data(base);
    check(data.error.empty() && data.root == cd, "CD layout");

    remove_all(cd + L"\\missions");
    RemoveDirectoryW(cd.c_str());
    remove_all(base + L"\\missions");
    RemoveDirectoryW(base.c_str());
}

RE_TEST_DATA(game_data_of_the_cd_is_accepted) {
    const fcop::GameData data = fcop::find_game_data(fcop::test::wide(game_dir));
    check(data.error.empty(), "own copy passes the check");
}

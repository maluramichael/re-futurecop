#include "data/game_data.h"

#include <cstdio>
#include <cstring>

#include "core/os.h"

namespace fcop {
namespace {

// The mission containers of the Windows CD (docs/spieldaten.md).
constexpr const wchar_t* kMissions[] = {L"ConFt", L"GlblData", L"HK",   L"JOKE", L"LAX1", L"LAX2", L"M1A1", L"M2C",
                                        L"M3A",   L"M3B",      L"M4A1", L"Mp",   L"OV",   L"OVMP", L"Slim", L"Un"};

bool is_dir(const std::wstring& path) {
    const DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

bool is_file(const std::wstring& path) {
    const DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// The first four bytes of a file, zeros when it cannot be read.
void read_magic(const std::wstring& path, char (&magic)[4]) {
    std::memset(magic, 0, sizeof(magic));
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return;
    if (std::fread(magic, 1, sizeof(magic), f) != sizeof(magic)) std::memset(magic, 0, sizeof(magic));
    std::fclose(f);
}

}  // namespace

GameData find_game_data(const std::wstring& dir) {
    std::wstring root = dir + L"\\FCopLAPD";
    if (!is_dir(root + L"\\missions")) root = dir;
    const std::wstring missions = root + L"\\missions\\";
    if (!is_dir(root + L"\\missions"))
        return {L"", L"No Future Cop data found in " + dir +
                         L".\nChoose the folder in the launcher, start futurecop.exe from the game folder or pass "
                         L"-data <folder>: the CD or "
                         L"an installation with FCopLAPD\\missions."};
    for (const wchar_t* name : kMissions) {
        if (!is_file(missions + name))
            return {L"",
                    L"The game data is incomplete: " + missions + name +
                        L" is missing.\nCopy it again from your CD or installation, or choose another folder in the "
                        L"launcher."};
        char magic[4];
        read_magic(missions + name, magic);
        if (std::memcmp(magic, "CTRL", 4) == 0)
            return {L"", missions + name +
                             L" is the big-endian version from the MISSIONS folder of the CD.\nThe engine needs "
                             L"FCopLAPD\\missions."};
        if (std::memcmp(magic, "LRTC", 4) != 0)
            return {L"", L"The game data is damaged: " + missions + name + L" is not a mission file."};
    }
    std::wstring films = root + L"\\Video";
    if (!is_dir(films)) films = root + L"\\..\\Video";
    return {root, L"", films};
}

}  // namespace fcop

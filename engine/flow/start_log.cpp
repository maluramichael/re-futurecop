#include "flow/start_log.h"

#include <cstdint>
#include <cstdio>
#include <memory>

#include "core/os.h"
#include "menu/menu.h"

namespace fcop {
namespace {

bool there(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

}  // namespace

std::vector<std::string> log_head(const std::string& version, const std::string& system, const std::string& edition) {
    return {"futurecop " + version, "system: " + system, "edition: " + edition};
}

std::string edition_of(const std::wstring& root) {
    if (root.empty()) return "unknown, no game data";
    const std::unique_ptr<FILE, int (*)(FILE*)> file(_wfopen((root + L"\\FCopLAPD.exe").c_str(), L"rb"), &std::fclose);
    FILE* f = file.get();
    if (!f) return "unknown, no FCopLAPD.exe";
    // Size and the time stamp of the PE header tell the releases of the program apart.
    std::uint32_t pe = 0, stamp = 0;
    if (std::fseek(f, 0x3C, SEEK_SET) != 0 || std::fread(&pe, sizeof(pe), 1, f) != 1 || pe > 0x10000 ||
        std::fseek(f, static_cast<long>(pe) + 8, SEEK_SET) != 0 || std::fread(&stamp, sizeof(stamp), 1, f) != 1)
        stamp = 0;
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    if (size == 672256 && stamp == 0x3639201A) return "English US CD";
    char text[96];
    std::snprintf(text, sizeof(text), "not tried (FCopLAPD.exe of %ld bytes, stamp %08x)", size,
                  static_cast<unsigned>(stamp));
    return text;
}

GameData start_game_data(const std::wstring& dir, const std::string& version,
                         const std::function<void(const std::string&)>& say) {
    const GameData game = find_game_data(dir);
    for (const std::string& line : log_head(version, system_name(), edition_of(game.root))) say(line);
    say("step: looking for the game data in " + utf8(dir));
    if (!game.error.empty()) {
        say(utf8(game.error));
        return game;
    }
    const OptionalFiles optional = optional_files();
    for (const std::wstring& picture : optional.pictures)
        if (!there(game.root + L"\\" + picture)) say("left out, not there: " + utf8(picture));
    for (const std::wstring& film : optional.films)
        if (!there(game.films + L"\\" + film + L".mpg")) say("left out, not there: film " + utf8(film) + ".mpg");
    return game;
}

}  // namespace fcop

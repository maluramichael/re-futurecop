#pragma once
#include <string>

namespace fcop {

struct GameData {
    std::wstring root;   // folder that holds missions\, empty on error
    std::wstring error;  // message for the player, empty when the data is usable
    std::wstring films;  // folder of the films, which may not be there
};

// Looks for the data below dir: dir\FCopLAPD (the CD) or dir itself (an installation). Checks that all mission
// containers are there and are the little-endian Windows version. Pictures and films may be missing (menu.h,
// optional_files), the game starts without them.
GameData find_game_data(const std::wstring& dir);

}  // namespace fcop

#pragma once
#include <string>

namespace fcop {

struct GameData {
    std::wstring root;   // folder that holds missions\, empty on error
    std::wstring error;  // message for the player, empty when the data is usable
};

// Looks for the data below dir: dir\FCopLAPD (the CD) or dir itself (an installation). Checks that all mission
// containers are there and are the little-endian Windows version, and that the loading picture exists.
GameData find_game_data(const std::wstring& dir);

}  // namespace fcop

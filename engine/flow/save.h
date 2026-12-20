#pragma once
#include <string>

#include "menu/menu.h"

namespace fcop {

// The one saved game, futurecop.sav next to the exe: what the main screen holds (progress, beaten arenas, mode,
// difficulty, weapons). The original also keeps exactly one; its file format is not read.
bool save_game(const std::wstring& path, const Choice& choice);
// false when the file is missing or does not hold a valid save; choice stays as it was then.
bool load_game(const std::wstring& path, Choice& choice);

}  // namespace fcop

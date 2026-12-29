#pragma once
#include <string>

#include "re/perf.h"

namespace fcop {

// futurecop.ini next to the exe, shared by the game, the launcher and the setup. Switches on the command line go
// before it, unattended runs only take the data folder from it.
struct Settings {
    std::wstring data;  // folder with the game data, empty: the folder of the exe
    bool skip_intro = true;
    bool fullscreen = false;
    bool integer_scale = false;
    bool blur_borders = true;
    bool original_controls = false;  // the keys and buttons of the original instead of the modern ones
    int width = 0, height = 0;       // window client size, 0: the largest whole multiple of 640x480 that fits
    bool cheats = false;             // the menu behind F10 has a teleporter for testers
    int menu_key = 10;               // that menu opens on F1 to F12
    re::perf::Level performance = re::perf::kDefaultLevel;  // frames per second on the picture, Ctrl+F11
    re::perf::Corner performance_corner = re::perf::kDefaultCorner;
};

// A missing file is written with the defaults, so the player finds the keys. An older ANSI file is rewritten as
// UTF-16 on Windows (same content), so that a data folder in any alphabet survives. path must be a full path.
Settings load_settings(const std::wstring& path);
// Writes every value into the file; comments and unknown keys stay. false: the file cannot be written.
bool save_settings(const std::wstring& path, const Settings& settings);
// One key only, for a change made while the game runs; a missing file is written with the defaults first.
bool save_value(const std::wstring& path, const std::wstring& key, const std::wstring& value);
// Only the data key, without creating the file; empty when not set.
std::wstring data_folder(const std::wstring& path);

}  // namespace fcop

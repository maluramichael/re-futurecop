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
    // 0 to 100 (platform/volume.h). 50 is what the original has in a new installation.
    int master_volume = 100, sfx_volume = 50, music_volume = 50, voice_volume = 50, movie_volume = 50;
};

// The volumes as futurecop.ini, the launcher and the menu in the game name them.
struct VolumeSetting {
    const char* key;
    const char* label;
    int Settings::* value;
};
inline constexpr VolumeSetting kVolumeSettings[] = {
    {"master_volume", "Everything", &Settings::master_volume}, {"sfx_volume", "Effects", &Settings::sfx_volume},
    {"music_volume", "Music", &Settings::music_volume},        {"voice_volume", "Radio", &Settings::voice_volume},
    {"movie_volume", "Films", &Settings::movie_volume},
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

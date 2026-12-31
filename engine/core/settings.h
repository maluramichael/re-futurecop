#pragma once
#include <array>
#include <cstdlib>
#include <string>

#include "re/perf.h"
#include "re/settings_keys.h"

namespace fcop {

inline constexpr char kAppId[] = "re-futurecop";

// What a key or a pad button can do, as futurecop.ini, the launcher and the menu in the game name it: in the order of
// the bits of enum Button (sim/player.h).
struct ActionSetting {
    const char* key;
    const char* pad;
    const char* label;
};
inline constexpr ActionSetting kActionSettings[] = {
    {"key_forward", "pad_forward", "Forward"},
    {"key_back", "pad_back", "Back"},
    {"key_right", "pad_right", "Turn right"},
    {"key_left", "pad_left", "Turn left"},
    {"key_jump", "pad_jump", "Jump, brake"},
    {"key_action", "pad_action", "Action"},
    {"key_jink_right", "pad_jink_right", "Side step right"},
    {"key_jink_left", "pad_jink_left", "Side step left"},
    {"key_transform", "pad_transform", "Transform"},
    {"key_view", "pad_view", "Camera"},
    {"key_gun", "pad_gun", "Gun"},
    {"key_heavy", "pad_heavy", "Heavy weapon"},
    {"key_special", "pad_special", "Special weapon"},
    {"key_target", "pad_target", "Change target"},
    {"key_map", "pad_map", "Map"},
};
inline constexpr std::size_t kActionCount = sizeof(kActionSettings) / sizeof(kActionSettings[0]);

// futurecop.ini is shared by the game, the launcher and the setup; Anvil chooses its folder. Switches on the command
// line go before it, unattended runs only take the data folder from it.
struct Settings {
    std::wstring data;  // folder with the game data, empty: the folder of the exe
    bool skip_intro = true;
    bool fullscreen = false;
    bool integer_scale = false;
    bool blur_borders = true;
    bool original_controls = false;  // the keys and buttons of the original instead of the modern ones
    // The player's own per action, empty: as the layout (platform/bindings.h).
    std::array<std::string, kActionCount> keys, pad_buttons;
    int width = 0, height = 0;  // window client size, 0: the largest whole multiple of 640x480 that fits
    bool cheats = false;        // the menu behind F10 has a teleporter for testers
    int menu_key = 10;          // that menu opens on F1 to F12
    re::perf::Level performance = re::perf::kDefaultLevel;  // frames per second on the picture, Ctrl+F11
    re::perf::Corner performance_corner = re::perf::kDefaultCorner;
    // 0 to 100 (platform/volume.h). 50 is what the original has in a new installation.
    int master_volume = 100, sfx_volume = 50, music_volume = 50, voice_volume = 50, movie_volume = 50;
};

// A check box of the ini: the words of re::settings::parse_switch, else a number as before.
inline bool reads_on(const std::string& word) {
    return re::settings::parse_switch(word).value_or(std::atoi(word.c_str()) != 0);
}
// menu_key: 1 to 12 of "F1" to "F12", 0 for anything else.
int menu_key_number(const std::string& name);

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
// Words of older versions that are read as before get the spelling of today (window=window).
void rename_old_words(const std::wstring& path);
// Only the data key, without creating the file; empty when not set.
std::wstring data_folder(const std::wstring& path);

}  // namespace fcop

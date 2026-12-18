#pragma once
#include <string>

namespace fcop {

// futurecop.ini next to the exe. Switches on the command line go before it, unattended runs do not read it.
struct Settings {
    bool skip_intro = true;
    bool fullscreen = false;
    bool integer_scale = false;
    bool blur_borders = true;
    bool original_controls = false;  // the keys and buttons of the original instead of the modern ones
    int width = 0, height = 0;       // window client size, 0: the largest whole multiple of 640x480 that fits
};

// A missing file is written with the defaults, so the player finds the keys. path must be a full path.
Settings load_settings(const std::wstring& path);

}  // namespace fcop

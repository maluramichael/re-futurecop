#pragma once
#include "re/background.h"

namespace fcop {

// Test runs and headless shots: window off all screens, no focus, no message boxes, no sound.
inline bool background_mode() {
    return re::background_mode("FUTURECOP_BACKGROUND");
}

}  // namespace fcop

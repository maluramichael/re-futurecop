#pragma once
#include <functional>

#include "sim/player.h"

// Keys and gamepad to the buttons of the simulation. Two layouts: the one the original ships with and a modern one.
namespace fcop {

// held tells whether a virtual key is down.
unsigned key_buttons(const std::function<bool(int)>& held, bool original);

struct Pad {
    unsigned buttons = 0;
    int turn = 0;  // of the heading per step, from how far the stick is pushed
};
// The first gamepad. Nothing when there is none.
Pad read_pad(bool original);

// The first gamepad as winmm shows it, which also works on Windows XP.
struct RawPad {
    float x = 0, y = 0;  // the left stick, -1 to 1, down is positive
    float z = 0;         // both triggers, -1 the right one, 1 the left one
    int hat = -1;        // hundredths of a degree clockwise from up, -1: at rest or none
    unsigned buttons = 0;
};
// controls_win32.cpp, controls_sdl.cpp. false: there is none.
bool read_raw_pad(RawPad& out);

}  // namespace fcop

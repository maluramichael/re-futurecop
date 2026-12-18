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
// The first gamepad (winmm, so it also works on Windows XP). Nothing when there is none.
Pad read_pad(bool original);

}  // namespace fcop

#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "platform/bindings.h"
#include "platform/window.h"
#include "re/gamepad.h"

// Keys and gamepad to the buttons of the simulation.
namespace fcop {

// held tells whether a virtual key is down.
unsigned key_buttons(const std::function<bool(int)>& held, const Bindings& bindings);

struct Pad {
    unsigned buttons = 0;
    int turn = 0;  // of the heading per step, from how far the stick is pushed
};
// Of what Window::gamepad() returns. Nothing when there is no pad. The left stick always moves, whatever is bound.
Pad read_pad(const re::GamepadState& state, const Bindings& bindings);

// A gamepad with the axes and button numbers of winmm, which PadInput counts in: A B X Y, LB RB, Back Start, the
// sticks.
struct RawPad {
    float x = 0, y = 0;  // the left stick, -1 to 1, down is positive
    float z = 0;         // both triggers, -1 the right one, 1 the left one
    int hat = -1;        // hundredths of a degree clockwise from up, -1: at rest or none
    unsigned buttons = 0;
};
RawPad raw_from_gamepad(const re::GamepadState& state);

// What went down on the pad between two states, as the keys that do the same in the menus: A Enter, B Escape, the
// d-pad the arrows, LB and RB Page Up and Page Down.
std::vector<Input> pad_menu_keys(const re::GamepadState& before, const re::GamepadState& now);

// Takes the buttons out of state that are in spent and still held since; one that was let go counts again.
void drop_spent(re::GamepadState& state, std::uint16_t& spent);

}  // namespace fcop

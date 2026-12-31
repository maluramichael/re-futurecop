#pragma once
#include <string>
#include <vector>

#include "core/settings.h"

// Which key and which button of the pad does what. Two layouts, the one the original ships with and a modern one, and
// over them what the player chose in futurecop.ini. controls.txt of the original: controls_file.h.
namespace fcop {

// What a pad has to press, one bit each: the ten buttons in the numbers of winmm, both triggers and the d-pad.
enum PadInput : unsigned {
    kInputA = 1,
    kInputB = 2,
    kInputX = 4,
    kInputY = 8,
    kInputLB = 16,
    kInputRB = 32,
    kInputBack = 64,
    kInputStart = 128,
    kInputLS = 256,
    kInputRS = 512,
    kInputLT = 1024,
    kInputRT = 2048,
    kInputUp = 4096,
    kInputRight = 8192,
    kInputDown = 16384,
    kInputLeft = 32768,
};
// Their names in futurecop.ini, in the order of the bits.
inline constexpr const char* kPadInputNames[] = {"A",  "B",  "X",  "Y",  "LB", "RB",    "Back", "Start",
                                                 "LS", "RS", "LT", "RT", "Up", "Right", "Down", "Left"};

struct Binding {
    int code;         // a virtual key or a PadInput
    unsigned button;  // enum Button (sim/player.h)
};

struct Bindings {
    std::vector<Binding> keys, pad;
    // Action and change target together transform, as in the original, unless transform has a key of its own.
    bool keys_chord = false, pad_chord = false;
};

enum class Layout { Modern, Original };
inline Layout layout_of(bool original) {
    return original ? Layout::Original : Layout::Modern;
}

Bindings layout_bindings(Layout layout);
// The layout with the player's own choice over it: an action with a key of its own loses those of the layout, and a
// key that got an action of its own does nothing else. Names that are unknown or cannot be used are left out.
Bindings bindings_of(const Settings& settings, const Bindings& layout);
Bindings bindings_of(const Settings& settings, Layout layout);

// Not the mouse, Escape, F10 and the cheat keys F1 to F6, which keep their meaning.
bool can_bind(int virtual_key);
// The usable keys of a value like "Space,K".
std::vector<int> own_keys(const std::string& value);
// The name as kPadInputNames has it, without regard to case; empty when unknown.
std::string pad_input_name(const std::string& value);

// What does one action now: "W,Up", "LB", empty for nothing.
std::string keys_of(const Bindings& bindings, unsigned button);
std::string pad_of(const Bindings& bindings, unsigned button);

}  // namespace fcop

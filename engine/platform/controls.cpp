#include "platform/controls.h"

#include <cmath>

#include "core/os.h"

namespace fcop {
namespace {

struct Key {
    int vk;
    unsigned button;
};

// The first keyboard layout of the original, on the number pad; the second code is the same key with Num Lock off.
constexpr Key kOriginalKeys[] = {
    {VK_NUMPAD8, kForward}, {VK_UP, kForward},        {VK_NUMPAD5, kBack},    {VK_CLEAR, kBack},
    {VK_NUMPAD6, kRight},   {VK_RIGHT, kRight},       {VK_NUMPAD4, kLeft},    {VK_LEFT, kLeft},
    {'Z', kJump},           {VK_NUMPAD2, kAction},    {VK_DOWN, kAction},     {VK_NUMPAD7, kJinkLeft},
    {VK_HOME, kJinkLeft},   {VK_NUMPAD9, kJinkRight}, {VK_PRIOR, kJinkRight}, {VK_TAB, kView},
    {VK_SPACE, kGun},       {VK_MENU, kHeavy},        {VK_CONTROL, kSpecial}, {VK_NUMPAD0, kTarget},
    {VK_INSERT, kTarget},   {'M', kMapKey},
};
constexpr Key kModernKeys[] = {
    {'W', kForward},   {VK_UP, kForward}, {'S', kBack},       {VK_DOWN, kBack},  {'D', kRight},     {VK_RIGHT, kRight},
    {'A', kLeft},      {VK_LEFT, kLeft},  {'Q', kJinkLeft},   {'E', kJinkRight}, {VK_SPACE, kJump}, {VK_SHIFT, kAction},
    {'F', kTransform}, {'V', kView},      {VK_CONTROL, kGun}, {'J', kGun},       {VK_MENU, kHeavy}, {'K', kHeavy},
    {'C', kSpecial},   {'L', kSpecial},   {'R', kTarget},     {'M', kMapKey},
};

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
constexpr unsigned kNumbered = kInputLT - 1;

struct PadKey {
    unsigned input;
    unsigned button;
};
// The numbers of the original's first joystick layout.
constexpr PadKey kOriginalPad[] = {
    {kInputUp, kForward},
    {kInputRight, kRight},
    {kInputDown, kBack},
    {kInputLeft, kLeft},
    {kInputY, kJump},
    {kInputLB, kAction},
    {kInputBack, kJinkLeft},
    {kInputStart, kJinkRight},
    {kInputRS, kView},
    // vermutet: fire on the first three buttons, change target on the one that transforms with action.
    {kInputA, kGun},
    {kInputB, kHeavy},
    {kInputX, kSpecial},
    {kInputRB, kTarget},
    {kInputLS, kMapKey},
};
// An Xbox pad.
constexpr PadKey kModernPad[] = {
    {kInputUp, kForward},  {kInputRight, kRight}, {kInputDown, kBack},    {kInputLeft, kLeft}, {kInputRT, kGun},
    {kInputLT, kHeavy},    {kInputX, kSpecial},   {kInputRS, kTarget},    {kInputA, kJump},    {kInputB, kAction},
    {kInputY, kTransform}, {kInputLB, kJinkLeft}, {kInputRB, kJinkRight}, {kInputBack, kView}, {kInputStart, kMapKey},
};

constexpr float kDeadZone = 0.25f;

unsigned pad_inputs(const RawPad& raw) {
    unsigned out = raw.buttons & kNumbered;
    if (raw.z > 0.5f) out |= kInputLT;  // both triggers are one axis
    if (raw.z < -0.5f) out |= kInputRT;
    if (raw.hat < 0) return out;
    if (raw.hat >= 31500 || raw.hat <= 4500) out |= kInputUp;
    if (raw.hat >= 4500 && raw.hat <= 13500) out |= kInputRight;
    if (raw.hat >= 13500 && raw.hat <= 22500) out |= kInputDown;
    if (raw.hat >= 22500 && raw.hat <= 31500) out |= kInputLeft;
    return out;
}

}  // namespace

unsigned key_buttons(const std::function<bool(int)>& held, bool original) {
    unsigned out = 0;
    if (original) {
        for (const Key& k : kOriginalKeys)
            if (held(k.vk)) out |= k.button;
        if ((out & kAction) && (out & kTarget)) out = (out & ~kTarget) | kTransform;  // both together transform
    } else {
        for (const Key& k : kModernKeys)
            if (held(k.vk)) out |= k.button;
    }
    return out;
}

RawPad raw_from_gamepad(const re::GamepadState& state) {
    constexpr float kAxisEnd = 32767.0f, kTriggerEnd = 255.0f;
    constexpr re::GamepadButton kNumbers[] = {
        re::kPadA,    re::kPadB,     re::kPadX,         re::kPadY,         re::kPadLeftShoulder, re::kPadRightShoulder,
        re::kPadBack, re::kPadStart, re::kPadLeftThumb, re::kPadRightThumb};
    RawPad out;
    out.x = state.left_x / kAxisEnd;
    out.y = -state.left_y / kAxisEnd;
    out.z = (state.left_trigger - state.right_trigger) / kTriggerEnd;
    unsigned bit = 1;
    for (const re::GamepadButton button : kNumbers) {
        if (state.buttons & button) out.buttons |= bit;
        bit <<= 1;
    }
    const auto down = [&](re::GamepadButton button) { return (state.buttons & button) ? 1 : 0; };
    const int right = down(re::kPadRight) - down(re::kPadLeft), up = down(re::kPadUp) - down(re::kPadDown);
    constexpr int kHat[3][3] = {{22500, 18000, 13500}, {27000, -1, 9000}, {31500, 0, 4500}};
    out.hat = kHat[up + 1][right + 1];
    return out;
}

std::vector<Input> pad_menu_keys(const re::GamepadState& before, const re::GamepadState& now) {
    struct MenuKey {
        re::GamepadButton button;
        Input::Type type;
        int vk;
    };
    constexpr MenuKey kMenuKeys[] = {
        {re::kPadA, Input::Confirm, VK_RETURN},
        {re::kPadB, Input::Escape, VK_ESCAPE},
        {re::kPadUp, Input::Key, VK_UP},
        {re::kPadDown, Input::Key, VK_DOWN},
        {re::kPadLeft, Input::Key, VK_LEFT},
        {re::kPadRight, Input::Key, VK_RIGHT},
        {re::kPadLeftShoulder, Input::Key, VK_PRIOR},
        {re::kPadRightShoulder, Input::Key, VK_NEXT},
    };
    const unsigned pressed = re::pressed(before, now);
    std::vector<Input> out;
    for (const MenuKey& k : kMenuKeys)
        if (pressed & k.button) out.push_back({k.type, 0, 0, k.vk});
    return out;
}

void drop_spent(re::GamepadState& state, std::uint16_t& spent) {
    spent = static_cast<std::uint16_t>(spent & state.buttons);
    state.buttons = static_cast<std::uint16_t>(state.buttons & ~spent);
}

Pad read_pad(const re::GamepadState& state, bool original) {
    Pad pad;
    const RawPad raw = raw_from_gamepad(state);
    if (std::abs(raw.x) > kDeadZone) pad.turn = static_cast<int>(raw.x * 32);
    if (raw.y < -kDeadZone) pad.buttons |= kForward;
    if (raw.y > kDeadZone) pad.buttons |= kBack;
    const unsigned inputs = pad_inputs(raw);
    if (original) {
        for (const PadKey& k : kOriginalPad)
            if (inputs & k.input) pad.buttons |= k.button;
        if ((pad.buttons & kAction) && (pad.buttons & kTarget)) pad.buttons |= kTransform;
    } else {
        for (const PadKey& k : kModernPad)
            if (inputs & k.input) pad.buttons |= k.button;
    }
    return pad;
}

}  // namespace fcop

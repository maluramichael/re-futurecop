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

constexpr float kDeadZone = 0.25f;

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
    constexpr float kStickEnd = 32767.0f, kTriggerEnd = 255.0f;
    constexpr re::GamepadButton kNumbers[] = {
        re::kPadA,    re::kPadB,     re::kPadX,         re::kPadY,         re::kPadLeftShoulder, re::kPadRightShoulder,
        re::kPadBack, re::kPadStart, re::kPadLeftThumb, re::kPadRightThumb};
    RawPad out;
    out.x = state.left_x / kStickEnd;
    out.y = -state.left_y / kStickEnd;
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
    const float x = raw.x, y = raw.y;
    if (std::abs(x) > kDeadZone) pad.turn = static_cast<int>(x * 32);
    if (y < -kDeadZone) pad.buttons |= kForward;
    if (y > kDeadZone) pad.buttons |= kBack;
    if (raw.hat >= 0) {
        if (raw.hat >= 31500 || raw.hat <= 4500) pad.buttons |= kForward;
        if (raw.hat >= 4500 && raw.hat <= 13500) pad.buttons |= kRight;
        if (raw.hat >= 13500 && raw.hat <= 22500) pad.buttons |= kBack;
        if (raw.hat >= 22500 && raw.hat <= 31500) pad.buttons |= kLeft;
    }
    const auto down = [&](int button) { return (raw.buttons & (1u << button)) != 0; };
    if (original) {
        // The numbers of the original's first joystick layout.
        if (down(3)) pad.buttons |= kJump;
        if (down(4)) pad.buttons |= kAction;
        if (down(4) && down(5)) pad.buttons |= kTransform;
        if (down(6)) pad.buttons |= kJinkLeft;
        if (down(7)) pad.buttons |= kJinkRight;
        if (down(9)) pad.buttons |= kView;
        // vermutet: fire on the first three buttons, change target on the one that transforms with action.
        if (down(0)) pad.buttons |= kGun;
        if (down(1)) pad.buttons |= kHeavy;
        if (down(2)) pad.buttons |= kSpecial;
        if (down(5)) pad.buttons |= kTarget;
        if (down(8)) pad.buttons |= kMapKey;
    } else {
        // An Xbox pad. Both triggers are one axis.
        if (raw.z < -0.5f) pad.buttons |= kGun;   // right trigger
        if (raw.z > 0.5f) pad.buttons |= kHeavy;  // left trigger
        if (down(2)) pad.buttons |= kSpecial;
        if (down(9)) pad.buttons |= kTarget;
        if (down(0)) pad.buttons |= kJump;
        if (down(1)) pad.buttons |= kAction;
        if (down(3)) pad.buttons |= kTransform;
        if (down(4)) pad.buttons |= kJinkLeft;
        if (down(5)) pad.buttons |= kJinkRight;
        if (down(6)) pad.buttons |= kView;
        if (down(7)) pad.buttons |= kMapKey;
    }
    return pad;
}

}  // namespace fcop

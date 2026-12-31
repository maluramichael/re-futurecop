#include "platform/controls.h"

#include <cmath>

#include "core/os.h"
#include "sim/player.h"

namespace fcop {
namespace {

constexpr float kDeadZone = 0.25f;

unsigned pad_inputs(const RawPad& raw) {
    unsigned out = raw.buttons & (kInputLT - 1);  // the ten with numbers
    if (raw.z > 0.5f) out |= kInputLT;            // both triggers are one axis
    if (raw.z < -0.5f) out |= kInputRT;
    if (raw.hat < 0) return out;
    if (raw.hat >= 31500 || raw.hat <= 4500) out |= kInputUp;
    if (raw.hat >= 4500 && raw.hat <= 13500) out |= kInputRight;
    if (raw.hat >= 13500 && raw.hat <= 22500) out |= kInputDown;
    if (raw.hat >= 22500 && raw.hat <= 31500) out |= kInputLeft;
    return out;
}

}  // namespace

unsigned key_buttons(const std::function<bool(int)>& held, const Bindings& bindings) {
    unsigned out = 0;
    for (const Binding& b : bindings.keys)
        if (held(b.code)) out |= b.button;
    if (bindings.keys_chord && (out & kAction) && (out & kTarget)) out = (out & ~kTarget) | kTransform;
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

Pad read_pad(const re::GamepadState& state, const Bindings& bindings) {
    Pad pad;
    const RawPad raw = raw_from_gamepad(state);
    if (std::abs(raw.x) > kDeadZone) pad.turn = static_cast<int>(raw.x * 32);
    if (raw.y < -kDeadZone) pad.buttons |= kForward;
    if (raw.y > kDeadZone) pad.buttons |= kBack;
    const unsigned inputs = pad_inputs(raw);
    for (const Binding& b : bindings.pad)
        if (inputs & static_cast<unsigned>(b.code)) pad.buttons |= b.button;
    if (bindings.pad_chord && (pad.buttons & kAction) && (pad.buttons & kTarget)) pad.buttons |= kTransform;
    return pad;
}

}  // namespace fcop

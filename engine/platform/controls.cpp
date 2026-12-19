#include "platform/controls.h"

#include <windows.h>

#include <mmsystem.h>

#include <cmath>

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

Pad read_pad(bool original) {
    Pad pad;
    JOYINFOEX info = {sizeof(info)};
    info.dwFlags = JOY_RETURNX | JOY_RETURNY | JOY_RETURNZ | JOY_RETURNBUTTONS | JOY_RETURNPOV;
    if (joyGetPosEx(JOYSTICKID1, &info) != JOYERR_NOERROR) return pad;
    // 0 to 65535, the middle is rest.
    const float x = info.dwXpos / 32767.5f - 1, y = info.dwYpos / 32767.5f - 1;
    if (std::abs(x) > kDeadZone) pad.turn = static_cast<int>(x * 32);
    if (y < -kDeadZone) pad.buttons |= kForward;
    if (y > kDeadZone) pad.buttons |= kBack;
    // A stick without a hat reports 0 there, which would read as forward.
    JOYCAPSW caps = {};
    const bool hat =
        joyGetDevCapsW(JOYSTICKID1, &caps, sizeof(caps)) == JOYERR_NOERROR && (caps.wCaps & JOYCAPS_HASPOV) != 0;
    if (hat && info.dwPOV != JOY_POVCENTERED) {
        if (info.dwPOV >= 31500 || info.dwPOV <= 4500) pad.buttons |= kForward;
        if (info.dwPOV >= 4500 && info.dwPOV <= 13500) pad.buttons |= kRight;
        if (info.dwPOV >= 13500 && info.dwPOV <= 22500) pad.buttons |= kBack;
        if (info.dwPOV >= 22500 && info.dwPOV <= 31500) pad.buttons |= kLeft;
    }
    const auto down = [&](int button) { return (info.dwButtons & (1u << button)) != 0; };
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
        // An Xbox pad as winmm numbers it: A B X Y, LB RB, Back Start, the sticks. Both triggers are one axis.
        if (caps.wCaps & JOYCAPS_HASZ) {
            const float z = info.dwZpos / 32767.5f - 1;
            if (z < -0.5f) pad.buttons |= kGun;   // right trigger
            if (z > 0.5f) pad.buttons |= kHeavy;  // left trigger
        }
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

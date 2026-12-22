#include <windows.h>

#include <mmsystem.h>

#include "platform/controls.h"

namespace fcop {

bool read_raw_pad(RawPad& out) {
    JOYINFOEX info = {sizeof(info)};
    info.dwFlags = JOY_RETURNX | JOY_RETURNY | JOY_RETURNZ | JOY_RETURNBUTTONS | JOY_RETURNPOV;
    if (joyGetPosEx(JOYSTICKID1, &info) != JOYERR_NOERROR) return false;
    // 0 to 65535, the middle is rest.
    out.x = info.dwXpos / 32767.5f - 1;
    out.y = info.dwYpos / 32767.5f - 1;
    out.buttons = info.dwButtons;
    JOYCAPSW caps = {};
    if (joyGetDevCapsW(JOYSTICKID1, &caps, sizeof(caps)) != JOYERR_NOERROR) return true;
    // A stick without a hat reports 0 there, which would read as forward.
    if ((caps.wCaps & JOYCAPS_HASPOV) && info.dwPOV != JOY_POVCENTERED) out.hat = static_cast<int>(info.dwPOV);
    if (caps.wCaps & JOYCAPS_HASZ) out.z = info.dwZpos / 32767.5f - 1;
    return true;
}

}  // namespace fcop

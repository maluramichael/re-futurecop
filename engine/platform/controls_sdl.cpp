#include <SDL.h>

#include "platform/controls.h"

namespace fcop {
namespace {

float axis(SDL_GameController* pad, SDL_GameControllerAxis which) {
    return SDL_GameControllerGetAxis(pad, which) / 32767.0f;
}

// The first one plugged in, looked for again once a second while there is none.
SDL_GameController* first_pad() {
    static SDL_GameController* pad = nullptr;
    static Uint32 next_look = 0;
    if (pad && SDL_GameControllerGetAttached(pad)) return pad;
    if (pad) SDL_GameControllerClose(pad);
    pad = nullptr;
    if (!SDL_TICKS_PASSED(SDL_GetTicks(), next_look)) return nullptr;
    next_look = SDL_GetTicks() + 1000;
    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER) && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) return nullptr;
    for (int i = 0; i < SDL_NumJoysticks() && !pad; ++i)
        if (SDL_IsGameController(i)) pad = SDL_GameControllerOpen(i);
    return pad;
}

}  // namespace

// Numbered as winmm numbers an Xbox pad: A B X Y, LB RB, Back Start, the sticks.
bool read_raw_pad(RawPad& out) {
    SDL_GameController* pad = first_pad();
    if (!pad) return false;
    out.x = axis(pad, SDL_CONTROLLER_AXIS_LEFTX);
    out.y = axis(pad, SDL_CONTROLLER_AXIS_LEFTY);
    out.z = axis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) - axis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    constexpr SDL_GameControllerButton kButtons[] = {SDL_CONTROLLER_BUTTON_A,
                                                     SDL_CONTROLLER_BUTTON_B,
                                                     SDL_CONTROLLER_BUTTON_X,
                                                     SDL_CONTROLLER_BUTTON_Y,
                                                     SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
                                                     SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
                                                     SDL_CONTROLLER_BUTTON_BACK,
                                                     SDL_CONTROLLER_BUTTON_START,
                                                     SDL_CONTROLLER_BUTTON_LEFTSTICK,
                                                     SDL_CONTROLLER_BUTTON_RIGHTSTICK};
    for (int i = 0; i < 10; ++i)
        if (SDL_GameControllerGetButton(pad, kButtons[i])) out.buttons |= 1u << i;
    const auto down = [&](SDL_GameControllerButton b) { return static_cast<int>(SDL_GameControllerGetButton(pad, b)); };
    const int right = down(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) - down(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
    const int up = down(SDL_CONTROLLER_BUTTON_DPAD_UP) - down(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
    constexpr int kHat[3][3] = {{22500, 18000, 13500}, {27000, -1, 9000}, {31500, 0, 4500}};
    out.hat = kHat[up + 1][right + 1];
    return true;
}

}  // namespace fcop

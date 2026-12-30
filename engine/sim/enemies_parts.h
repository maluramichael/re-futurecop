#pragma once

// Constants and small helpers more than one of the enemies*.cpp files needs.

#include <cstdint>

#include "core/sim_math.h"
#include "sim/enemies.h"

namespace fcop::enemies_parts {

inline constexpr float kPi = 3.14159265f;
inline constexpr float kSeconds = kStepTicks / 300.0f;
inline constexpr int kPlayerClass = 1, kTankClass = 5, kAircraftClass = 9, kNeutralClass = 36, kOpponentClass = 37;

inline constexpr int kBolt = 11;  // weapon type of the electric fences

// Class 27 turns 8 of 4096 a tick (program). Its field 32: 1 changes only when a script says so, 2 takes no hit while
// hidden, 4 turns to the player, 8 is placed where it comes out to, 0x10 turns around while out, 0x20 waits exactly
// its two times, else up to half as long again, 0x40 sounds while it moves, 0x80 leaves only at the end of the hidden
// animation.
inline constexpr float kPopUpTurn = 8 * 300 * 2 * kPi / 4096;
inline constexpr int kForScript = 1, kShielded = 2, kTurnsToPlayer = 4, kPlacedOut = 8, kSpins = 0x10,
                     kExactWaits = 0x20, kSoundsMoving = 0x40, kAfterAnimation = 0x80;
inline constexpr int kMoving = 18000;  // at most this long on the way out or back (program)

inline constexpr std::uint32_t kObstacle = 0x2000, kTouches = 0x200;

// A speed of the files, and what a step adds to one, in cells per second.
float path_speed(int field);
float path_change(int field);

inline float wrap(float a) {
    while (a > kPi) a -= 2 * kPi;
    while (a < -kPi) a += 2 * kPi;
    return a;
}

inline Vec3 plus(const Vec3& a, const Vec3& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

inline float flat(const Vec3& a, const Vec3& b) {
    return sim_math::hypot(b.x - a.x, b.z - a.z);
}

inline float towards(const Vec3& from, const Vec3& to) {
    return sim_math::atan2(to.x - from.x, to.z - from.z);
}

PopUp pop_up(const Actor& a, const Model& model, const Vec3& placed);
void show(const Scene& scene, Instance& i, const PopUp& p, int now);

}  // namespace fcop::enemies_parts

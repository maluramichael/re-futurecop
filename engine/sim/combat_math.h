#pragma once
#include <algorithm>
#include <cmath>

#include "core/sim_math.h"
#include "data/scene.h"
#include "sim/player.h"

// Vectors for the combat's own files.
namespace fcop::combat_math {

constexpr float kSeconds = kStepTicks / 300.0f;
constexpr float kPace = 1 / 2097152.0f / kSeconds;  // the walker's vx, vy, vz in cells per second
// Kinds of damage besides those the weapons name: caught in a blast, run over, struck by a shot that flies, flames,
// electric gun and shield. Program: the second and the third make the actor forget the kinds it took before.
constexpr int kBlast = -1, kRunOver = -2, kStruck = -3, kBurning = 2, kShock = 8;
// Types of the weapons that work in their own way: flamethrower, concussion beam and K-9 drone. The fusion torpedo is a
// homing shot with a splash.
constexpr int kFlamethrower = 14, kBeamType = 17, kDroneType = 21;
// Of the special weapons: a shell that flies in an arc, one that splits up where it is highest, the bouncing mine, the
// grenade and the shockwave.
constexpr float kMineGravity = 8;  // cells per second squared, program
constexpr int kShellType = 4, kSplitType = 20, kMineType = 5, kSpreadType = 8, kGrenadeType = 9, kRingType = 15;

constexpr int kPropClass = 11;  // actor class of the things standing around
inline bool lobbed(int type) {
    return type == kShellType || type == kSplitType;
}
// Weapon flags (block +1): the splash gets weaker with the way flown, the shot turns around the way it flies.
constexpr int kWearsOff = 2, kSpins = 8;

inline Vec3 operator+(const Vec3& a, const Vec3& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline Vec3 operator-(const Vec3& a, const Vec3& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline Vec3 operator*(const Vec3& a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(const Vec3& a) {
    return std::sqrt(dot(a, a));
}
inline Vec3 unit(const Vec3& a) {
    const float l = length(a);
    return l > 1e-6f ? a * (1 / l) : Vec3{1, 0, 0};
}
// Whether it is shorter than this along every axis.
inline bool within(const Vec3& a, float reach) {
    return std::abs(a.x) < reach && std::abs(a.y) < reach && std::abs(a.z) < reach;
}
// From a point to the nearest one of a box, 0 inside.
inline float distance(const Vec3& p, const Bounds& b) {
    return length({std::max({b.low.x - p.x, p.x - b.high.x, 0.0f}), std::max({b.low.y - p.y, p.y - b.high.y, 0.0f}),
                   std::max({b.low.z - p.z, p.z - b.high.z, 0.0f})});
}
// The program's distance for everything that hurts around it: level, the longer axis and half the shorter one.
inline float around(const Vec3& a, const Vec3& b) {
    const float x = std::abs(a.x - b.x), z = std::abs(a.z - b.z);
    return std::max(x, z) + std::min(x, z) / 2;
}
// How far along from..to (0 to 1) the line enters the box, or 2 when it does not.
float enters(const Vec3& from, const Vec3& to, const Bounds& box);
// The velocity that lobs a shot from from onto to in the high arc, or as far as it goes.
Vec3 lob(const Vec3& from, const Vec3& to, float speed, float gravity);
// The player for shots and touch.
Bounds player_box(const Player& player);
inline Vec3 forward_of(const Player& p) {
    const float a = p.heading * (2 * 3.14159265f / kTurn);
    return {sim_math::cos(a), 0, -sim_math::sin(a)};
}

}  // namespace fcop::combat_math

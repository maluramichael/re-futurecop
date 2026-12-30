#include "sim/ejection.h"

#include "sim/combat_math.h"

// Read from the program: KillWalker 0x447610, EjectWalkerPilot 0x4478d0, BallisticShellHandler 0x423a90.
namespace fcop {
using namespace combat_math;
namespace {

constexpr float kGravity = 5;                              // cells per second squared
constexpr float kSlowest = 224, kASecond = 300 / 8192.0f;  // units a tick, and those in cells per second
constexpr float kGone = 44;                                // cells from where he started

}  // namespace

Shot eject(const Vec3& from, const Vec3& eye, int chance) {
    Shot pilot;
    pilot.at = pilot.start = from;
    pilot.way = lob(from, eye, (kSlowest + chance) * kASecond, kGravity);
    return pilot;
}

bool fly_on(Shot& pilot, const World& world) {
    pilot.ticks += kStepTicks;
    pilot.way.y -= kGravity * kSeconds;
    const Vec3 next = pilot.at + pilot.way * kSeconds;
    Vec3 wall;
    if (world.blocked(pilot.at, next, wall)) return false;
    pilot.at = next;
    return around(pilot.at, pilot.start) <= kGone;
}

}  // namespace fcop

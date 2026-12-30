#pragma once
#include "sim/combat.h"

namespace fcop {

// The pilot thrown out of a walker that dies, as a shot that hits nobody. from: the middle of the cockpit. He is lobbed
// toward the eye of the camera. chance: 0 to 15, he flies the faster the higher it is.
Shot eject(const Vec3& from, const Vec3& eye, int chance);
// One step of his flight. false when he is gone: he met the ground or a wall, or is far away.
bool fly_on(Shot& pilot, const World& world);

}  // namespace fcop

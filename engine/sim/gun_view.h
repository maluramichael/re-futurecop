#pragma once
#include "data/scene.h"
#include "sim/combat.h"

namespace fcop {

// Flames, bolts, lightning and the riot shield as they look from eye, all added light. ticks: the time of the mission,
// lets the lightning flicker.
void add_guns(SceneMesh& out, const Combat& combat, int ticks, const Camera& eye);

}  // namespace fcop

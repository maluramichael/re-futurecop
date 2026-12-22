#pragma once
#include "data/scene.h"
#include "sim/combat.h"

namespace fcop {

// Flames, bolts, lightning and the riot shield as they look from eye, all added light. ticks: the time of the mission,
// lets the lightning flicker.
void add_guns(SceneMesh& out, const Combat& combat, int ticks, const Camera& eye);

// The shots in flight as their models (their trails are effects, sim/effects.h). time: of the mission, seconds.
void add_shots(SceneMesh& out, const Scene& scene, const Combat& combat, float time, const Camera& eye);

}  // namespace fcop

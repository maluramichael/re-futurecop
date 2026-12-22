#pragma once
#include "data/effects.h"
#include "data/scene.h"
#include "sim/combat.h"

namespace fcop {

// Flames, bolts, lightning and the riot shield as they look from eye, all added light. ticks: the time of the mission,
// lets the lightning flicker.
void add_guns(SceneMesh& out, const Combat& combat, int ticks, const Camera& eye);

// The shots in flight as their models (their trails are effects, sim/effects.h). time: of the mission, seconds.
void add_shots(SceneMesh& out, const Scene& scene, const Combat& combat, float time, const Camera& eye);
// The two rings a supply station tumbles around whoever it serves (effects 201 and 202 of Csfx), ticks after it began.
// Nothing once they are gone. They turn with the heading of whoever they are around.
void add_recharge(SceneMesh& out, const EffectData& data, const Vec3& centre, int heading, int ticks,
                  const Camera& eye);

}  // namespace fcop

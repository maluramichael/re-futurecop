#pragma once
#include <cstdint>
#include <vector>

#include "data/scene.h"
#include "sim/enemies.h"
#include "sim/player.h"

// Class 31: a field that draws the player towards its middle or pushes them away, until a script turns it off. The
// rules are read from the original program, docs/formate.md lists the fields.
namespace fcop {

struct ForceField {
    std::uint32_t actor = 0;
    Vec3 at;
    float radius = 0;             // cells
    float strength = 0;           // cells per step where nothing weakens it, above 0 towards the middle
    int on_for = 0, off_for = 0;  // ticks of 1/300 s; it pulses when both are set
    int falloff = 0;  // 0 none, 1 and 2 weaker towards the edge, 3 and 4 towards the middle, even ones squared
    int shape = 0;    // 1 round, 2 along north and south, 3 along east and west
    int flags = 0;
    bool active = true;    // of a pulsing one: this half
    bool spawned = false;  // of a spawner: there while its copy is, which drives on its path
    int left = 0;          // ticks until the other half
    Vec3 push;             // cells per step, it follows what the field wants by a quarter each step
};

class ForceFields {
public:
    explicit ForceFields(const Scene& scene);
    // One step, before the player's: moves the player. enemies: who drives the fields of spawners.
    void step(Player& player, const Enemies* enemies = nullptr);
    // Whether one moved the player in the last step.
    bool draws() const;
    // Message 110 of a script: on, or off with value 0. false when this actor is no field.
    bool order(std::uint32_t actor, int value);
    // An actor that left the mission takes its field along.
    void remove(std::uint32_t actor);

    const std::vector<ForceField>& all() const { return fields_; }

private:
    std::vector<ForceField> fields_;
};

}  // namespace fcop

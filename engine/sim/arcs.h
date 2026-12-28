#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "data/effects.h"
#include "data/scene.h"

// The beams of effect class 88: jagged lines of light from a middle to points around it, which fade and strike anew.
// How they are laid, fade and drift is read from the program (docs/formate.md).
namespace fcop {

// What the far ends of a beam may go for.
struct Around {
    const Ground* ground = nullptr;  // the floors of the map
    bool player = false;             // there is one to strike: its middle and half its height
    Vec3 at;
    float half = 0;
};

// Where a line may start besides the middle: points around it, as the owner's vertices.
using Shape = std::shared_ptr<const std::vector<Vec3>>;

struct Arc {
    struct Strip {
        std::vector<Vec3> at, way;  // from the middle outwards; way is what a point moves in one step
        float light = 1;            // what is left of its colour
    };
    const EffectDef* look = nullptr;
    std::uint32_t with = 0;  // what it goes along with (EffectEvent::shot), 0 nothing
    Vec3 centre;
    Vec3 off{};       // from what it goes with to the centre
    float left = 0;   // seconds, below 0 as long as what it goes with
    float hold = 0;   // seconds until the strips may strike anew
    bool fed = true;  // what it goes with was still there in this step
    bool fresh = true;
    float range = 0;  // cells to the far ends
    Shape shape;
    std::vector<Strip> strips;  // around centre when look->follows, else where they are in the world
};

using Chance = std::function<float()>;  // 0 to 1

// half is half the height of what it is made at, 0 when that has none.
Arc strike(const EffectDef& look, const Vec3& at, std::uint32_t with, const Chance& chance, const Around& around = {},
           float half = 0, Shape shape = {});
// One line between two places, which fades once. look has to outlive it.
Arc flash(const EffectDef& look, const Vec3& from, const Vec3& to, const Chance& chance);
// One step. false when it has ended.
bool step_arc(Arc& arc, const Chance& chance, const Around& around = {});
// Into the untextured light.
void add_arc(std::vector<TerrainVertex>& list, const Arc& arc, const Vec3& eye);

}  // namespace fcop

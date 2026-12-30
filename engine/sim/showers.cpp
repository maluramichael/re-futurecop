#include <algorithm>
#include <cmath>
#include <utility>

#include "sim/combat_math.h"
#include "sim/effects.h"

// Class 94, a shower of points. Read in the program (SpawnParticles 0x42b360, StepShower 0x42a150 and 0x42a6d0) and
// compared point by point with the running original, docs/kampf/effekte.md.
namespace fcop {

using namespace combat_math;

namespace {

constexpr float kAngle = 2 * 3.14159265f / 4096;
constexpr std::size_t kFloorEvery = 8;  // steps from one look for the floor under a point to the next
constexpr float kOverFloor = 1 / 16.0f;

// A turn as the program builds it (BuildRotationMatrix 0x43f470): tipped, then turned about the vertical. The axes are
// those of a model, x to the south, y up, z to the east when it is not turned.
Vec3 turned(const Vec3& v, float around, float tip) {
    const float y = v.y * std::cos(tip) - v.z * std::sin(tip), z = v.y * std::sin(tip) + v.z * std::cos(tip);
    return {v.x * std::cos(around) + z * std::sin(around), y, z * std::cos(around) - v.x * std::sin(around)};
}

// Program (GroundHeightBelow 0x453ef0): the highest face under the point, else the lowest there is, else height 0.
bool under_floor(const Vec3& at, const Ground& ground) {
    const std::vector<float> floors = ground.heights(at.x, at.z);
    if (floors.empty()) return at.y < 0;
    float below = floors.front();
    for (const float f : floors)
        if (f < at.y + kOverFloor) below = f;
    return at.y < below;
}

// What all points of a shower have in common.
Particle point_of(const EffectDef& d) {
    Particle p;
    p.life = std::max(d.life > 0 ? d.life : d.fade, kShortest);
    p.fade = d.fade;
    p.size = d.size;
    p.from = d.from;
    p.to = d.to;
    p.lift = d.lift;
    p.pull = d.pull;
    p.drag = d.drag;
    p.drift = d.drift;
    p.colours = d.shape;
    p.glows = d.glows;
    return p;
}

}  // namespace

void Effects::shower(const EffectDef& d, const Vec3& place, const Vec3& at, const Source& from) {
    const auto picked = [this](int angle) { return (angle < 0 ? random() * -angle : angle) * kAngle; };
    const float axis_around = picked(d.axis[0]), axis_tip = 1024 * kAngle - picked(d.axis[1]);
    // Program (ComputeEffectPlacement 0x42c850): with its flags the shower turns with the model it is made on.
    const auto placed = [&](const Vec3& v) {
        const Vec3 local = turned(v, axis_around, axis_tip);
        return d.point_turns ? apply(from.points.turn, local) : Vec3{local.z, local.y, -local.x};
    };
    const auto shaken = [this](const Vec3& v, float most) {
        const auto off = [&] { return (random() * 2 - 1) * most; };
        const float x = off(), y = off(), z = off();
        return Vec3{v.x + x, v.y + y, v.z + z};
    };
    std::uint32_t seed = from.seed;
    const auto drawn = [&] {
        std::swap(seed, seed_);
        const float value = random();
        std::swap(seed, seed_);
        return value;
    };
    for (int n = 0; n < d.count && particles_.size() < kMostParticles; ++n) {
        const float around = drawn() * 4096 * kAngle;
        const float tip = (d.angle[0] + drawn() * (d.angle[1] - d.angle[0])) * kAngle;
        const Vec3 out = turned({0, 1, 0}, around, tip);
        const float speed = d.speed + drawn() * (d.rise - d.speed);
        const float start = d.radius < 0 ? -d.radius * drawn() : d.radius;
        Particle p = point_of(d);
        p.middle = place + from.own;
        p.at = at + placed(shaken(out * start, d.jitter[1]));
        p.way = placed(shaken(out * speed, d.jitter[0]));
        p.dots = d.dots > 0 ? d.dots : 1 + static_cast<int>(random() * (-d.dots - 0.01f));
        p.floor = place.y - (from.below > 0 ? from.below : from.size > 0 ? from.size : kHalfBody);
        particles_.push_back(p);
    }
}

void Effects::step_shower_points() {
    std::size_t index = steps_++;
    for (Particle& p : particles_) {
        if (!p.dots) continue;
        p.age += kSeconds;
        const float part = std::min(p.drag * kSeconds, 1.0f);
        const Vec3 drift{0, p.drift, 0}, fall{0, p.lift, 0};
        p.way = p.way + (drift - p.way) * part + (fall + (p.middle - p.at) * p.pull) * kSeconds;
        p.at = p.at + p.way * kSeconds;
        const bool looks = index++ % kFloorEvery == 0;
        if (p.way.y >= 0) continue;
        if (around_.ground ? looks && under_floor(p.at, *around_.ground) : p.at.y < p.floor) p.age = p.life;
    }
}

}  // namespace fcop

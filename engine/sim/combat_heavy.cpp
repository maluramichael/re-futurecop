// The heavy weapons that work in their own way: the concussion beam and the K-9 drone. The rules are read from the
// original program, docs/kampf.md says which parts are the engine's own.
#include <algorithm>
#include <cmath>

#include "core/sim_math.h"
#include "sim/combat.h"
#include "sim/combat_math.h"

namespace fcop {

using namespace combat_math;

namespace {

constexpr float kShines = 150 / 300.0f;  // seconds the gun goes on feeding the beam
constexpr std::size_t kMostStruck = 10;  // by one beam
constexpr int kSparkSteps = 6;           // between two hits shown at the wall
constexpr float kReachesNobody = 10;     // cells on an axis

// The drone keeps this far above the ground, gains that much a step when it is lower, unless its target is this near.
constexpr float kLow = 0x800 / 8192.0f, kRise = 0x200 / 8192.0f, kThere = 0x300 / 8192.0f;
constexpr int kLeastCost = 2;      // of a bite
constexpr float kFreshSpeed = 16;  // it sets out for the next one with that part of its top speed

}  // namespace

// One step of a beam. false when it has ended.
bool Combat::shine(Ray& ray, World& world) {
    ray.age += kSeconds;
    ray.far_end = std::min(ray.age, ray.reach) * ray.look.speed;
    ray.near_end = std::max(0.0f, ray.age - kShines) * ray.look.speed;
    const Vec3 end = ray.at + ray.way * ray.far_end;
    Vec3 wall;
    if (world.blocked(ray.at, end, wall)) {
        ray.far_end = length(wall - ray.at);
        if (--ray.sparks < 0) {
            events_.push_back({wall, ray.stats.hit, 1});
            ray.sparks = kSparkSteps - 1;
        }
    }
    if (ray.near_end >= ray.far_end) return false;
    // Program (StrikeAlongBeam 0x44b880): measured from the newest point to the farthest, a beam this long on an axis
    // hurts nobody.
    const Vec3 span = ray.way * (ray.far_end - std::max(ray.near_end, ray.look.speed * kSeconds));
    if (std::max({std::abs(span.x), std::abs(span.y), std::abs(span.z)}) >= kReachesNobody) return true;
    const Vec3 from = ray.at + ray.way * ray.near_end, to = ray.at + ray.way * ray.far_end;
    const float wide = ray.radius(ray.far_end);
    for (Body& b : bodies_) {
        if (!b.alive || b.open || ray.struck.size() >= kMostStruck) continue;
        if (std::find(ray.struck.begin(), ray.struck.end(), b.actor) != ray.struck.end()) continue;
        const Vec3 rim{wide, wide, wide};
        const float t = enters(from, to, {b.box.low - rim, b.box.high + rim});
        if (t > 1) continue;
        ray.struck.push_back(b.actor);
        events_.push_back({from + (to - from) * t, ray.stats.hit, 1});
        hurt(b, ray.stats.damage, world, ray.stats.kind);
    }
    return true;
}

void Combat::shine(World& world) {
    for (std::size_t i = 0; i < rays_.size();) {
        if (shine(rays_[i], world))
            ++i;
        else
            rays_.erase(rays_.begin() + i);
    }
}

// The drone on its way to next: over the ground instead of into it, at the price of its speed.
void Combat::keep_up(Shot& shot, Vec3& next, const World& world) const {
    shot.rising = false;
    if (shot.target < 0 || !bodies_[shot.target].alive) return;
    const Vec3 to = bodies_[shot.target].middle() - next;
    World::Floor ground;
    if (sim_math::hypot(to.x, to.z) <= kThere || !world.floor(next.x, next.z, next.y + kLow, ground)) return;
    if (next.y - ground.height >= kLow) return;
    next.y += kRise;
    shot.speed /= 2;
    shot.rising = true;
}

// The drone bites whoever it reaches and goes on to the next one, until it has bitten through more than it can.
bool Combat::bite(Shot& shot, const std::vector<Struck>& struck, const Player& player, World& world) {
    show_hit(shot);
    for (const Struck& s : struck) {
        if (!s.body->alive) continue;
        // vermutet: it pays with the hit points before the bite. The original asks in the order of its lists.
        shot.strength -= s.times * std::max({kLeastCost, s.body->vitals.hit_points, s.body->contact});
        hurt(*s.body, shot.stats.damage * s.times, world, kStruck);
    }
    if (shot.strength < 0) return false;
    // The nearest one of another side before the walker, not before the drone.
    const Vec3 ahead = forward_of(player);
    float best = shot.stats.range;
    shot.target = -1;
    shot.rising = false;
    for (int i = 0; i < static_cast<int>(bodies_.size()); ++i) {
        const Body& b = bodies_[i];
        const bool bitten = std::any_of(struck.begin(), struck.end(), [&](const Struck& s) { return s.body == &b; });
        if (bitten || !foe(b) || (b.vitals.flags & kNoTarget)) continue;
        const Vec3 d = b.centre() - Vec3{player.x, player.y, player.z};
        const float away = sim_math::hypot(d.x, d.z);
        if (away >= best || d.x * ahead.x + d.z * ahead.z < 0) continue;
        best = away;
        shot.target = i;
    }
    if (shot.target < 0) return true;
    shot.ticks = 0;
    shot.speed = shot.stats.speed / kFreshSpeed;
    return true;
}

}  // namespace fcop

#include "sim/force_field.h"

#include <algorithm>
#include <cmath>

namespace fcop {
namespace {

constexpr int kFieldClass = 31;
constexpr int kOn = 1, kUpwards = 2, kHoverOnly = 4;
enum Shape { kRound = 1, kNorthSouth = 2, kEastWest = 3 };

float weakened(int falloff, float share) {
    switch (falloff) {
        case 1:
            return 1 - share;
        case 2:
            return (1 - share) * (1 - share);
        case 3:
            return share;
        case 4:
            return share * share;
        default:
            return 1;
    }
}

// What the field asks for at this distance from its middle.
Vec3 wanted(const ForceField& f, const Player& player, const Vec3& to) {
    if ((f.flags & kHoverOnly) && player.transform < 1) return {};
    Vec3 way;
    float away = 0;
    if (f.shape == kRound) {
        away = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
        if (away < 1e-3f) return {};
        way = {to.x / away, to.y / away, to.z / away};
    } else if (f.shape == kNorthSouth && std::abs(to.x) <= f.radius) {
        away = std::abs(to.z);
        way.z = to.z > 0 ? 1.0f : -1.0f;
    } else if (f.shape == kEastWest && std::abs(to.z) <= f.radius) {
        away = std::abs(to.x);
        way.x = to.x > 0 ? 1.0f : -1.0f;
    } else {
        return {};
    }
    if (away > f.radius) return {};
    const float force = f.strength * weakened(f.falloff, away / f.radius);
    return {way.x * force, way.y * force, way.z * force};
}

}  // namespace

ForceFields::ForceFields(const Scene& scene) {
    for (const Actor& a : scene.actors) {
        if (a.kind != kFieldClass || a.fields.size() < 47) continue;
        ForceField f;
        f.spawned = a.spawner;
        f.actor = a.number;
        f.at = {a.east, 0, -a.south};
        for (const Instance& i : scene.instances)
            if (i.actor == a.number) f.at.y = i.place.t.y;
        f.radius = a.i16(36) / 512.0f;
        // Per tick a sixteenth of the value in units of 1/8192 cell, after the program's conversion to ticks.
        const int per_tick = a.i16(38) * 256 / 300;  // whole units, as in the original
        f.strength = static_cast<float>(per_tick) * kStepTicks / 16 / 8192;
        f.on_for = f.left = a.i16(40) * 300 / 256;
        f.off_for = a.i16(42) * 300 / 256;
        f.falloff = a.u8(44);
        f.shape = a.u8(45);
        f.flags = a.u8(46);
        if (f.radius > 0) fields_.push_back(f);
    }
}

void ForceFields::step(Player& player, const Enemies* enemies) {
    for (ForceField& f : fields_) {
        if (f.spawned) {
            // Mission 7: the catapult.
            const Enemy* copy = nullptr;
            if (enemies)
                for (const Enemy& e : enemies->all())
                    if (e.kind == kFieldClass && (e.actor & 0xFFFF) == f.actor) copy = &e;
            if (!copy) continue;
            f.at = copy->at;
        }
        const bool pulses = f.on_for && f.off_for;
        if (pulses) f.left -= kStepTicks;
        if (pulses && f.left < 0) {
            f.active = !f.active;
            f.left = f.active ? f.on_for : f.off_for;
            if (f.active) f.push = {};
        }
        if (!(f.flags & kOn) || !f.active || player.state == State::Dead) continue;
        const Vec3 to{f.at.x - player.x, (f.flags & kUpwards) ? f.at.y - player.y : 0, f.at.z - player.z};
        const Vec3 want = wanted(f, player, to);
        const auto follow = [&f](float& push, float goal, float distance) {
            push = (push * 3 + goal) / 4;
            // It does not draw anybody past its middle.
            if (f.strength > 0) push = std::clamp(push, -std::abs(distance), std::abs(distance));
        };
        follow(f.push.x, want.x, to.x);
        follow(f.push.y, want.y, to.y);
        follow(f.push.z, want.z, to.z);
        player.x += f.push.x;
        player.z += f.push.z;
        if (f.flags & kUpwards) player.y += f.push.y;
    }
}

bool ForceFields::draws() const {
    return std::any_of(fields_.begin(), fields_.end(), [](const ForceField& f) {
        return (f.flags & kOn) && f.active && (f.push.x != 0 || f.push.y != 0 || f.push.z != 0);
    });
}

bool ForceFields::order(std::uint32_t actor, int value) {
    for (ForceField& f : fields_) {
        if (f.actor != actor) continue;
        f.flags = value ? f.flags | kOn : f.flags & ~kOn;
        f.push = {};
        return true;
    }
    return false;
}

void ForceFields::remove(std::uint32_t actor) {
    fields_.erase(
        std::remove_if(fields_.begin(), fields_.end(), [actor](const ForceField& f) { return f.actor == actor; }),
        fields_.end());
}

}  // namespace fcop

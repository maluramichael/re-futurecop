#include "sim/combat.h"

#include <algorithm>
#include <cmath>

namespace fcop {
namespace {

constexpr int kPlayerClass = 1, kWeaponClass = 99;
constexpr int kStartWeapons[kWeapons] = {0, 16, 32};  // Mini-Gun, Hellfire, mortar

// Bits of an actor's flags.
constexpr std::uint32_t kNoDirectDamage = 0x80;
constexpr std::uint32_t kNoSplashDamage = 0x200080;
constexpr std::uint32_t kNoTarget = 0x20005;

// Targeting: 12 cells ahead, within 12.5 degrees to lock on and 25 to stay locked.
constexpr float kLockRange = 12, kLockCone = 0xF9EE / 65536.0f, kKeepCone = 0xE804 / 65536.0f;

constexpr float kSeconds = kStepTicks / 300.0f;
constexpr int kShotTicks = 1500;  // ponytail: the original slows a shot down after this, here it ends
constexpr int kMarkTicks = 60;

// vermutet: where the shots leave the walker, and where the mortar aims without a target.
constexpr float kMuzzleUp = 0.6f, kMuzzleAhead = 0.3f, kLobAhead = 6;

// The classes that have a body. Effects, triggers, decals and definitions do not stop shots, lifts and walkable
// props are floors of the world.
bool has_body(int kind) {
    for (const int k : {5, 6, 8, 9, 11, 20, 25, 26, 27, 28, 30, 31, 32, 33, 36, 37})
        if (k == kind) return true;
    return false;
}

bool hits_at_once(int type) {
    return type >= 10 && type != 13 && type <= 14;
}

bool lobbed(int type) {
    return type == 4 || type == 20;
}

Vec3 operator+(const Vec3& a, const Vec3& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
Vec3 operator-(const Vec3& a, const Vec3& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
Vec3 operator*(const Vec3& a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
float length(const Vec3& a) {
    return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
}
Vec3 unit(const Vec3& a) {
    const float l = length(a);
    return l > 1e-6f ? a * (1 / l) : Vec3{1, 0, 0};
}

Vec3 forward_of(const Player& p) {
    const float a = p.heading * (2 * 3.14159265f / kTurn);
    return {std::cos(a), 0, -std::sin(a)};
}

// How far along from..to (0 to 1) the line enters the box, or 2 when it does not.
float enters(const Vec3& from, const Vec3& to, const Bounds& box) {
    float in = 0, out = 1;
    const float start[3] = {from.x, from.y, from.z}, end[3] = {to.x, to.y, to.z};
    const float low[3] = {box.low.x, box.low.y, box.low.z}, high[3] = {box.high.x, box.high.y, box.high.z};
    for (int i = 0; i < 3; ++i) {
        const float d = end[i] - start[i];
        if (std::abs(d) < 1e-7f) {
            if (start[i] < low[i] || start[i] > high[i]) return 2;
            continue;
        }
        const float a = (low[i] - start[i]) / d, b = (high[i] - start[i]) / d;
        in = std::max(in, std::min(a, b));
        out = std::min(out, std::max(a, b));
    }
    return in <= out ? in : 2;
}

// The velocity that lobs a shot from from onto to in the high arc, or as far as it goes.
Vec3 lob(const Vec3& from, const Vec3& to, float speed, float gravity) {
    const Vec3 d = to - from;
    const float far = std::max(std::hypot(d.x, d.z), 0.1f);
    const float v2 = speed * speed;
    const float disc = v2 * v2 - gravity * (gravity * far * far + 2 * d.y * v2);
    const float slope = (v2 + std::sqrt(std::max(disc, 0.0f))) / (gravity * far);
    const float flat = speed / std::sqrt(1 + slope * slope);
    return {d.x / far * flat, flat * slope, d.z / far * flat};
}

}  // namespace

Vec3 Body::centre() const {
    return (box.low + box.high) * 0.5f;
}

Combat::Combat(const Scene& scene) {
    for (const Actor& a : scene.actors) {
        PlayerWeapon w;
        if (a.kind == kWeaponClass && player_weapon(a, w))
            for (int slot = 0; slot < kWeapons; ++slot)
                if (w.id == kStartWeapons[slot]) {
                    // A quarter more ammunition and health than in the data: the normal difficulty.
                    weapons_[slot] = {w.normal, w.normal.ammo + w.normal.ammo / 4, 0, w.normal.burst};
                }
        if (a.kind == kPlayerClass && team_ == 0) {
            const Vitals v = vitals(a);
            team_ = v.team;
            player_points_ = static_cast<float>(std::max(1, v.hit_points + v.hit_points / 4));
        }
    }
    for (const Actor& a : scene.actors) {
        if (a.disabled || !has_body(a.kind)) continue;
        Body body;
        body.actor = a.number;
        body.vitals = vitals(a);
        for (const Instance& i : scene.instances)
            if (i.actor == a.number) enclose(body.box, scene.models.at(i.model), i.place);
        if (body.box.low.x <= body.box.high.x) bodies_.push_back(body);
    }
}

const Body* Combat::body(std::uint32_t actor) const {
    for (const Body& b : bodies_)
        if (b.actor == actor) return &b;
    return nullptr;
}

std::vector<std::uint32_t> Combat::take_destroyed() {
    std::vector<std::uint32_t> out;
    out.swap(destroyed_);
    return out;
}

// Keeps the target while it is roughly ahead, else (or on the button) takes the nearest one straight ahead.
void Combat::aim(unsigned pressed, const Player& player) {
    const Vec3 ahead = forward_of(player);
    const auto distance = [&](const Body& b, float cone) {
        const Vec3 d = b.centre() - Vec3{player.x, player.y, player.z};
        const float far = std::hypot(d.x, d.z);
        return far < kLockRange && d.x * ahead.x + d.z * ahead.z >= cone * far ? far : kLockRange;
    };
    const int before = target_;
    if (target_ >= 0 && (!bodies_[target_].alive || distance(bodies_[target_], kKeepCone) >= kLockRange)) target_ = -1;
    if (target_ >= 0 && !(pressed & kTarget)) return;
    float best = kLockRange;
    int found = -1;
    for (int i = 0; i < static_cast<int>(bodies_.size()); ++i) {
        const Body& b = bodies_[i];
        if (i == before || !b.alive || b.vitals.team == team_ || (b.vitals.flags & kNoTarget)) continue;
        const float far = distance(b, kLockCone);
        if (far < best) {
            best = far;
            found = i;
        }
    }
    if (found >= 0) target_ = found;
}

void Combat::step(unsigned buttons, Player& player, World& world) {
    const unsigned pressed = buttons & ~last_;
    last_ = buttons;
    for (Mark& m : marks_) m.ticks -= kStepTicks;
    marks_.erase(std::remove_if(marks_.begin(), marks_.end(), [](const Mark& m) { return m.ticks <= 0; }),
                 marks_.end());

    const bool able = player.state != State::Dead && !player.transforming;
    if (able) aim(pressed, player);
    for (int slot = 0; slot < kWeapons; ++slot) {
        Weapon& w = weapons_[slot];
        w.wait = std::max(0, w.wait - kStepTicks);
        if (!able || !(buttons & (kGun << slot)) || w.wait > 0 || w.ammo <= 0) continue;
        fire(slot, player, world);
        --w.ammo;
        if (--w.burst <= 0) {
            w.burst = w.stats.burst;
            w.wait += w.stats.reload;
        } else {
            w.wait += w.stats.delay;
        }
    }
    for (std::size_t i = 0; i < shots_.size();) {
        if (fly(shots_[i], player, world))
            ++i;
        else
            shots_.erase(shots_.begin() + i);
    }
    if (target_ >= 0 && !bodies_[target_].alive) target_ = -1;
}

void Combat::fire(int slot, Player& player, World& world) {
    const WeaponStats& stats = weapons_[slot].stats;
    const Vec3 ahead = forward_of(player);
    const Vec3 from = Vec3{player.x, player.y + kMuzzleUp, player.z} + ahead * kMuzzleAhead;
    const Body* locked = target();
    if (hits_at_once(stats.type)) {
        const Vec3 end = locked ? locked->centre() : from + ahead * stats.range;
        Vec3 at;
        const bool stopped = world.blocked(from, end, at);
        marks_.push_back({stopped ? at : end, kMarkTicks});
        // Only the locked target is hurt, and only when the ground does not hide it.
        if (locked && !stopped) {
            if (stats.radius > 0)
                burst(end, stats, player, world);
            else
                hurt(bodies_[target_], stats.damage, world);
        }
        return;
    }
    Shot shot;
    shot.weapon = slot;
    shot.at = from;
    if (lobbed(stats.type)) {
        Vec3 aim_at = locked ? locked->centre() : from + ahead * kLobAhead;
        World::Floor f;
        if (!locked && world.floor(aim_at.x, aim_at.z, from.y + 1, f)) aim_at.y = f.height;
        shot.way = lob(from, aim_at, stats.speed, stats.range);
    } else {
        shot.way = locked ? unit(locked->centre() - from) : ahead;
        shot.speed = stats.accel > 0 ? stats.speed / 8 : stats.speed;
        shot.target = target_;
    }
    shots_.push_back(shot);
}

// false when the shot has ended.
bool Combat::fly(Shot& shot, Player& player, World& world) {
    const WeaponStats& stats = weapons_[shot.weapon].stats;
    Vec3 next;
    shot.ticks += kStepTicks;
    if (lobbed(stats.type)) {
        shot.way.y -= stats.range * kSeconds;  // the range field is its gravity
        next = shot.at + shot.way * kSeconds;
    } else {
        shot.speed = std::min(stats.speed, shot.speed + stats.accel * kSeconds);
        float travel = shot.speed * kSeconds;
        if (shot.target >= 0 && bodies_[shot.target].alive) {
            // Follows its target: a quarter of the way towards it each step, straight once it is that close.
            const Vec3 to = bodies_[shot.target].centre() - shot.at;
            if (length(to) <= travel) {
                travel = length(to);
                shot.way = unit(to);
            } else {
                shot.way = unit(shot.way * 3 + unit(to));
            }
        }
        next = shot.at + shot.way * travel;
        shot.flown += travel;
    }
    Vec3 wall;
    const bool stopped = world.blocked(shot.at, next, wall);
    const Vec3 end = stopped ? wall : next;
    Body* struck = nullptr;
    float first = 2;
    for (Body& b : bodies_) {
        const float t = b.alive ? enters(shot.at, end, b.box) : 2;
        if (t < first) {
            first = t;
            struck = &b;
        }
    }
    shot.at = struck ? shot.at + (end - shot.at) * first : end;
    const bool spent = !lobbed(stats.type) && shot.flown >= stats.range;
    if (!struck && !stopped && !spent && shot.ticks < kShotTicks) return true;
    marks_.push_back({shot.at, kMarkTicks});
    if (stats.radius > 0)
        burst(shot.at, stats, player, world);
    else if (struck)
        hurt(*struck, stats.damage, world);
    return false;
}

// Damage that falls off to nothing at the radius, for everybody: the player too.
void Combat::burst(const Vec3& at, const WeaponStats& stats, Player& player, World& world) {
    const auto share = [&](const Vec3& to) {
        const float far = length(to - at);
        return far < stats.radius ? static_cast<int>(stats.damage * (stats.radius - far) / stats.radius) : 0;
    };
    for (Body& b : bodies_)
        if (b.alive && !(b.vitals.flags & kNoSplashDamage))
            if (const int damage = share(b.centre())) hurt(b, damage, world);
    player.health = std::max(0.0f, player.health - share({player.x, player.y + kMuzzleUp, player.z}) / player_points_);
}

void Combat::hurt(Body& body, int damage, World& world) {
    if (body.vitals.flags & kNoDirectDamage) return;
    body.vitals.hit_points -= damage;
    if (body.vitals.hit_points >= 0) return;  // destroyed below zero, not at it
    body.alive = false;
    destroyed_.push_back(body.actor);
    world.remove(body.actor);
}

}  // namespace fcop

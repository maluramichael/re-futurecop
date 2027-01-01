// The flight of class 9 (helicopters and the fortress of Precinct Assault), part of sim/enemies.h. Read from the
// original program and simplified: docs/kampf.md.
#include <algorithm>
#include <cmath>

#include "core/sim_math.h"
#include "sim/combat_math.h"
#include "sim/enemies.h"

namespace fcop {

using namespace combat_math;

namespace {

constexpr int kChases = 0, kRoams = 1, kTakesOff = 4;
constexpr float kFromAbove = 16;  // cells
constexpr float kArrived = 1;
constexpr float kHighest = 1e4f;  // the floor below it is the highest one

// Of a velocity in the program, 1/256 of 1/8192 cell a tick, in cells per second.
constexpr float kCrashUnit = 300 / (256 * 8192.0f);

int chance(unsigned& seed) {
    return static_cast<int>((seed = seed * 1103515245u + 12345u) >> 16);
}

float flat(const Vec3& a, const Vec3& b) {
    return sim_math::hypot(b.x - a.x, b.z - a.z);
}

}  // namespace

void Enemies::take_off(Enemy& e, const Actor& a) {
    Flight& f = e.flight;
    f.on = true;
    f.state = a.u8(36) == 0 ? kChases : kRoams;
    f.flags = a.u8(37);
    f.eyes.block.mode = a.u8(32);
    f.eyes.block.target_type = a.u8(33);
    f.eyes.block.target = a.i16(34);
    f.eyes.block.range = a.i16(38) * 16 / 8192.0f;
    f.eyes.block.cone = -1;  // all around
    f.keep = a.i16(40) / 512.0f;
    f.low = a.i16(42) / 512.0f;
    f.height = a.i16(44) / 512.0f;
    f.high = a.i16(46) / 512.0f;
    f.turn = a.i16(48) * 300 / (8 * 131072.0f);
    f.speed = a.i16(50) / 512.0f;
    f.roam_south = a.i16(52) / 2048.0f;
    f.roam_east = a.i16(54) / 2048.0f;
    f.chase = a.i16(56) * 300 / 256;
    f.away = a.i16(58) * 300 / 256;
    f.timer = f.state == kChases ? f.chase : f.away;
    e.turn = 0;  // its guns look where it flies
    // Its own place, fields 60 east and 62 south in 1/16 cell, instead of the one of the spawner.
    f.home = f.flags & 8 ? Vec3{a.i16(60) / 16.0f, e.start.y, -a.i16(62) / 16.0f} : e.start;
    roam(e);
    if (f.flags & 4) f.state = kTakesOff;
}

// A new point to fly to, somewhere around home.
void Enemies::roam(Enemy& e) {
    const auto side = [this](float most) { return most * (((random() >> 16) % 2001) / 1000.0f - 1); };
    e.flight.point = e.flight.home;
    e.flight.point.x += side(e.flight.roam_east);
    e.flight.point.z += side(e.flight.roam_south);
}

// Where it starts, at once at its height over the ground, one that takes off with its underside on it. Here and not
// in take_off(), so that its boxes go along.
void Enemies::place_aircraft(Enemy& e, const World& world) {
    Flight& f = e.flight;
    f.placed = true;
    const Vec3& from = f.flags & 1 ? f.point : f.home;
    e.at.x = from.x;
    e.at.z = from.z;
    World::Floor floor;
    if (world.floor(e.at.x, e.at.z, kHighest, floor))
        e.at.y = floor.height + (f.state == kTakesOff ? e.extent.half : f.height + (f.flags & 2 ? kFromAbove : 0));
}

// Sky Captain flies where its decisions send it (sim/opponent.h).
void Enemies::follow_mind(Enemy& e, const Combat& combat, const Player& player, const World& world) {
    const Flight& f = e.flight;
    const std::uint32_t who = e.lead.mind.chase;
    const Body* body = who != kNobody && who ? combat.body(who) : nullptr;
    Vec3 goal = f.point;
    if (f.state == kChases && who == 0) goal = {player.x, player.y, player.z};
    if (f.state == kChases && body) goal = body->centre();
    // Nearer than it keeps, it flies the other way.
    if (flat(e.at, goal) < f.keep) goal = {2 * e.at.x - goal.x, goal.y, 2 * e.at.z - goal.z};
    steer(e, goal, world);
}

void Enemies::fly(Enemy& e, const Combat& combat, const Player& player, const World& world) {
    Flight& f = e.flight;
    const auto some = [this](int most) { return most > 0 ? static_cast<int>((random() >> 16) % most) : 0; };
    if (!f.placed) place_aircraft(e, world);
    World::Floor floor;
    const bool over = world.floor(e.at.x, e.at.z, e.at.y + 1, floor);
    const float above = e.at.y - e.extent.half - floor.height;
    if (f.state == kTakesOff) {
        e.at.y += f.speed / 2 * kSeconds;
        if (!over || above >= f.height) f.state = kChases;
        return;
    }

    if (e.lead.on) return follow_mind(e, combat, player, world);
    EnemyWeapon& eyes = f.eyes;
    const Body* body = eyes.seen && eyes.target ? combat.body(eyes.target) : nullptr;
    if (eyes.seen && (eyes.target ? !body || !body->alive : player.state == State::Dead)) {
        eyes.seen = false;
        roam(e);
    }
    eyes.search -= kStepTicks;
    if (eyes.search <= 0) {
        eyes.search = 900 + some(512);
        eyes.seen = look(e, eyes, combat, player, world);
        body = eyes.seen && eyes.target ? combat.body(eyes.target) : nullptr;
    }

    const auto go = [&](int state, int ticks) {
        f.state = state;
        f.timer = ticks + some(ticks / 4);
        roam(e);
    };
    f.timer -= kStepTicks;
    if (f.timer <= 0) go(f.state == kChases ? kRoams : kChases, f.state == kChases ? f.away : f.chase);

    Vec3 goal = f.point;
    if (f.state == kChases && eyes.seen) {
        goal = body ? body->centre() : Vec3{player.x, player.y, player.z};
        if (std::abs(e.at.x - f.home.x) > 2 * f.roam_east || std::abs(e.at.z - f.home.z) > 2 * f.roam_south) {
            go(kRoams, 1200 + some(2048));
        } else if (flat(e.at, goal) < f.keep) {
            go(kRoams, 150 + some(128));
            f.point = {2 * e.at.x - goal.x, e.at.y, 2 * e.at.z - goal.z};
        }
    } else if (flat(e.at, goal) < kArrived) {
        roam(e);
    }

    steer(e, goal, world);
}

void Enemies::start_crash(Enemy& e) {
    Flight& f = e.flight;
    const float ahead = std::sqrt(1 - f.climb * f.climb);
    f.crashes = true;
    f.way = Vec3{sim_math::sin(e.heading) * ahead, f.climb, sim_math::cos(e.heading) * ahead} * f.speed;
    const auto some = [this] { return ((chance(crashes_) & 0xfff) - 0x800) * kCrashUnit; };
    f.drift.x = some();
    f.drift.y = some();
    f.drift.z = some();
    e.up = {0, 1, 0};
}

// Program (UpdateAircraft 0x420700, state 3): walls do not count, the ground does as for a shot. What pulls at it
// changes with every update, not with the time; the original makes one of at least 8 ticks, as long as a step here.
bool Enemies::crash(Enemy& e, Combat& combat, const World& world) {
    const Body* body = combat.body(e.actor);
    if (e.at.y <= world.ground_height(e.at) + body->radius / 2) return true;
    Flight& f = e.flight;
    f.drift = f.drift - f.way * (1 / 64.0f);
    f.drift.y += (3 - (chance(crashes_) & 15)) * 0x200 * kCrashUnit;
    f.way = f.way + f.drift * (kStepTicks / 256.0f);
    const Vec3 by = f.way * kSeconds;
    e.at = e.at + by;
    combat.move(e.actor, by);
    // Its nose goes with the way, its back turns up again.
    const Vec3 ahead = unit(f.way);
    e.up = cross(ahead, unit(cross(e.up + Vec3{0, 1 / 8.0f, 0}, ahead)));
    return false;
}

void Enemies::steer(Enemy& e, const Vec3& goal, const World& world) {
    Flight& f = e.flight;
    World::Floor floor;
    const bool over = world.floor(e.at.x, e.at.z, e.at.y + 1, floor);
    const float above = e.at.y - e.extent.half - floor.height;
    // It flies where it looks, the part upwards takes from the way ahead.
    const float ahead = std::sqrt(1 - f.climb * f.climb);
    // Program: the way to the goal, its length brought between a half and one by a power of two, is added to where it
    // looks, f.turn * 2 times that length a second. So it turns less the nearer it already points there.
    const float dx = goal.x - e.at.x, dz = goal.z - e.at.z;
    const float length = std::max(std::abs(dx), std::abs(dz)) + std::min(std::abs(dx), std::abs(dz)) / 4;
    if (length > 0) {
        int power = 0;
        const float add = 2 * f.turn * kSeconds * std::frexp(length, &power) / length;
        e.heading = e.aim =
            sim_math::atan2(sim_math::sin(e.heading) * ahead + dx * add, sim_math::cos(e.heading) * ahead + dz * add);
    }
    e.at.x += sim_math::sin(e.heading) * ahead * f.speed * kSeconds;
    e.at.z += sim_math::cos(e.heading) * ahead * f.speed * kSeconds;

    if (!over) return;
    const float span = above < f.height ? f.height - f.low : f.high - f.height;
    float pull = std::clamp(span > 0 ? (f.height - above) / span : 0.0f, -1.0f, 1.0f) * 0x1800;
    if (std::abs(pull) <= 0x200) pull = 0;
    f.climb = std::clamp((f.climb + pull / 65536.0f) * 7 / 8, -0.5f, 0.5f);
    e.at.y = std::max(e.at.y + f.climb * f.speed * kSeconds, floor.height + e.extent.half);
}

}  // namespace fcop

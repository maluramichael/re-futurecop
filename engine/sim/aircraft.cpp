// The flight of class 9 (helicopters and the fortress of Precinct Assault), part of sim/enemies.h. Read from the
// original program and simplified: docs/kampf.md.
#include <algorithm>
#include <cmath>

#include "sim/combat_math.h"
#include "sim/enemies.h"

namespace fcop {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kSeconds = kStepTicks / 300.0f;
constexpr int kChases = 0, kRoams = 1, kTakesOff = 4;
constexpr float kFromAbove = 16, kTakeOffClimb = 2;  // cells, cells per second
constexpr float kArrived = 1;

float flat(const Vec3& a, const Vec3& b) {
    return std::hypot(b.x - a.x, b.z - a.z);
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
    roam(e);
    if (f.flags & 1) e.at = f.point;
    if (f.flags & 2) e.at.y += kFromAbove;
    if (f.flags & 4) f.state = kTakesOff;
}

// A new point to fly to, somewhere around home.
void Enemies::roam(Enemy& e) {
    const auto side = [this](float most) { return most * (((random() >> 16) % 2001) / 1000.0f - 1); };
    e.flight.point = e.start;
    e.flight.point.x += side(e.flight.roam_east);
    e.flight.point.z += side(e.flight.roam_south);
}

void Enemies::fly(Enemy& e, const Combat& combat, const Player& player, const World& world) {
    Flight& f = e.flight;
    const auto some = [this](int most) { return most > 0 ? static_cast<int>((random() >> 16) % most) : 0; };
    World::Floor floor;
    const bool over = world.floor(e.at.x, e.at.z, e.at.y + 1, floor);
    const float above = e.at.y - e.extent.half - floor.height;
    if (f.state == kTakesOff) {
        e.at.y += kTakeOffClimb * kSeconds;
        if (!over || above >= f.height) f.state = kChases;
        return;
    }

    if (e.lead.on) {
        const std::uint32_t who = e.lead.mind.chase;
        const Body* body = who != kNobody && who ? combat.body(who) : nullptr;
        Vec3 goal = f.point;
        if (f.state == kChases && who == 0) goal = {player.x, player.y, player.z};
        if (f.state == kChases && body) goal = body->centre();
        // Nearer than it keeps, it flies the other way.
        if (flat(e.at, goal) < f.keep) goal = {2 * e.at.x - goal.x, goal.y, 2 * e.at.z - goal.z};
        steer(e, goal, world);
        return;
    }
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
        if (std::abs(e.at.x - e.start.x) > 2 * f.roam_east || std::abs(e.at.z - e.start.z) > 2 * f.roam_south) {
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

void Enemies::steer(Enemy& e, const Vec3& goal, const World& world) {
    Flight& f = e.flight;
    World::Floor floor;
    const bool over = world.floor(e.at.x, e.at.z, e.at.y + 1, floor);
    const float above = e.at.y - e.extent.half - floor.height;
    // It turns as fast as it can and flies where it looks.
    const float bearing = std::atan2(goal.x - e.at.x, goal.z - e.at.z);
    float off = std::remainder(bearing - e.heading, 2 * kPi);
    off = std::clamp(off, -f.turn * kSeconds, f.turn * kSeconds);
    e.heading = e.aim = std::remainder(e.heading + off, 2 * kPi);
    e.at.x += std::sin(e.heading) * f.speed * kSeconds;
    e.at.z += std::cos(e.heading) * f.speed * kSeconds;

    if (!over) return;
    const float span = above < f.height ? f.height - f.low : f.high - f.height;
    const float pull = std::clamp(span > 0 ? (f.height - above) / span : 0.0f, -1.0f, 1.0f);
    f.climb = std::clamp((f.climb + pull * 0x1800 / 65536.0f) * 7 / 8, -0.5f, 0.5f);
    e.at.y = std::max(e.at.y + f.climb * f.speed * kSeconds, floor.height + e.extent.half);
}

}  // namespace fcop

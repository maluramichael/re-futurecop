#include <algorithm>
#include <cmath>
#include <set>
#include <string>

#include "data/mission_file.h"
#include "re/test.h"
#include "sim/combat.h"
#include "support.h"

using re::test::check;

namespace {

// The 32 bytes of a start weapon as every map file holds them; start_weapons_in_every_map checks each value against
// the files. Offsets as in docs/formate.md.
struct Block {
    int type, flags, ammo, burst, reload, delay, damage, radius, speed, accel, range;
};
constexpr Block kMiniGun{10, 0, 6000, 1, 0, 0, 1, 0, 8192, 0, 6144};
constexpr Block kHellfire{3, 1, 145, 1, 8, 0, 25, 0, 8192, 122, 8192};
constexpr Block kMortar{4, 1, 25, 1, 32, 32, 200, 1638, 4096, 0, 3072};

void put16(std::vector<std::uint8_t>& f, std::size_t at, int v) {
    f[at] = static_cast<std::uint8_t>(v);
    f[at + 1] = static_cast<std::uint8_t>(v >> 8);
}

fcop::Actor weapon(std::uint32_t number, int id, const Block& b) {
    fcop::Actor a;
    a.number = number;
    a.kind = 99;
    a.fields.assign(68, 0);
    a.fields[0] = static_cast<std::uint8_t>(id);
    a.fields[1] = static_cast<std::uint8_t>(id >> 4);
    a.fields[4] = static_cast<std::uint8_t>(b.type);
    a.fields[5] = static_cast<std::uint8_t>(b.flags);
    put16(a.fields, 6, b.ammo);
    put16(a.fields, 8, b.ammo);
    a.fields[10] = static_cast<std::uint8_t>(b.burst);
    put16(a.fields, 12, b.reload);
    put16(a.fields, 14, b.delay);
    put16(a.fields, 16, b.damage);
    put16(a.fields, 18, b.radius);
    put16(a.fields, 22, b.speed);
    put16(a.fields, 24, b.accel);
    put16(a.fields, 26, b.range);
    return a;
}

// Flags, hit points and team at the start of the class's part.
fcop::Actor living(std::uint32_t number, int kind, std::uint32_t flags, int hit_points, int team) {
    fcop::Actor a;
    a.number = number;
    a.kind = static_cast<std::uint8_t>(kind);
    a.fields.assign(12, 0);
    put16(a.fields, 0, static_cast<int>(flags));
    put16(a.fields, 2, static_cast<int>(flags >> 16));
    put16(a.fields, 4, hit_points);
    a.fields[8] = static_cast<std::uint8_t>(team);
    return a;
}

constexpr std::uint32_t kTurretFlags = 0x81000;  // of a gun turret of M2C
constexpr int kEnemy = 0, kOwn = 31;             // team of the turrets and of the player

// 32x32 flat cells, the player of M2C (5000 hit points) with the three start weapons, and turrets of one cell.
struct Range {
    fcop::Terrain terrain;
    fcop::Scene scene;

    Range() {
        terrain.width = terrain.depth = 32;
        fcop::GroundFace f;
        f.corners = 4;
        f.v[0] = {0, 0, -32};
        f.v[1] = {32, 0, -32};
        f.v[2] = {32, 0, 0};
        f.v[3] = {0, 0, 0};
        terrain.ground.push_back(f);
        fcop::Model box;
        box.shapes.push_back({});
        for (int i = 0; i < 8; ++i)
            box.shapes[0].push_back({(i & 1) ? 0.5f : -0.5f, (i & 2) ? 1.0f : 0.0f, (i & 4) ? 0.5f : -0.5f});
        scene.models.emplace(1, box);
        scene.actors = {living(1, 1, 0x80240, 5000, kOwn), weapon(2, 0, kMiniGun), weapon(3, 16, kHellfire),
                        weapon(4, 32, kMortar)};
    }
    // ahead cells east of the player, side cells north.
    void turret(std::uint32_t number, float ahead, float side, int hit_points, std::uint32_t flags = kTurretFlags) {
        scene.actors.push_back(living(number, 8, flags, hit_points, kEnemy));
        scene.instances.push_back({1, number, fcop::stand({4 + ahead, 0, -16 + side}, 0)});
    }
};

// A player at (4, -16) looking east, and the combat around them.
struct Game {
    fcop::World world;
    fcop::Combat combat;
    fcop::Player player;

    explicit Game(const Range& r) : world(r.terrain, r.scene), combat(r.scene) { player.place(4, -16, 0, world); }
    void hold(unsigned buttons, int steps) {
        for (int i = 0; i < steps; ++i) combat.step(buttons, player, world);
    }
    int ammo(int slot) const { return combat.weapon(slot).ammo; }
    int points(std::uint32_t actor) const { return combat.body(actor)->vitals.hit_points; }
    bool alive(std::uint32_t actor) const { return combat.body(actor)->alive; }
};

}  // namespace

// Damage 1 (block+12), 6000 rounds (block+2) and a quarter more at the normal difficulty (program), no delay
// (block+8 and +10), hit points 50 (actor field 4), destroyed below zero (program).
RE_TEST(mini_gun_hits_at_once) {
    Range r;
    r.turret(10, 8, 0, 50);
    Game g(r);
    check(g.ammo(0) == 7500, "7500 rounds");
    g.hold(fcop::kGun, 1);
    check(g.ammo(0) == 7499 && g.points(10) == 49, "one round, one point in the same step");
    g.hold(fcop::kGun, 49);
    check(g.ammo(0) == 7450 && g.points(10) == 0 && g.alive(10), "a round every step, still standing at 0");
    g.hold(fcop::kGun, 1);
    check(!g.alive(10), "destroyed below zero");
    const std::vector<std::uint32_t> gone = g.combat.take_destroyed();
    check(gone.size() == 1 && gone[0] == 10 && !g.combat.target(), "reported once, no target any more");
}

// Damage 25 (block+12), 145 rockets (block+2) and a quarter more, reload 8 (block+8) * 4096 / 218 = 150 ticks of
// 1/300 s (program): every 19th step of 8 ticks.
RE_TEST(hellfire_flies_and_reloads) {
    Range r;
    r.turret(10, 8, 0, 50);
    Game g(r);
    check(g.ammo(1) == 181, "181 rockets");
    g.hold(fcop::kHeavy, 1);
    check(g.ammo(1) == 180 && g.points(10) == 50 && g.combat.shots().size() == 1, "a rocket that has to fly");
    g.hold(0, 80);
    check(g.points(10) == 25 && g.combat.shots().empty(), "25 points where it hits: " + std::to_string(g.points(10)));
    g.hold(fcop::kHeavy, 19);
    check(g.ammo(1) == 179, "one rocket in 19 steps");
    g.hold(fcop::kHeavy, 1);
    check(g.ammo(1) == 178, "the next one in the 20th");
    g.hold(fcop::kHeavy, 19);
    g.hold(0, 80);
    check(!g.alive(10), "the third rocket destroys 50 points");
}

// Damage 200 (block+12) falling off to nothing at 1638 (block+14) * 16 / 8192 = 3.2 cells (program), 25 shells
// (block+2) and a quarter more, reload 32 (block+8) = 601 ticks: every 76th step.
RE_TEST(mortar_is_lobbed_and_splashes) {
    Range r;
    r.turret(10, 6, 0, 1000);
    r.turret(11, 6, 2, 1000);  // next to it
    r.turret(12, 6, 8, 1000);  // far off
    Game g(r);
    check(g.ammo(2) == 31, "31 shells");
    g.hold(fcop::kSpecial, 1);
    check(g.ammo(2) == 30 && g.combat.shots().size() == 1, "one shell");
    float highest = 0;
    for (int i = 0; i < 100 && !g.combat.shots().empty(); ++i) {
        highest = std::max(highest, g.combat.shots()[0].at.y);
        g.hold(0, 1);
    }
    check(highest > 2, "it flies a high arc: " + std::to_string(highest));
    const int struck = 1000 - g.points(10), beside = 1000 - g.points(11);
    check(struck > 130 && struck < 200, "nearly the whole damage on the target: " + std::to_string(struck));
    check(beside > 20 && beside < struck, "less beside it: " + std::to_string(beside));
    check(g.points(12) == 1000 && g.player.health == 1, "nothing beyond the radius");
    g.hold(fcop::kSpecial, 76);
    check(g.ammo(2) == 29, "one shell in 76 steps");
    g.hold(fcop::kSpecial, 1);
    check(g.ammo(2) == 28, "the next one in the 77th");
}

// The splash does not ask whose side anybody is on. 5000 hit points (actor field 4) and a quarter more.
RE_TEST(own_splash_hurts) {
    Range r;
    r.turret(10, 1.5f, 0, 1000);
    Game g(r);
    g.hold(fcop::kSpecial, 1);
    g.hold(0, 100);
    check(g.player.health < 1 && g.player.health > 0.95f, "a shell at the feet costs health");
}

// The nearest one roughly ahead (12 cells, 12.5 degrees to lock on, 25 to stay: program), never an actor with the
// flags 0x20005 or one of the own side.
RE_TEST(targets_are_picked_straight_ahead) {
    Range r;
    r.turret(10, 10, 0, 50);
    r.turret(11, 8, 1.2f, 50);     // 8.5 degrees
    r.turret(12, 5, 3, 50);        // 31 degrees, outside
    r.turret(13, 4, 0, 50, 0xC1);  // a prop: no target
    r.turret(14, 14, 0, 50);       // too far
    r.scene.actors.push_back(living(15, 8, kTurretFlags, 50, kOwn));
    r.scene.instances.push_back({1, 15, fcop::stand({10, 0, -16}, 0)});
    Game g(r);
    g.hold(0, 1);
    check(g.combat.target() && g.combat.target()->actor == 11, "the nearest ahead");
    g.hold(fcop::kTarget, 1);
    check(g.combat.target() && g.combat.target()->actor == 10, "the button takes another one");
    g.hold(fcop::kTarget, 5);
    check(g.combat.target()->actor == 10, "once per press");
    g.player.heading = fcop::kTurn * 20 / 360;
    g.hold(0, 1);
    check(g.combat.target() && g.combat.target()->actor == 10, "kept within 25 degrees");
    g.player.heading = fcop::kTurn / 2;
    g.hold(0, 1);
    check(!g.combat.target(), "lost when turned away");
}

// Flag 0x80: no direct damage.
RE_TEST(shots_stop_at_walls_and_armour) {
    Range r;
    r.turret(10, 8, 0, 50, kTurretFlags | 0x80);
    Game armoured(r);
    armoured.hold(fcop::kGun | fcop::kHeavy, 1);
    armoured.hold(0, 80);
    check(armoured.points(10) == 50, "nothing through flag 0x80");

    Range walled;
    walled.turret(10, 8, 0, 50);
    fcop::GroundFace wall;
    wall.corners = 4;
    wall.plane = 1;
    wall.v[0] = {8, 0, -20};
    wall.v[1] = {8, 0, -12};
    wall.v[2] = {8, 3, -12};
    wall.v[3] = {8, 3, -20};
    walled.terrain.ground.push_back(wall);
    Game g(walled);
    g.hold(fcop::kGun | fcop::kHeavy, 1);
    g.hold(0, 80);
    check(g.points(10) == 50 && g.combat.shots().empty(), "the wall stops bullet and rocket");
}

RE_TEST(destroyed_actors_leave_the_world) {
    Range r;
    r.turret(10, 8, 0, 3);
    Game g(r);
    const auto stopped = [&] {
        float x = 12, z = -16, vx = 0, vz = 0;
        return g.world.push(x, z, 0, 0.3f, 0.4f, 1, vx, vz);
    };
    check(stopped(), "the turret stands in the way");
    g.hold(fcop::kGun, 4);
    check(!g.alive(10) && !stopped(), "gone once destroyed");
}

// Every map defines the same fifteen player weapons; the three the walker starts with have the values the tests above
// use. The weapon definitions of the other actors (class 98) are one such block each.
RE_TEST_DATA(start_weapons_in_every_map) {
    constexpr const wchar_t* kMaps[] = {L"ConFt", L"HK",   L"JOKE", L"LAX1", L"LAX2", L"M1A1", L"M2C", L"M3A",
                                        L"M3B",   L"M4A1", L"Mp",   L"OV",   L"OVMP", L"Slim", L"Un"};
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    std::size_t others = 0;
    for (const wchar_t* name : kMaps) {
        const std::string map = fcop::test::utf8(name);
        const fcop::ActorList list = fcop::load_actors(fcop::load_mission(root + L"\\missions\\" + name));
        check(list.error.empty(), map + " actors " + list.error);
        std::set<int> ids;
        int definitions = 0;
        for (const fcop::Actor& a : list.actors) {
            if (a.kind == 98) {
                ++others;
                // Their types and values vary too widely for more than the size (some have types 95 and 99).
                check(a.fields.size() == 32, map + " weapon " + std::to_string(a.number));
            }
            fcop::PlayerWeapon w;
            if (!fcop::player_weapon(a, w)) continue;
            ++definitions;
            ids.insert(w.id);
            check(a.fields.size() == 68 && w.slot == w.id >> 4, map + " slot of weapon " + std::to_string(w.id));
            const Block* want = w.id == 0 ? &kMiniGun : w.id == 16 ? &kHellfire : w.id == 32 ? &kMortar : nullptr;
            if (!want) continue;
            const bool same = a.u8(4) == want->type && a.u8(5) == want->flags && a.i16(6) == want->ammo &&
                              a.i16(8) == want->ammo && a.u8(10) == want->burst && a.i16(12) == want->reload &&
                              a.i16(14) == want->delay && a.i16(16) == want->damage && a.i16(18) == want->radius &&
                              a.i16(22) == want->speed && (w.id == 0 || a.i16(24) == want->accel) &&
                              a.i16(26) == want->range;
            check(same, map + " values of weapon " + std::to_string(w.id));
        }
        check(definitions == 15 && ids == std::set<int>({0, 1, 2, 3, 5, 16, 18, 19, 20, 21, 32, 33, 34, 35, 36}),
              map + " has the fifteen player weapons");
    }
    check(others > 0, "weapon definitions of class 98: " + std::to_string(others));
}

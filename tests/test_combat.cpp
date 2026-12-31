#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <string>

#include "data/effects.h"
#include "data/mission_file.h"
#include "mission.h"
#include "re/test.h"
#include "sim/combat.h"
#include "sim/gun_view.h"
#include "support.h"

using re::test::check;

namespace {

// The 32 bytes of a start weapon as every map file holds them; start_weapons_in_every_map checks each value against
// the files. Offsets as in docs/formate.md.
struct Block {
    int type, flags, ammo, burst, reload, delay, damage, radius, speed, accel, range;
    int reach = 0;
    int fuse = 0;
};
constexpr Block kMiniGun{10, 0, 6000, 1, 0, 0, 1, 0, 8192, 0, 6144};
constexpr Block kHellfire{3, 1, 145, 1, 8, 0, 25, 0, 8192, 122, 8192};
constexpr Block kMortar{4, 1, 25, 1, 32, 32, 200, 1638, 4096, 0, 3072};

// The other weapons of the gun slot, without and with the power-up; there ammo is what a power-up gives (block+4).
// gun_weapons_in_every_map checks them against the files.
struct Gun {
    int id;
    Block normal, powered;
};
constexpr Gun kLaser{1, {12, 0, 5000, 1, 0, 0, 1, 0, 0, 0, 6144}, {12, 0, 600, 1, 0, 0, 2, 512, 0, 0, 6144}};
constexpr Gun kFlames{2, {14, 0, 3000, 1, 0, 0, 6, 409, 0, 0, 6144}, {14, 0, 600, 1, 0, 1, 10, 819, 0, 0, 6144}};
constexpr Gun kElectric{3, {11, 0, 3000, 1, 1, 0, 3, 0, 0, 0, 4915}, {11, 0, 500, 1, 1, 0, 6, 0, 0, 0, 4915}};
constexpr Gun kRiot{5, {13, 0, 600, 1, 1, 1, 20, 819, 0, 0, 12288}, {13, 0, 300, 1, 1, 1, 40, 1228, 0, 0, 12288, 2048}};
// The heavy slot besides the Hellfire: concussion beam, hypervelocity rockets, fusion torpedo and K-9 drone, in the
// order of the menu. heavy_weapons_in_every_map checks them against the files.
constexpr Gun kConcussion{
    18, {17, 1, 75, 1, 16, 16, 50, 512, 8192, 4096, 4096}, {17, 1, 15, 1, 16, 16, 100, 1024, 8192, 4096, 8192}};
constexpr Gun kHyper{19, {2, 0, 120, 4, 24, -2, 30, 0, 10240, 40, 8192}, {2, 8, 80, 8, 24, -1, 30, 0, 10240, 40, 8192}};
constexpr Gun kFusion{
    20, {3, 3, 40, 1, 16, 16, 100, 512, 6144, 24, 8192}, {3, 3, 10, 1, 16, 16, 150, 1024, 6144, 24, 8192}};
constexpr Gun kDrone{21, {21, 1, 25, 1, 48, 0, 150, 0, 2457, 40, 8192}, {21, 1, 18, 3, 64, 0, 200, 0, 2457, 40, 8192}};
// The special slot besides the mortar: plasma flare, bouncing mine, shockwave generator and grenade launcher.
// special_weapons_in_every_map checks them against the files.
constexpr Gun kFlare{33,
                     {4, 13, 30, 1, 32, 32, 250, 3072, 4096, 0, 2662, 0, 48},
                     {20, 13, 15, 1, 48, 0, 200, 3072, 4096, 0, 2662, 0, 48}};
constexpr Gun kMine{34,
                    {5, 1, 30, 1, 16, 16, 600, 2867, 4096, 0, 3072, 1024, 80},
                    {5, 1, 15, 1, 16, 0, 1000, 4096, 4096, 0, 4096, 1024, 80}};
constexpr Gun kWave{35,
                    {15, 1, 20, 1, 48, 48, 300, 3072, 4096, 0, 3072, 0, 48},
                    {15, 1, 10, 1, 16, 16, 300, 4096, 4096, 0, 4096, 0, 48}};
constexpr Gun kGrenade{36,
                       {9, 13, 30, 1, 16, 0, 400, 2150, 4096, 4096, 4096, 0, 48},
                       {9, 13, 16, 2, 16, 1, 600, 2150, 4096, 4096, 4096, 0, 48}};
constexpr int kWaveEffect = 170, kPoweredWave = 175;
constexpr int kBeamEffect = 100, kPoweredBeam = 105;
constexpr int kFlameEffect = 40, kPoweredFlame = 45;  // their muzzle effects (block+27)

void put16(std::vector<std::uint8_t>& f, std::size_t at, int v) {
    f[at] = static_cast<std::uint8_t>(v);
    f[at + 1] = static_cast<std::uint8_t>(v >> 8);
}

void put_block(fcop::Actor& a, std::size_t at, const Block& b) {
    a.fields[at] = static_cast<std::uint8_t>(b.type);
    a.fields[at + 1] = static_cast<std::uint8_t>(b.flags);
    put16(a.fields, at + 2, b.ammo);
    put16(a.fields, at + 4, b.ammo);
    a.fields[at + 6] = static_cast<std::uint8_t>(b.burst);
    put16(a.fields, at + 8, b.reload);
    put16(a.fields, at + 10, b.delay);
    put16(a.fields, at + 12, b.damage);
    put16(a.fields, at + 14, b.radius);
    put16(a.fields, at + 16, b.reach);
    put16(a.fields, at + 18, b.speed);
    put16(a.fields, at + 20, b.accel);
    put16(a.fields, at + 22, b.range);
    put16(a.fields, at + 24, b.fuse);
}

fcop::Actor weapon(std::uint32_t number, int id, const Block& b) {
    fcop::Actor a;
    a.number = number;
    a.kind = 99;
    a.fields.assign(68, 0);
    a.fields[0] = static_cast<std::uint8_t>(id);
    a.fields[1] = static_cast<std::uint8_t>(id >> 4);
    put_block(a, 4, b);
    return a;
}

fcop::Actor weapon(std::uint32_t number, const Gun& gun) {
    fcop::Actor a = weapon(number, gun.id, gun.normal);
    put_block(a, 36, gun.powered);
    if (gun.normal.type == 14) {
        a.fields[4 + 27] = kFlameEffect;
        a.fields[36 + 27] = kPoweredFlame;
    }
    if (gun.normal.type == 17) {
        a.fields[4 + 27] = kBeamEffect;
        a.fields[36 + 27] = kPoweredBeam;
    }
    if (gun.normal.type == 15) {
        a.fields[4 + 27] = kWaveEffect;
        a.fields[36 + 27] = static_cast<std::uint8_t>(kPoweredWave);
    }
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
        box.bounds.push_back({{0, 0.5f, 0}, 0.9f, {0.5f, 0.5f, 0.5f}, 0.75f});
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
    // With another weapon in the gun slot, the scene already has its definition.
    Game(const Range& r, const Gun& gun, const fcop::EffectData* effects = nullptr)
        : world(r.terrain, r.scene),
          combat(r.scene,
                 gun.id < 16   ? fcop::Loadout{gun.id, 16, 32}
                 : gun.id < 32 ? fcop::Loadout{0, gun.id, 32}
                               : fcop::Loadout{0, 16, gun.id},
                 effects) {
        player.place(4, -16, 0, world);
    }
    void boost(unsigned slot = fcop::kPowerGun) { combat.give(slot, -1, player); }
    int power(int slot = 0) const { return combat.weapon(slot).power; }
    void hold(unsigned buttons, int steps) {
        for (int i = 0; i < steps; ++i) combat.step(buttons, player, world);
    }
    int ammo(int slot) const { return combat.weapon(slot).ammo; }
    int points(std::uint32_t actor) const { return combat.body(actor)->vitals.hit_points; }
    bool alive(std::uint32_t actor) const { return combat.body(actor)->alive; }
};

constexpr const wchar_t* kMaps[] = {L"ConFt", L"HK",   L"JOKE", L"LAX1", L"LAX2", L"M1A1", L"M2C", L"M3A",
                                    L"M3B",   L"M4A1", L"Mp",   L"OV",   L"OVMP", L"Slim", L"Un"};

// Whether every map has these weapons with these values.
void same_in_every_map(const std::string& game_dir, std::initializer_list<const Gun*> guns) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    for (const wchar_t* name : kMaps) {
        int found = 0;
        for (const fcop::Actor& a : fcop::load_actors(fcop::load_mission(root + L"\\missions\\" + name)).actors) {
            if (a.kind != 99) continue;
            for (const Gun* gun : guns) {
                if (a.u8(0) != gun->id) continue;
                ++found;
                for (const bool powered : {false, true}) {
                    const std::size_t at = powered ? 36 : 4;
                    const Block& b = powered ? gun->powered : gun->normal;
                    const bool same = a.u8(at) == b.type && a.u8(at + 1) == b.flags && a.i16(at + 4) == b.ammo &&
                                      a.u8(at + 6) == b.burst && (powered || a.i16(at + 2) == b.ammo) &&
                                      a.i16(at + 8) == b.reload && a.i16(at + 10) == b.delay &&
                                      a.i16(at + 12) == b.damage && a.i16(at + 14) == b.radius &&
                                      a.i16(at + 22) == b.range &&
                                      (gun->id < 16 || (a.i16(at + 18) == b.speed && a.i16(at + 20) == b.accel)) &&
                                      ((gun->normal.type != 13 && gun->id < 32) || a.i16(at + 16) == b.reach) &&
                                      (gun->id < 32 || a.i16(at + 24) == b.fuse);
                    check(same,
                          fcop::test::utf8(name) + " weapon " + std::to_string(gun->id) + (powered ? " powered" : ""));
                }
            }
        }
        check(found == 4, fcop::test::utf8(name) + " has the four");
    }
}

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

// Program: the data's ammunition and armour on hard, a quarter more on normal, half more on easy.
RE_TEST(the_difficulty_scales_ammunition_and_armour) {
    const Range r;  // the player has 5000 hit points, the gun 6000 rounds
    const fcop::World world(r.terrain, r.scene);
    for (const auto& [difficulty, rounds, points] :
         {std::tuple{0, 6000, 5000}, std::tuple{1, 7500, 6250}, std::tuple{2, 9000, 7500}}) {
        fcop::Combat combat(r.scene, fcop::kStartLoadout, nullptr, difficulty);
        fcop::Player player;
        player.health = 0.5f;
        combat.give(fcop::kArmour, 100, player);
        check(combat.weapon(0).ammo == rounds, "rounds on " + std::to_string(difficulty));
        check(std::abs(player.health - (0.5f + 100.0f / points)) < 1e-5f, "armour on " + std::to_string(difficulty));
    }
}

// Program: the player's shot code creates the hit effect (block+26) in bank 1, the one of the weapons. Bank 0 has
// another definition under the same number (21: a fire picture instead of three yellow sparks).
RE_TEST(the_players_hits_show_the_weapons_bank) {
    Range r;
    for (fcop::Actor& a : r.scene.actors)
        if (a.kind == 99) a.fields[4 + 26] = static_cast<std::uint8_t>(a.number + 19);  // 21, 22 and 23
    r.turret(10, 8, 0, 5000);
    Game g(r);
    for (const auto& [button, hit] : {std::pair{fcop::kGun, 21}, {fcop::kHeavy, 22}, {fcop::kSpecial, 23}}) {
        g.combat.take_events();
        int seen = 0;
        for (int i = 0; i < 100; ++i) {
            g.hold(i ? 0u : unsigned{button}, 1);
            for (const fcop::EffectEvent& e : g.combat.take_events())
                if (e.effect == hit) check(e.bank == 1, "effect " + std::to_string(hit) + " in bank 1"), ++seen;
        }
        check(seen > 0, "effect " + std::to_string(hit) + " is shown");
    }
}

// Program: a shot dies where it strikes and its hit effect is made at it, so a size of 0 there (the disc of the
// Hypervelocity Rocket's hit) is the radius of the shot's model and not the half cell of what has none.
RE_TEST(a_shot_hit_is_sized_by_the_shot) {
    Range r;
    for (fcop::Actor& a : r.scene.actors)
        if (a.number == 3) a.fields[4 + 26] = 22, a.slots = {{"Cobj", 1}};  // the rocket is the box, radius 0.9
    r.turret(10, 8, 0, 50);
    Game g(r);
    g.hold(fcop::kHeavy, 1);
    g.combat.take_events();
    float radius = -1;
    for (int i = 0; i < 80; ++i) {
        g.hold(0, 1);
        for (const fcop::EffectEvent& e : g.combat.take_events())
            if (e.effect == 22) radius = e.radius;
    }
    check(std::abs(radius - 0.9f) < 1e-5f, "radius of the rocket: " + std::to_string(radius));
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

// Running original (heavy shot at the start of mission 1, step by step): the rocket stays at the gun in the step it is
// fired, and its muzzle effect has the points of its model.
RE_TEST(a_heavy_shot_starts_at_the_gun_and_flies_a_step_later) {
    Range r;
    fcop::Model rocket = r.scene.models.at(1);
    rocket.bounds = {{{0, 0, 0.25f}, 0.3f, {0.1f, 0.1f, 0.25f}, 0}};  // its middle a quarter cell ahead of its origin
    r.scene.models.emplace(2, rocket);
    for (fcop::Actor& a : r.scene.actors)
        if (a.number == 3) a.slots = {{"Cobj", 2}};
    Game g(r);
    g.hold(fcop::kHeavy, 1);
    check(g.combat.shots().size() == 1 && g.combat.shots()[0].ticks == 0, "it has not flown yet");
    const fcop::Vec3 at = g.combat.shots()[0].at;
    bool seen = false;
    for (const fcop::EffectEvent& e : g.combat.take_events()) {
        if (e.shot != g.combat.shots()[0].id) continue;
        seen = true;
        check(e.at.x == at.x && e.at.y == at.y && e.at.z == at.z, "the event is at the gun, where the shot waits");
        const fcop::Vec3 middle = fcop::apply(e.points.turn, e.points.middle);
        check(std::abs(middle.x - 0.25f) < 1e-5f && std::abs(middle.y) < 1e-5f && std::abs(middle.z) < 1e-5f,
              "its middle a quarter cell east: " + std::to_string(middle.x));
    }
    check(seen, "a muzzle effect goes with the shot");
    g.hold(0, 1);
    check(g.combat.shots()[0].at.x > at.x, "it flies from the next step on");
}

// Running original (mortar at the start of mission 1 and a turret's shot, step by step): like the rocket a shell and an
// actor's shot stay where they are fired in that step.
RE_TEST(special_and_enemy_shots_fly_a_step_later) {
    Range r;
    r.turret(10, 8, 0, 50);
    Game g(r);
    g.hold(fcop::kSpecial, 1);
    check(g.combat.shots().size() == 1 && g.combat.shots()[0].ticks == 0, "the shell has not flown yet");
    const fcop::Vec3 shell = g.combat.shots()[0].at;
    g.hold(0, 1);
    check(g.combat.shots()[0].at.y > shell.y, "it flies from the next step on");

    fcop::WeaponStats stats;
    stats.type = 1;
    stats.speed = 8;
    stats.range = 20;
    const fcop::Vec3 from{12, 1, -16};
    Game h(r);
    h.combat.shoot(10, stats, from, h.player, h.world, {});  // the actors are stepped before the walker's weapons
    h.hold(0, 1);
    check(h.combat.shots().size() == 1 && h.combat.shots()[0].ticks == 0, "the actor's shot has not flown yet");
    check(h.combat.shots()[0].at.x == from.x, "it is still at its gun");
    h.hold(0, 1);
    check(h.combat.shots()[0].at.x < from.x, "then it flies at the player");
}

// Running original (a rocket into the parked cars of mission 1): a shot meets a prop at the end of the first step in
// which their model boxes overlap, not where the way of its origin enters the prop.
RE_TEST(a_rocket_bursts_where_its_box_meets_a_prop) {
    Range r;
    fcop::Model rocket = r.scene.models.at(1);
    rocket.bounds = {{{0, 0, 0.5f}, 0.3f, {0.1f, 0.1f, 0.5f}, 0.5f}};  // the nose a cell ahead of its origin
    r.scene.models.emplace(2, rocket);
    for (fcop::Actor& a : r.scene.actors)
        if (a.number == 3) a.slots = {{"Cobj", 2}};
    r.scene.actors.push_back(living(10, 11, 0x40, 1000, kEnemy));
    r.scene.instances.push_back({1, 10, fcop::stand({7, 0, -16}, 0)});  // its near face at 6.5
    Game g(r);
    g.hold(fcop::kHeavy, 1);
    float burst = 0;
    for (int i = 0; i < 60 && burst == 0; ++i) {
        g.hold(0, 1);
        for (const fcop::EffectEvent& e : g.combat.take_events())
            if (e.radius == 0.3f) burst = e.at.x;
    }
    check(burst > 5.5f && burst < 6, "the nose is in the box, the origin still short of it: " + std::to_string(burst));
    check(g.points(10) == 975, "and it takes the damage");
}

// Running original (mission 1, a walker rocket of 25 points): turret 75 lost 50 with its base and its gun in the
// rocket, carrier 27 lost 50 with its hull and a pod. Every part that is an actor of its own there hands the whole
// damage on; a pod with hit points of its own keeps it.
RE_TEST(a_rocket_in_two_parts_of_an_actor_hits_each) {
    const auto lost = [](int kind, std::initializer_list<int> mounts, int* pod, bool turned = false) {
        Range r;
        fcop::Model rocket = r.scene.models.at(1);
        rocket.bounds = {{{0, 0, 0}, 0.3f, {0.1f, 0.1f, 0.1f}, 0.1f}};
        r.scene.models.emplace(2, rocket);
        for (fcop::Actor& a : r.scene.actors)
            if (a.number == 3) a.slots = {{"Cobj", 2}};
        fcop::Actor a = living(10, kind, kTurretFlags, 1000, kEnemy);
        a.fields.resize(64);
        a.fields[57] = 1;  // of a carrier: the pod on mount 1 has hit points of its own
        r.scene.actors.push_back(a);
        for (const int mount : mounts) {
            // turned: the pod was added eight cells north and has turned to the front since.
            fcop::Instance i{1, 10, fcop::stand({7, 0, turned && mount >= 0 ? -8.0f : -16.0f}, 0)};
            i.mount = mount;
            r.scene.instances.push_back(i);
        }
        Game g(r);
        if (turned) g.world.put(10, 1, 1, r.scene.models.at(1), fcop::stand({7, 0, -16}, 0));
        g.hold(fcop::kHeavy, 1);
        g.hold(0, 60);
        if (pod)
            for (const fcop::Body& b : g.combat.bodies())
                if (b.part >= 0) *pod = 1000 - b.vitals.hit_points;
        return 1000 - g.points(10);
    };
    const int turret = lost(8, {-1, -1}, nullptr);
    check(turret == 50, "base and gun: " + std::to_string(turret));
    const int carrier = lost(28, {-1, 0}, nullptr);
    check(carrier == 50, "hull and a pod that hands on: " + std::to_string(carrier));
    int pod = 0;
    const int hull = lost(28, {-1, 1}, &pod);
    check(hull == 25 && pod == 25,
          "hull and a pod of its own: " + std::to_string(hull) + " and " + std::to_string(pod));
    const int met = lost(28, {-1, 1}, &pod, true);
    check(met == 25 && pod == 25, "a pod that has turned away: " + std::to_string(met) + " and " + std::to_string(pod));
    const int item = lost(11, {-1, -1}, nullptr);
    check(item == 25, "a prop of two models: " + std::to_string(item));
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

// Where an actor and the walker stood in the running original (x south, z east, 8192 a cell), step by step from first
// on, and the step in which the walker had it locked for the first time or no longer. The walker moves before the
// others: it goes by where they stood after the step before.
struct Watched {
    const char* what;
    int walker_x, walker_z, heading, first;
    std::vector<std::array<int, 2>> at;
    int changes;
    bool locked;  // before that step
};

RE_TEST(a_lock_comes_and_goes_in_the_step_of_the_original) {
    // Mission 2 (tools/oracle): the car 15 at the start, the soldier 12 behind the wall at the gate.
    const Watched all[] = {
        {"car 15 comes into the cone",
         1134854,
         539522,
         0,
         12,
         {{1117013, 616568}, {1117255, 617389}, {1117497, 618209}, {1117739, 619030}, {1117981, 619851}},
         15,
         false},
        {"car 15 gets too far",
         1134854,
         539522,
         0,
         36,
         {{1122817, 636265}, {1123059, 637086}, {1123300, 637906}, {1123542, 638727}, {1123784, 639548}},
         39,
         true},
        {"soldier 12 comes into the cone",
         983040,
         722197,
         3072,
         69,
         {{938282, 732163}, {938175, 732160}, {938064, 732160}, {937951, 732160}, {937838, 732160}},
         72,
         false},
    };
    for (const Watched& w : all) {
        Range r;
        r.turret(10, 6, 0, 50);
        Game g(r);
        g.player.heading = w.heading;
        const auto stand = [&](const std::array<int, 2>& at) {
            const fcop::Vec3 there{g.player.x + (at[1] - w.walker_z) / 8192.0f, 0,
                                   g.player.z - (at[0] - w.walker_x) / 8192.0f};
            g.combat.set_middle(10, there, there);
            g.hold(0, 1);
        };
        if (!w.locked) g.combat.set_middle(10, {}, {});
        g.hold(0, w.locked ? 2 : 1);
        int step = w.first, changed = 0;
        for (const auto& at : w.at) {
            stand(at);
            if (!changed && (g.combat.target() != nullptr) != w.locked) changed = step;
            ++step;
        }
        check(changed == w.changes, std::string(w.what) + ": step " + std::to_string(changed));
    }
}

// Recorded in mission 1 with vehicle 71 locked and turret 595 behind it: 71 is destroyed at level time 832, the lock is
// gone at 840, on 595 at 848. The button takes the next nearest one and leaves a single target alone.
RE_TEST(a_step_without_a_target_follows_a_destroyed_one) {
    Range r;
    r.turret(10, 5, 0, 50);
    r.turret(11, 8, 0, 50);
    Game g(r);
    g.hold(0, 1);
    check(g.combat.target() && g.combat.target()->actor == 10, "the nearest one");
    g.combat.damage(10, 100, g.world);
    g.hold(0, 1);
    check(!g.combat.target(), "a step without a target");
    g.hold(0, 1);
    check(g.combat.target() && g.combat.target()->actor == 11, "then the next one");
    g.hold(fcop::kTarget, 1);
    check(g.combat.target() && g.combat.target()->actor == 11, "the button finds no other one");
}

// Measured in the running original from the first step of mission 2 on: car 15 is locked on in the step with level time
// 112, 8 a step from 0. At the gate the walker locks on to soldier 12 as he walks up and down behind the wall.
RE_TEST_DATA(the_first_locks_of_mission_2_are_those_of_the_original) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M3A", level).empty()) return check(false, "mission 2 loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    Mission mission(window, std::move(level), false, [](const std::string&) {});
    const auto first_lock = [&](int steps) {
        for (int i = 0; i < steps; ++i) {
            mission.hold(0, 1);
            if (mission.combat().target()) return i;
        }
        return -1;
    };
    const int start = first_lock(60);
    check(start == 112 / 8 && mission.combat().target() && mission.combat().target()->actor == 15,
          "car 15 at the start, in step " + std::to_string(start));
    mission.hold(0, 60 - start);
    check(!mission.combat().target(), "and lost again");
    mission.place(722197 / 8192.0f, -983040 / 8192.0f, 3072);
    const int gate = first_lock(1000);
    check(gate >= 0 && mission.combat().target()->actor == 12,
          "soldier 12 at the gate, in step " + std::to_string(gate));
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

// Program: a flying shot passes under a raised floor, unless that is within 1/16 cell over it.
RE_TEST(a_rocket_flies_under_a_raised_floor) {
    for (const auto& [height, hit] : {std::pair{0.75f, true}, {0.62f, false}}) {
        Range r;
        r.turret(10, 8, 0, 50);
        fcop::GroundFace bridge = r.terrain.ground.front();
        bridge.v[0] = {6, height, -20};
        bridge.v[1] = {10, height, -20};
        bridge.v[2] = {10, height, -12};
        bridge.v[3] = {6, height, -12};
        r.terrain.ground.push_back(bridge);
        Game g(r);
        g.hold(fcop::kHeavy, 1);
        g.hold(0, 80);
        check((g.points(10) < 50) == hit, "floor at " + std::to_string(height));
    }
}

RE_TEST(destroyed_actors_leave_the_world) {
    Range r;
    r.turret(10, 8, 0, 3, kTurretFlags | 0x40);  // stands in the way
    Game g(r);
    const auto stopped = [&] { return g.world.touches(12, -16, 0, 0.3f, 0.4f, 1); };
    check(stopped(), "the turret stands in the way");
    g.hold(fcop::kGun, 4);
    check(!g.alive(10) && !stopped(), "gone once destroyed");
}

// Damage 1, no delay (block+12, +8), 5000 rounds and a quarter more: a hit in the same step, as the mini-gun. Powered
// damage 2 within 512 * 16 / 8192 = 1 cell of the target, falling off, 600 shots and a quarter more.
RE_TEST(gatling_laser_hits_at_once_and_shows_a_bolt) {
    Range r;
    r.scene.actors.push_back(weapon(5, kLaser));
    r.turret(10, 8, 0, 50);
    r.turret(11, 8, 3, 50);
    Game g(r, kLaser);
    check(g.ammo(0) == 6250, "6250 rounds");
    g.hold(fcop::kGun, 1);
    check(g.ammo(0) == 6249 && g.points(10) == 49 && g.combat.tracers().size() == 1, "a point at once, and a bolt");
    g.hold(0, 40);
    check(g.points(10) == 49 && g.combat.tracers().empty(), "the bolt does nothing and ends");
    g.boost();
    check(g.power() == 750, "750 boosted shots");
    g.hold(fcop::kGun, 5);
    check(g.points(10) == 39 && g.points(11) == 50 && g.power() == 745 && g.ammo(0) == 6249,
          "two points a shot: " + std::to_string(g.points(10)));
}

// Damage 3, reload 1 * 4096 / 218 = 18 ticks: every third step, 3000 shots and a quarter more. Powered damage 6, and
// two more of another side within 4 cells of the target (program).
RE_TEST(electric_gun_jumps_on_when_powered) {
    Range r;
    r.scene.actors.push_back(weapon(5, kElectric));
    r.turret(10, 6, 0, 50);
    for (int n = 0; n < 3; ++n) r.turret(11 + n, 7.5f, 2.0f + n * 0.7f, 50);
    r.turret(20, 6, -6, 50);  // too far from the target
    Game g(r, kElectric);
    const auto lost = [&] {
        int n = 0;
        for (const std::uint32_t a : {11, 12, 13}) n += 50 - g.points(a);
        return n;
    };
    check(g.ammo(0) == 3750, "3750 shots");
    g.hold(fcop::kGun, 1);
    check(g.points(10) == 47 && g.ammo(0) == 3749 && g.combat.flashes().size() == 1, "three points and one bolt");
    g.hold(fcop::kGun, 6);
    check(g.points(10) == 41 && g.ammo(0) == 3747 && lost() == 0, "every third step, the target only");
    g.hold(0, 5);
    check(g.combat.flashes().empty(), "the bolt goes out");
    g.boost();
    check(g.power() == 625, "625 boosted shots");
    g.hold(fcop::kGun, 1);
    check(g.points(10) == 35 && g.combat.flashes().size() == 3, "six points and three bolts");
    check(lost() == 12 && g.points(20) == 50, "two of the three beside it, six points each: " + std::to_string(lost()));
}

// The bolt takes its look from the beam the gun names, effect 50 of the weapons' bank: one grey line of 15 pieces.
RE_TEST_DATA(electric_gun_draws_the_bolt_of_effect_50) {
    const std::wstring missions = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::MissionFile global = fcop::load_mission(missions + L"GlblData");
    const fcop::MissionFile mission = fcop::load_mission(missions + L"M2C");
    const fcop::EffectData effects = fcop::load_effects(global, mission);
    int named = 0;
    for (const fcop::Actor& a : fcop::load_actors(mission).actors) {
        fcop::PlayerWeapon w;
        if (a.kind == 99 && fcop::player_weapon(a, w) && w.normal.type == 11)
            named = w.normal.muzzle == 50 && w.powered.muzzle == 50;
    }
    check(named == 1, "the electric gun names 50, powered too");
    const fcop::EffectDef& look = effects.defs[1].at(50);
    check(look.kind == 88 && look.count == 1 && look.beam.pieces == 15 && look.from == 0x606060 &&
              look.fade == 408 / 4800.0f && look.size == 39 / 256.0f && look.beam.waits && !look.beam.pointed,
          "effect 50");
    Range r;
    fcop::Actor gun = weapon(5, kElectric);
    gun.fields[4 + 27] = gun.fields[36 + 27] = 50;
    r.scene.actors.push_back(gun);
    r.turret(10, 6, 0, 50);
    Game g(r, kElectric, &effects);
    g.hold(fcop::kGun, 1);
    check(g.combat.flashes().size() == 1 && g.combat.flashes()[0].look == &look &&
              g.combat.flashes()[0].strips[0].at.size() == 16,
          "its bolt");
}

// Damage 6 (block+12) for whoever a flame touches, once per flame. The flames of effect 40: 2048 * 300 / (16 * 8192)
// cells a second for 6144 / 4800 = 1.28 s, 6 cells in all, one every 134 / 512 cells. 3000 shots and a quarter more,
// one each step.
RE_TEST_DATA(flamethrower_burns_what_its_flames_touch) {
    const std::wstring missions = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::EffectData effects =
        fcop::load_effects(fcop::load_mission(missions + L"GlblData"), fcop::load_mission(missions + L"M2C"));
    const fcop::EffectDef& flame = effects.defs[1].at(kFlameEffect);
    check(flame.kind == 87 && flame.speed == 4.6875f && flame.life == 1.28f && flame.gap == 134 / 512.0f &&
              flame.radius == 16 / 512.0f,
          "effect 40");
    Range r;
    r.scene.actors.push_back(weapon(5, kFlames));
    r.turret(10, 3, 0, 500);
    r.turret(11, 9, 0, 500);  // out of reach
    Game g(r, kFlames, &effects);
    check(g.ammo(0) == 3750, "3750 shots");
    g.hold(fcop::kGun, 5);
    check(g.ammo(0) == 3745 && g.points(10) == 500 && !g.combat.flames().empty(), "the flames have to fly first");
    g.hold(fcop::kGun, 60);
    const int burned = 500 - g.points(10);
    // One flame every third step (4 cells/s * 8/300 s = 0.107 cells a step), each once.
    check(burned >= 6 * 10 && burned <= 6 * 22 && burned % 6 == 0, "six points a flame: " + std::to_string(burned));
    check(g.points(11) == 500, "nothing beyond six cells");
    g.hold(0, 80);
    check(g.combat.flames().empty(), "it goes out");
    const int before = g.points(10);
    g.boost();
    check(g.power() == 750, "750 boosted shots");
    g.hold(fcop::kGun, 40);
    check(before > g.points(10) && (before - g.points(10)) % 10 == 0, "ten points a flame when powered");
}

// 600 and a quarter more, one per reload 1 * 4096 / 218 = 18 ticks; damage 20 each step to whoever it touches in front,
// 819 * 16 / 8192 = 1.6 cells around the walker. A press switches it, it goes on without the button (program).
RE_TEST(riot_shield_switches_strikes_and_uses_up) {
    Range r;
    r.scene.actors.push_back(weapon(5, kRiot));
    r.turret(10, 1.5f, 0, 5000);
    r.turret(11, -1.5f, 0, 5000);  // behind the walker
    r.turret(12, 6, 0, 5000);
    Game g(r, kRiot);
    check(g.ammo(0) == 750, "750 shots");
    g.hold(fcop::kGun, 1);
    check(g.combat.riot_shield().on && g.ammo(0) == 749, "on with the press");
    g.hold(fcop::kGun, 59);
    const int lost = 5000 - g.points(10);
    check(g.ammo(0) == 730, "one every third step: " + std::to_string(g.ammo(0)));
    check(lost > 0 && lost % 20 == 0, "20 points a step in front: " + std::to_string(lost));
    check(g.points(11) == 5000 && g.points(12) == 5000, "none behind it or away from it");
    g.hold(0, 7);
    check(g.combat.riot_shield().on && g.ammo(0) == 730, "released it stays, free of charge for 60 ticks");
    g.hold(0, 60);
    check(g.ammo(0) < 730 && g.ammo(0) >= 708, "then it uses up by itself: " + std::to_string(g.ammo(0)));
    const int left = g.ammo(0), points = g.points(10);
    g.hold(fcop::kGun, 1);
    check(!g.combat.riot_shield().on, "the next press switches it off");
    g.hold(0, 60);
    check(g.ammo(0) == left && g.points(10) == points, "off it costs and does nothing");
}

// Powered: all around, 1228 * 16 / 8192 = 2.4 cells, damage 40, 300 and a quarter more; it goes out with the last.
RE_TEST(powered_riot_shield_covers_all_sides) {
    Range r;
    r.scene.actors.push_back(weapon(5, kRiot));
    r.turret(10, 2, 0, 30000);
    r.turret(11, -2, 0, 30000);
    Game g(r, kRiot);
    g.boost();
    check(g.power() == 375, "375 boosted shots");
    g.hold(fcop::kGun, 1);
    g.hold(0, 60);
    for (const std::uint32_t a : {10, 11}) {
        const int lost = 30000 - g.points(a);
        check(lost > 0 && lost % 40 == 0, "40 points a step in front and behind: " + std::to_string(lost));
    }
    float widest = 0;
    for (int i = 0; i < 1200 && g.combat.riot_shield().on; ++i) {
        g.hold(0, 1);
        widest = std::max(widest, g.combat.riot_shield().radius);
    }
    check(!g.combat.riot_shield().on && g.power() == 0 && g.ammo(0) == 750, "out with the boost, not on with the rest");
    check(widest > 0.5f && widest <= 2.6f, "it swings around its size: " + std::to_string(widest));
}

// Twelve spots wander over the ball, each with an arc every 63 to 190 ticks, seen for 32 (program): 512 / 4800 s.
RE_TEST(arcs_run_over_the_riot_shield) {
    Range r;
    r.scene.actors.push_back(weapon(5, kRiot));
    for (const bool powered : {false, true}) {
        Game g(r, kRiot);
        if (powered) g.boost();
        g.hold(fcop::kGun, 1);
        check(g.combat.flashes().size() == 12, "all spots start at once");
        g.hold(0, 90);
        int seen = 0, behind = 0;
        for (int i = 0; i < 200; ++i) {
            g.hold(0, 1);
            const fcop::Shield& s = g.combat.riot_shield();
            for (const fcop::Arc& a : g.combat.flashes()) {
                ++seen;
                check(a.strips.size() == 1 && a.strips[0].at.size() == 9 && a.look->from == 0x303040, "eight pieces");
                for (const fcop::Vec3& p : {a.strips[0].at.front(), a.strips[0].at.back()}) {
                    const float x = p.x - s.at.x, y = p.y - s.at.y, z = p.z - s.at.z;
                    check(std::abs(std::sqrt(x * x + y * y + z * z) - s.radius) < 0.02f, "it ends on the ball");
                    behind += x < -0.01f;  // the walker looks along x
                }
            }
        }
        // 12 spots, 1600 ticks, one every 126.5, seen after 4 steps of the 32 ticks.
        check(seen > 300 && seen < 900, "arcs: " + std::to_string(seen));
        check(powered == (behind > 0), "without the power-up only in front: " + std::to_string(behind));
        g.hold(fcop::kGun, 1);
        g.hold(0, 5);
        check(g.combat.flashes().empty(), "none once it is off");
    }
}

// Powered, one arc in eight leaves a charge that strikes the first one in reach (4 cells) with the damage of a touch.
RE_TEST(powered_riot_shield_strikes_from_its_arcs) {
    const auto lost = [](bool powered, float ahead, bool& bolt) {
        Range r;
        r.scene.actors.push_back(weapon(5, kRiot));
        r.turret(10, ahead, 0, 30000);
        Game g(r, kRiot);
        if (powered) g.boost();
        g.hold(fcop::kGun, 1);
        for (int i = 0; i < 700; ++i) {
            g.hold(0, 1);
            for (const fcop::Arc& a : g.combat.flashes()) bolt |= a.strips[0].at.size() == 33;
        }
        return 30000 - g.points(10);
    };
    bool plain = false, struck = false, away = false;
    check(lost(false, 3.5f, plain) == 0 && !plain, "not without the power-up");
    const int points = lost(true, 3.5f, struck);
    check(struck && points > 0 && points % 40 == 0 && points <= 40 * 80, "from afar: " + std::to_string(points));
    check(lost(true, 4.5f, away) == 0 && !away, "not out of reach");
}

// An enemy's rocket ends at the powered shield, which stops everything (program: damage 1000, a shot has 40 points).
RE_TEST(riot_shield_stops_enemy_shots) {
    fcop::WeaponStats rocket;
    rocket.type = 3;
    rocket.damage = 100;
    rocket.speed = 8;
    rocket.range = 20;
    const auto health = [&](bool shield) {
        Range r;
        r.scene.actors.push_back(weapon(5, kRiot));
        Game g(r, kRiot);
        g.boost();
        if (shield) g.hold(fcop::kGun, 1);
        g.hold(0, 60);
        g.combat.shoot(99, rocket, {12, 0.6f, -16}, g.player, g.world);
        g.hold(0, 80);
        check(g.combat.shots().empty(), "the rocket has ended");
        return g.player.health;
    };
    check(health(false) < 1, "it hits without the shield");
    check(health(true) == 1, "and not through it");
}

// Program (FireEnemyWeapon 0x44d960): an actor aims at the player's +0x5c, the middle of its legs' box. Recorded in the
// running original: the walker's lies 189/512 over its feet, the hover's 88/512 over them and 168/512 behind it.
RE_TEST(an_enemy_aims_at_the_middle_of_the_walker_and_the_hover) {
    fcop::WeaponStats rocket;
    rocket.type = 3;
    rocket.damage = 100;
    rocket.speed = 8;
    rocket.range = 20;
    for (const fcop::Vec3 middle : {fcop::Vec3{0, 189 / 512.0f, 16 / 512.0f}, {0, 88 / 512.0f, -168 / 512.0f}}) {
        Range r;
        Game g(r);
        g.player.legs.centre = middle;
        const fcop::Vec3 aim = g.player.model_middle();
        check(std::abs(aim.x - (4 + middle.z)) < 0.001f && std::abs(aim.y - middle.y) < 0.001f, "in the world");
        // From its side: a box round the feet alone would let the shot past behind a hover.
        const fcop::Vec3 from{aim.x, 1, aim.z - 8};
        g.combat.shoot(99, rocket, from, g.player, g.world);
        g.hold(0, 1);  // a new shot is on the list from the next step on
        const std::vector<fcop::Shot>& shots = g.combat.shots();
        check(shots.size() == 1 && std::abs(shots[0].way.y * 8 - shots[0].way.z * (aim.y - from.y)) < 0.001f,
              "down to the middle");
        g.hold(0, 80);
        check(g.player.health < 1, "and it hits: " + std::to_string(g.player.health));
    }
}

// An actor's gun of type 13 shoots nothing: it keeps a ball around its owner, 2 cells here, that hurts whom it
// touches and goes out 120 ticks after the gun last fired (program, FireBeamSphere 0x44c1f0).
RE_TEST(an_enemy_shield_hurts_only_what_it_touches) {
    fcop::WeaponStats shield;
    shield.type = 13;
    shield.damage = 100;
    shield.radius = 2;
    for (const float ahead : {6.0f, 1.5f}) {
        Range r;
        r.turret(10, ahead, 0, 500);
        Game g(r);
        g.combat.shoot(10, shield, {4 + ahead, 0.6f, -16}, g.player, g.world);
        g.hold(0, 10);
        check(g.combat.shots().empty() && g.combat.domes().size() == 1, "a ball, no shot");
        check((g.player.health < 1) == (ahead < 2), "hurt only inside: " + std::to_string(g.player.health));
        g.hold(0, 120);
        check(g.combat.domes().empty(), "gone without another shot");
    }
}

// Damage 50 (block+12), powered 100, 75 shots (block+2) and a quarter more, reload 16 * 4096 / 218 = 300 ticks: every
// 38th step. The light of effect 100: 16384 / 512 = 32 cells a second for (1228 + 37) / 4096 s, so 9.9 cells far. It
// goes through everybody, each once, and ends at walls (program).
RE_TEST_DATA(concussion_beam_goes_through_everybody) {
    const std::wstring missions = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::EffectData effects =
        fcop::load_effects(fcop::load_mission(missions + L"GlblData"), fcop::load_mission(missions + L"M2C"));
    const fcop::EffectDef& light = effects.defs[1].at(kBeamEffect);
    check(light.kind == 87 && light.speed == 37.5f && light.life == 1265 / 4800.0f && light.radius == 38 / 512.0f &&
              light.chain == 101,
          "effect 100");
    Range r;
    r.scene.actors.push_back(weapon(5, kConcussion));
    r.turret(10, 4, 0, 500);
    r.turret(11, 7, 0, 500);
    r.turret(12, 6, 2, 500);   // beside it
    r.turret(13, 12, 0, 500);  // reached once the beam's tail has left the gun
    r.turret(14, 15, 0, 500);  // too far
    Game g(r, kConcussion, &effects);
    check(g.ammo(1) == 93, "93 shots");
    g.hold(fcop::kHeavy, 1);
    check(g.ammo(1) == 92 && g.combat.rays().size() == 1 && g.combat.shots().empty(), "a beam, not a shot");
    g.hold(0, 12);
    check(g.points(10) == 450 && g.points(11) == 450, "50 points for both in the way");
    check(g.combat.rays().size() == 1 && std::abs(g.combat.rays()[0].far_end - 13) < 0.01f,
          "it stands there, its points live for 13 cells");
    // Program (StrikeAlongBeam): 10 cells or longer it hurts nobody, so not yet what stands 12 cells away.
    check(g.points(13) == 500, "too long to hurt at its far end");
    // The blue of its points in the running original (oracle step glows), by the cells behind the gun: 3 more each,
    // black from the 12th. The beam's middle shows 2.3 times as much.
    const int blue[] = {64, 67, 70, 73, 76, 79, 82, 85, 88, 91, 94, 96, 0, 0};
    fcop::SceneMesh mesh;
    fcop::add_guns(mesh, g.combat, fcop::Camera{0, 10, 0});
    const fcop::Ray& ray = g.combat.rays()[0];
    int seen = 0;
    for (const std::vector<fcop::TerrainVertex>& list : mesh.add)
        for (const fcop::TerrainVertex& v : list) {
            if (!(v.color & 0xFFFFFF)) continue;
            const float along =
                (v.x - ray.at.x) * ray.way.x + (v.y - ray.at.y) * ray.way.y + (v.z - ray.at.z) * ray.way.z;
            const int cell = static_cast<int>(std::lround(along));
            if (cell < 0 || cell > 13 || std::abs(along - cell) > 0.01f) continue;
            ++seen;
            check(static_cast<int>(v.color & 0xFF) == static_cast<int>(blue[cell] * 2.3f),
                  "blue at cell " + std::to_string(cell) + ": " + std::to_string(v.color & 0xFF));
        }
    check(seen >= 24, "a colour at every cell: " + std::to_string(seen));
    g.hold(0, 24);
    check(g.points(10) == 450 && g.points(11) == 450 && g.combat.rays().empty(), "once each, then it is gone");
    check(g.points(13) == 450, "shorter again, it hurts up to its far end");
    check(g.points(12) == 500 && g.points(14) == 500, "nobody beside it or beyond it");
    g.hold(0, 5);
    g.hold(fcop::kHeavy, 38);
    check(g.ammo(1) == 91, "one shot in 38 steps");
    g.hold(fcop::kHeavy, 1);
    check(g.ammo(1) == 90, "the next one in the 39th");
    g.hold(0, 40);
    const int before = g.points(11);
    g.boost(fcop::kPowerHeavy);
    check(g.power(1) == 18, "18 boosted shots");
    g.hold(fcop::kHeavy, 1);
    g.hold(0, 40);
    check(before - g.points(11) == 100 && g.power(1) == 17 && g.ammo(1) == 90, "100 points when powered");
}

// Damage 30, 120 rockets and a quarter more, four to a volley (block+6). The delay of -2 * 4096 / 218 = -37 ticks is
// credit (program): one rocket each step, then 24 * 4096 / 218 - 3 * 37 = 339 ticks until the next volley.
RE_TEST(hypervelocity_rockets_leave_in_volleys) {
    Range r;
    r.scene.actors.push_back(weapon(5, kHyper));
    r.turret(10, 8, 0, 500);
    Game g(r, kHyper);
    check(g.ammo(1) == 150, "150 rockets");
    g.hold(fcop::kHeavy, 4);
    check(g.ammo(1) == 146 && g.combat.shots().size() == 4, "four in four steps");
    g.hold(fcop::kHeavy, 42);
    check(g.ammo(1) == 146, "then it reloads");
    g.hold(fcop::kHeavy, 1);
    check(g.ammo(1) == 145, "the next volley 43 steps after the last rocket: " + std::to_string(g.ammo(1)));
    g.hold(fcop::kHeavy, 3);
    g.hold(0, 80);
    check(g.points(10) == 500 - 8 * 30 && g.combat.shots().empty(), "30 points each");
    g.boost(fcop::kPowerHeavy);
    check(g.power(1) == 100, "100 boosted rockets");
    g.hold(fcop::kHeavy, 8);
    check(g.power(1) == 92 && g.combat.shots().size() == 8, "eight to a volley when powered");
    // 450 - 7 * 18 = 324 ticks.
    g.hold(fcop::kHeavy, 40);
    check(g.power(1) == 92, "and the reload after it");
    g.hold(fcop::kHeavy, 1);
    check(g.power(1) == 91, "of 41 steps");
}

// Damage 100 for whom it strikes, and a splash of 512 * 16 / 8192 = 1 cell (powered 150 and 2 cells) that wears off
// over its range of 16 cells (flag 2, program). 40 torpedoes and a quarter more, reload 300 ticks.
RE_TEST(fusion_torpedo_strikes_and_splashes) {
    const auto lost = [](float ahead, bool powered) {
        Range r;
        r.scene.actors.push_back(weapon(5, kFusion));
        r.turret(10, ahead, 0, 1000);
        r.turret(11, ahead, 1.2f, 1000);
        Game g(r, kFusion);
        check(g.ammo(1) == 50, "50 torpedoes");
        if (powered) g.boost(fcop::kPowerHeavy);
        if (powered) check(g.power(1) == 12, "12 boosted ones");
        g.hold(fcop::kHeavy, 1);
        check(g.combat.shots().size() == 1 && g.points(10) == 1000, "it has to fly");
        g.hold(0, 100);
        check(g.combat.shots().empty(), "it has ended");
        return std::pair{1000 - g.points(10), 1000 - g.points(11)};
    };
    const auto close = lost(3, false), wide = lost(3, true), distant = lost(10, true);
    check(close.first > 100 && close.first < 200 && close.second == 0,
          "100 and a share of the splash: " + std::to_string(close.first));
    check(wide.first > 150 && wide.first < 300 && wide.second > 0,
          "150 and a wider splash when powered: " + std::to_string(wide.first));
    check(distant.first > 150 && distant.first < wide.first && distant.second < wide.second,
          "the splash is weaker far away: " + std::to_string(distant.first));
    Range r;
    r.scene.actors.push_back(weapon(5, kFusion));
    Game g(r, kFusion);
    g.hold(fcop::kHeavy, 38);
    check(g.ammo(1) == 49, "one in 38 steps");
    g.hold(fcop::kHeavy, 1);
    check(g.ammo(1) == 48, "the next one in the 39th");
}

// Program: a shot leaves the right arm when what the weapon has left is even (50 torpedoes), else the left one.
RE_TEST(heavy_shots_leave_the_arms_in_turn) {
    Range r;
    r.scene.actors.push_back(weapon(5, kFusion));
    Game g(r, kFusion);
    g.combat.arms({fcop::Vec3{4, 0.75f, -16.25f}, fcop::Vec3{4, 0.75f, -15.75f}}, {4, 0.75f, -16});  // looking east
    g.hold(fcop::kHeavy, 1);
    check(g.combat.shots().size() == 1 && g.combat.shots()[0].start.z == -16.25f, "the right arm first");
    g.hold(0, 38);
    g.hold(fcop::kHeavy, 1);
    check(g.combat.shots().back().start.z == -15.75f, "then the left one");
}

namespace {

// The arm guns beside a walker that looks east, the right one first.
constexpr std::array<fcop::Vec3, 2> kArms{{{4, 0.75f, -16.25f}, {4, 0.75f, -15.75f}}};
constexpr fcop::Vec3 kMount{4, 0.75f, -16};

// The cockpit leans toward the lock, in steps of 1/4096 turn.
bool near_to(float a, float b) {
    return std::fabs(a - b) < 0.01f;
}

// Four rays, each made at the arm by the parity of what is left and aimed from there at the target straight ahead.
void rays_leave_the_arms_in_turn(Game& g) {
    for (int shot = 0; shot < 4; ++shot) {
        const float side = (g.power() ? g.power() : g.ammo(0)) % 2 ? -15.75f : -16.25f;
        g.combat.take_events();
        g.hold(fcop::kGun, 1);
        const std::vector<fcop::EffectEvent> events = g.combat.take_events();
        check(!events.empty() && near_to(events[0].at.z, side), "at its arm");
        check(!events.empty() && near_to(events[0].way.z, -16 - side), "aimed from its arm");
    }
}

}  // namespace

// The shots of the gun and the special slot too (0x4590d0, 0x4595e0).
RE_TEST(gun_and_special_shots_leave_the_arms_in_turn) {
    Range r;
    r.turret(10, 8, 0, 5000);
    r.scene.actors.push_back(weapon(5, kLaser));
    Game mini(r), laser(r, kLaser), mortar(r);
    for (Game* g : {&mini, &laser, &mortar}) g->combat.arms(kArms, kMount);
    rays_leave_the_arms_in_turn(mini);
    rays_leave_the_arms_in_turn(laser);
    laser.boost();
    rays_leave_the_arms_in_turn(laser);
    for (int shot = 0; shot < 4; ++shot) {
        const float side = mortar.ammo(2) % 2 ? -15.75f : -16.25f;
        mortar.hold(fcop::kSpecial, 1);
        check(!mortar.combat.shots().empty() && near_to(mortar.combat.shots().back().start.z, side), "the shell's arm");
        mortar.hold(0, 80);
    }
}

// Program: the electric gun (0x45968a) and the flamethrower (0x459b1f) name the right arm whatever they have left.
RE_TEST(electric_gun_and_flames_stay_on_the_right_arm) {
    fcop::EffectData effects;
    fcop::EffectDef& flame = effects.defs[1][kFlameEffect];
    flame.kind = 87;
    flame.speed = 4;
    flame.life = 1;
    Range r;
    r.turret(10, 6, 0, 5000);
    r.scene.actors.push_back(weapon(5, kElectric));
    r.scene.actors.push_back(weapon(6, kFlames));
    Game electric(r, kElectric), flames(r, kFlames, &effects);
    electric.combat.arms(kArms, kMount);
    flames.combat.arms(kArms, kMount);
    for (int step = 0; step < 6; ++step) {
        const int left = electric.ammo(0);
        electric.combat.take_events();
        electric.hold(fcop::kGun, 1);
        const std::vector<fcop::EffectEvent> events = electric.combat.take_events();
        check(electric.ammo(0) == left || (!events.empty() && near_to(events[0].at.z, -16.25f)), "the bolt");
        flames.hold(fcop::kGun, 1);
        check(!flames.combat.flames().empty() && near_to(flames.combat.flames().back().at.z, -16.25f), "the flame");
    }
    check(electric.ammo(0) == 3748, "an even and an odd one");
}

// Program (FireHitscanWeapon 0x4595e0): so does the flash of the mini-gun, the radius of the arm's model is its size.
RE_TEST(mini_gun_flashes_at_the_arms_in_turn) {
    const Range r;
    Game g(r, kFusion);
    g.combat.arms({fcop::Vec3{4, 0.75f, -16.25f}, fcop::Vec3{4, 0.75f, -15.75f}}, {4, 0.75f, -16}, 0.25f);
    std::vector<float> sides;
    for (int step = 0; step < 6; ++step) {
        const int left = g.ammo(0);
        g.combat.take_events();
        g.hold(fcop::kGun, 1);
        if (g.ammo(0) == left) continue;
        const std::vector<fcop::EffectEvent> events = g.combat.take_events();
        check(!events.empty() && events[0].player && events[0].radius == 0.25f, "a flash as large as the arm");
        check(events[0].at.z == (left % 2 ? -15.75f : -16.25f), "even: the right arm, odd: the left one");
        sides.push_back(events[0].at.z);
    }
    check(sides.size() > 1 && sides[0] != sides[1], "one after the other");
}

// Program (0x447329): the arm that shot stands back further for 44 ticks, then comes home, 132 ticks in all.
RE_TEST(heavy_shot_kicks_its_arm_back) {
    Range r;
    r.scene.actors.push_back(weapon(5, kFusion));
    Game g(r, kFusion);
    const auto back = [&g](float right) { return g.combat.kick()[0] == right && g.combat.kick()[1] == 0; };
    const auto settle = [&g](int steps) {
        while (steps--) g.combat.settle_arms();
    };
    check(back(0), "at rest");
    g.hold(fcop::kHeavy, 1);
    check(back(0), "the shot leaves the arm where it was");
    settle(1);
    check(back(8 / 512.0f), "a step later it gives way");
    settle(5);
    check(back(84 / 1024.0f), "furthest, then slower home");
    settle(11);
    check(back(0), "at rest again, the other one never moved");
}

// Damage 150 a bite, 25 drones and a quarter more, reload 48 * 4096 / 218 = 901 ticks: every 113th step. A drone has 40
// points and pays each bite with the hit points of the bitten one, then it goes for the nearest other one (program).
RE_TEST(drone_bites_its_way_on) {
    Range r;
    r.scene.actors.push_back(weapon(5, kDrone));
    r.turret(10, 4, 0, 5);
    r.turret(11, 6, 3, 5);
    r.turret(12, 7, -2, 200);
    r.turret(13, 9, 1, 5);
    r.turret(14, -3, 0, 5);  // behind the walker
    Game g(r, kDrone);
    check(g.ammo(1) == 31, "31 drones");
    g.hold(fcop::kHeavy, 1);
    float lowest = 1;
    int steps = 0;
    for (; steps < 1500 && !g.combat.shots().empty(); ++steps) {
        lowest = std::min(lowest, g.combat.shots()[0].at.y);
        g.hold(0, 1);
    }
    check(!g.alive(10) && !g.alive(11), "it goes on from one to the next");
    check(g.points(12) == 50 && g.alive(13) && g.combat.shots().empty(), "and ends at one that is too much for it");
    check(g.alive(14), "nobody behind the walker");
    check(lowest > 0, "it does not run into the ground: " + std::to_string(lowest));
    g.hold(0, 120);
    const int left = g.ammo(1);
    g.hold(fcop::kHeavy, 113);
    check(g.ammo(1) == left - 1, "one in 113 steps");
    g.hold(fcop::kHeavy, 1);
    check(g.ammo(1) == left - 2, "the next one in the 114th");
    g.hold(0, 120);
    g.boost(fcop::kPowerHeavy);
    check(g.power(1) == 22, "22 boosted ones");
    g.hold(fcop::kHeavy, 20);
    check(g.power(1) == 19, "three to a volley when powered");
}

// Damage 250 (block+12) falling off to nothing at 3072 * 16 / 8192 = 6 cells, 30 shells (block+2) and a quarter more,
// reload 32 (block+8) = 601 ticks. Flag 4 (block+1): one shell a press, and a press while it flies sets it off for
// nothing (program).
RE_TEST(plasma_flare_is_set_off_by_the_button) {
    Range r;
    r.scene.actors.push_back(weapon(5, kFlare));
    r.turret(10, 6, 0, 1000);
    Game g(r, kFlare);
    check(g.ammo(2) == 37, "37 shells");
    g.hold(fcop::kSpecial, 40);
    check(g.ammo(2) == 36 && g.combat.shots().size() == 1 && g.points(10) == 1000, "one shell while it is held");
    const float high = g.combat.shots()[0].at.y;
    g.hold(0, 1);
    g.hold(fcop::kSpecial, 1);
    check(high > 1 && g.combat.shots().empty() && g.ammo(2) == 36, "the second press sets it off in the air");
    const int early = 1000 - g.points(10);
    check(early > 0 && early < 250, "a share of 250 points: " + std::to_string(early));
    g.hold(0, 40);
    g.hold(fcop::kSpecial, 1);
    check(g.ammo(2) == 35, "the next one after the reload");
    const int before = g.points(10);
    g.hold(0, 120);
    const int whole = before - g.points(10);
    check(g.combat.shots().empty() && whole > 200 && whole <= 250,
          "nearly all 250 where it lands: " + std::to_string(whole));
}

// Powered (type 20): where it is highest four more fly out of it (program), 200 points each within 6 cells. 15 shells
// and a quarter more. One press sets off all five.
RE_TEST(powered_flare_splits_up) {
    Range r;
    r.scene.actors.push_back(weapon(5, kFlare));
    r.turret(10, 6, 0, 5000);
    Game g(r, kFlare);
    g.boost(fcop::kPowerSpecial);
    check(g.power(2) == 18, "18 boosted shells");
    const auto until_split = [&g] {
        g.hold(fcop::kSpecial, 1);
        for (int i = 0; i < 100 && g.combat.shots().size() == 1; ++i) g.hold(0, 1);
        return g.combat.shots().size();
    };
    check(until_split() == 5 && g.power(2) == 17, "five shells for one");
    g.hold(0, 200);
    const int rain = 5000 - g.points(10);
    check(g.combat.shots().empty() && rain > 400 && rain < 1000, "most of 5 times 200: " + std::to_string(rain));
    check(until_split() == 5, "again");
    g.hold(fcop::kSpecial, 1);
    check(g.combat.shots().empty() && g.power(2) == 16, "all five at once by the button, for nothing");
}

// The mortar does not have flag 4: it fires while the button is held, and powered its shell splits as well.
RE_TEST(powered_mortar_splits_up) {
    Range r;
    put_block(r.scene.actors[3], 36, {20, 1, 10, 1, 16, 16, 100, 2048, 4096, 0, 3072, 0, 48});
    Game g(r);
    g.boost(fcop::kPowerSpecial);
    check(g.power(2) == 12, "12 boosted shells");
    g.hold(fcop::kSpecial, 39);
    check(g.power(2) == 10, "two in 39 steps, reload 16 = 300 ticks");
    std::size_t most = 0;
    for (int i = 0; i < 60; ++i) {
        g.hold(0, 1);
        most = std::max(most, g.combat.shots().size());
    }
    check(most > 5, "more shells than were fired: " + std::to_string(most));
}

// Damage 600 (block+12) within 2867 * 16 / 8192 = 5.6 cells, whoever they belong to, 30 mines and a quarter more,
// reload 16 = 300 ticks. It falls from the gun with 8 cells/s2, bounces with 5/8 of its speed and goes off when it lies
// still. Somebody within 1024 * 16 / 8192 = 2 cells and their own radius makes it jump up and go off 300 ticks later
// (program).
RE_TEST(bouncing_mine_waits_jumps_and_hurts_everybody) {
    Range r;
    r.scene.actors.push_back(weapon(5, kMine));
    r.turret(10, 4, 0, 5000);
    r.turret(11, 7, 0, 5000);  // beyond the radius
    Game g(r, kMine);
    check(g.ammo(2) == 37, "37 mines");
    g.hold(fcop::kSpecial, 1);
    check(g.ammo(2) == 36 && g.combat.shots().size() == 1, "one mine");
    int steps = 1, bounces = 0;
    float before = g.combat.shots()[0].way.y;
    for (; steps < 200 && !g.combat.shots().empty(); ++steps) {
        if (before < 0 && g.combat.shots()[0].way.y > 0) ++bounces;
        before = g.combat.shots()[0].way.y;
        check(!g.combat.shots()[0].armed, "nobody is near it");
        g.hold(0, 1);
    }
    check(bounces >= 2 && steps > 30 && steps < 85, "it bounces for about 2 s: " + std::to_string(steps));
    const int lost = 5000 - g.points(10);
    check(lost > 150 && lost < 250 && g.points(11) == 5000, "4 of 5.6 cells away: " + std::to_string(lost));
    // 5000 hit points and a quarter more, nearly all of the damage at 0.3 cells.
    check(g.player.health < 1 - 500 / 6250.0f && g.player.health > 1 - 600 / 6250.0f, "it hurts the walker");
    g.hold(fcop::kSpecial, 38);
    check(g.ammo(2) == 35, "one in 38 steps");
    g.hold(fcop::kSpecial, 1);
    check(g.ammo(2) == 34, "the next one in the 39th");

    Range nearby;
    nearby.scene.actors.push_back(weapon(5, kMine));
    nearby.turret(10, 2, 0, 5000);
    Game n(nearby, kMine);
    n.boost(fcop::kPowerSpecial);
    check(n.power(2) == 18, "18 boosted mines");
    n.hold(fcop::kSpecial, 1);
    n.hold(0, 1);  // a new mine is first looked at in the next step
    check(n.combat.shots().size() == 1 && n.combat.shots()[0].armed, "somebody is near");
    float highest = 0;
    for (steps = 1; steps < 200 && !n.combat.shots().empty(); ++steps) {
        highest = std::max(highest, n.combat.shots()[0].at.y);
        n.hold(0, 1);
    }
    check(highest > 2 && steps >= 37 && steps <= 39,
          "it jumps up and goes off after 300 ticks: " + std::to_string(steps));
    check(5000 - n.points(10) > 700 && 5000 - n.points(10) < 1000, "1000 points within 8 cells when powered");
}

// The definition of effect 170 (powered 175) as special_effects_of_the_program checks it.
fcop::EffectData wave_effects() {
    fcop::EffectData out;
    fcop::EffectDef d;
    d.kind = 92;
    d.start = -6554 / 4096.0f;
    d.end = 4;
    d.swell = 2454 / 512.0f * 300 / 256;
    d.width = 1228 / 512.0f;
    d.fade = 1;
    out.defs[1][kWaveEffect] = d;
    d.end = 2866 / 512.0f;
    d.swell = d.end * 300 / 256;
    d.width = 407 / 512.0f;
    d.fade = 3686 / 4096.0f;
    d.again = 3;
    d.pause = 407 / 4096.0f;
    out.defs[1][kPoweredWave] = d;
    return out;
}

// Damage 300 (block+12), 20 waves and a quarter more, reload 48 = 901 ticks. The ring of effect 170 grows from 1.6
// times half the walker's height to 4 cells and hurts 2.4 cells beyond, every fourth step (program). The walker that
// made it is spared.
RE_TEST(shockwave_hurts_all_around_but_not_the_walker) {
    const fcop::EffectData effects = wave_effects();
    Range r;
    r.scene.actors.push_back(weapon(5, kWave));
    r.turret(10, 3, 0, 5000);
    r.turret(11, -3, 0, 5000);
    r.turret(12, 0, 5, 5000);
    r.turret(13, 7, 0, 5000);  // too far
    Game g(r, kWave, &effects);
    check(g.ammo(2) == 25, "25 waves");
    g.hold(fcop::kSpecial, 1);
    check(g.ammo(2) == 24 && g.combat.rings().size() == 1 && g.combat.shots().empty(), "a ring, not a shot");
    g.hold(0, 40);
    check(g.combat.rings().empty(), "over within a second");
    const int ahead = 5000 - g.points(10), behind = 5000 - g.points(11), beside = 5000 - g.points(12);
    check(ahead > 200 && ahead == behind, "the same in front and behind: " + std::to_string(ahead));
    check(beside > 0 && beside < ahead && g.points(13) == 5000, "less farther out: " + std::to_string(beside));
    check(g.player.health == 1, "none for the walker");
    g.hold(0, 80);
    g.hold(fcop::kSpecial, 113);
    check(g.ammo(2) == 23, "one in 113 steps");
    g.hold(fcop::kSpecial, 1);
    check(g.ammo(2) == 22, "the next one in the 114th");
    g.hold(0, 120);
    g.boost(fcop::kPowerSpecial);
    check(g.power(2) == 12, "12 boosted waves");
    g.hold(fcop::kSpecial, 1);
    check(g.power(2) == 11 && g.combat.rings().size() == 3, "three rings when powered");
    g.hold(0, 60);
    check(g.combat.rings().empty() && g.player.health == 1, "they end as well");
}

// Damage 400 (block+12) within 2150 * 16 / 8192 = 4.2 cells, 30 grenades and a quarter more, reload 16 = 300 ticks. It
// bounces off the ground, goes off where it lies still, at whoever it touches, or by the button (flag 4, program).
RE_TEST(grenade_bounces_and_is_set_off_by_the_button) {
    Range r;
    r.scene.actors.push_back(weapon(5, kGrenade));
    r.turret(10, 10, 3, 5000);  // beside its way, no target: 17 degrees
    Game g(r, kGrenade);
    check(g.ammo(2) == 37, "37 grenades");
    g.hold(fcop::kSpecial, 1);
    int bounces = 0, steps = 0;
    float before = 1, end = 0;
    for (; steps < 300 && !g.combat.shots().empty(); ++steps) {
        if (before < 0 && g.combat.shots()[0].way.y > 0) ++bounces;
        before = g.combat.shots()[0].way.y;
        end = g.combat.shots()[0].at.x - 4;
        g.hold(0, 1);
    }
    check(g.combat.shots().empty() && bounces >= 1 && end > 7, "it bounces on: " + std::to_string(end));
    // The fuse: 48 = 901 ticks and up to half as long again.
    check(steps * 8 <= 901 + 901 * 31 / 64 + 8, "not later than its fuse: " + std::to_string(steps));
    const int lost = 5000 - g.points(10);
    check(lost > 0 && lost < 400 && g.player.health == 1,
          "a share of 400: " + std::to_string(lost) + " from " + std::to_string(end));

    g.hold(fcop::kSpecial, 1);
    g.hold(0, 5);
    g.hold(fcop::kSpecial, 1);
    check(g.combat.shots().empty() && g.ammo(2) == 35, "set off by the button, for nothing");
    check(g.player.health < 1, "too near: it hurts the walker");

    Range direct;
    direct.scene.actors.push_back(weapon(5, kGrenade));
    direct.turret(10, 6, 0, 5000);
    Game d(direct, kGrenade);
    d.boost(fcop::kPowerSpecial);
    check(d.power(2) == 20, "20 boosted grenades");
    d.hold(fcop::kSpecial, 1);
    d.hold(0, 120);
    check(5000 - d.points(10) > 480 && 5000 - d.points(10) <= 600, "nearly 600 at whom it hits when powered");
}

// An enemy's grenade (class 98, type 9) flies in an arc and hurts everybody around, not only the player.
RE_TEST(enemy_grenade_is_lobbed) {
    fcop::WeaponStats grenade;
    grenade.type = 9;
    grenade.damage = 100;
    grenade.radius = 2;
    grenade.speed = 8;
    grenade.range = 8;
    grenade.fuse = 900;
    Range r;
    r.turret(10, 1.5f, 0, 50);
    Game g(r);
    g.combat.shoot(99, grenade, {8, 0.6f, -16}, g.player, g.world);
    g.hold(0, 1);
    float highest = 0;
    for (int i = 0; i < 200 && !g.combat.shots().empty(); ++i) {
        highest = std::max(highest, g.combat.shots()[0].at.y);
        g.hold(0, 1);
    }
    check(highest > 1.5f && g.combat.shots().empty() && g.player.health < 1, "an arc onto the walker");
    check(g.points(10) < 50, "and whoever stands next to it");
}

// The order of the menu (program), and the numbers by name: flamethrower 2, gatling laser 1, electric gun 3, riot 5.
RE_TEST(menu_choice_becomes_weapon_numbers) {
    check(fcop::loadout({0, 0, 0}) == fcop::kStartLoadout, "the first of each slot are the start weapons");
    check(fcop::loadout({1, 1, 1}) == fcop::Loadout{2, 18, 34} &&
              fcop::loadout({2, 2, 2}) == fcop::Loadout{1, 19, 33} &&
              fcop::loadout({3, 3, 3}) == fcop::Loadout{3, 20, 35} &&
              fcop::loadout({4, 4, 4}) == fcop::Loadout{5, 21, 36},
          "the others");
}

RE_TEST_DATA(gun_weapons_in_every_map) {
    same_in_every_map(game_dir, {&kLaser, &kFlames, &kElectric, &kRiot});
}

RE_TEST_DATA(heavy_weapons_in_every_map) {
    same_in_every_map(game_dir, {&kConcussion, &kHyper, &kFusion, &kDrone});
}

RE_TEST_DATA(special_weapons_in_every_map) {
    same_in_every_map(game_dir, {&kFlare, &kMine, &kWave, &kGrenade});
}

// What the shockwave takes from its effects, and the models of the shots: their height says how far from the ground a
// mine or grenade lies.
RE_TEST_DATA(special_weapon_effects_and_models) {
    const std::wstring missions = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::MissionFile mission = fcop::load_mission(missions + L"M2C");
    const fcop::EffectData effects = fcop::load_effects(fcop::load_mission(missions + L"GlblData"), mission);
    const fcop::EffectData want = wave_effects();
    for (const int id : {kWaveEffect, kPoweredWave}) {
        const fcop::EffectDef &a = effects.defs[1].at(id), &b = want.defs[1].at(id);
        check(a.kind == b.kind && a.start == b.start && a.end == b.end && a.swell == b.swell && a.width == b.width &&
                  a.fade == b.fade && a.again == b.again && (b.again == 1 || a.pause == b.pause),
              "effect " + std::to_string(id));
    }
    for (const fcop::Actor& a : fcop::load_actors(mission).actors) {
        fcop::PlayerWeapon w;
        if (!fcop::player_weapon(a, w) || w.id < 32) continue;
        for (const fcop::WeaponStats& s : {w.normal, w.powered}) {
            check((s.model != 0) == (s.type != 15), "a model for all but the shockwave: " + std::to_string(w.id));
            for (const fcop::Resource& r : mission.resources) {
                if (r.type != "Cobj" || static_cast<int>(r.number) != s.model) continue;
                const fcop::Model m = fcop::parse_model(r.data);
                const float half = m.bounds.empty() ? -1 : m.bounds[0].half.y;
                check(m.error.empty() && half >= 0 && half < 0.2f, "its height: " + std::to_string(half));
            }
        }
    }
}

// Program: the gun of a path turret (class 20) with bit 0 of byte 56 has hit points of its own, any other hands a hit
// on to its vehicle (TurretPartHandler 0x4253c0). No record of the game has the bit, so only a carrier's guns get a
// body of their own in Combat::add_parts.
RE_TEST_DATA(no_path_turret_has_a_gun_with_hit_points_of_its_own) {
    const std::wstring missions = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    int turrets = 0;
    for (const wchar_t* name : kMaps) {
        const std::string map = fcop::test::utf8(name);
        const fcop::ActorList list = fcop::load_actors(fcop::load_mission(missions + name));
        check(list.error.empty(), map + " actors " + list.error);
        for (const fcop::Actor& a : list.actors) {
            if (a.kind != 20) continue;
            ++turrets;
            check(!(a.u8(56) & 1), map + " path turret " + std::to_string(a.number));
        }
    }
    check(turrets > 0, "path turrets: " + std::to_string(turrets));
}

// Every map defines the same fifteen player weapons; the three the walker starts with have the values the tests above
// use. The weapon definitions of the other actors (class 98) are one such block each.
RE_TEST_DATA(start_weapons_in_every_map) {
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

// The shot in flight is the model of slot 0 of the weapon definition, powered that of slot 3. Guns that hit at once,
// the shield, the beam and the bombs of 35 have none. Every map numbers them anew; the numbers here are those of
// mission 1.
RE_TEST_DATA(weapons_name_the_models_of_their_shots) {
    struct Models {
        int id;
        int normal, powered;
    };
    constexpr Models kModels[] = {{0, 0, 0},      {1, 0, 0},      {2, 0, 0},      {3, 0, 0},      {5, 0, 0},
                                  {16, 131, 131}, {18, 0, 0},     {19, 132, 133}, {20, 134, 135}, {21, 136, 136},
                                  {32, 137, 137}, {33, 134, 135}, {34, 138, 139}, {35, 0, 0},     {36, 140, 140}};
    const std::wstring missions = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    for (const wchar_t* name : kMaps) {
        const std::string map = fcop::test::utf8(name);
        const fcop::MissionFile mission = fcop::load_mission(missions + name);
        std::set<int> models;
        for (const fcop::Resource& r : mission.resources)
            if (r.type == "Cobj") models.insert(static_cast<int>(r.number));
        int found = 0;
        for (const fcop::Actor& a : fcop::load_actors(mission).actors) {
            fcop::PlayerWeapon w;
            if (fcop::player_weapon(a, w)) {
                for (const Models& m : kModels) {
                    if (m.id != w.id) continue;
                    ++found;
                    const std::string what = map + " weapon " + std::to_string(w.id) + ": " +
                                             std::to_string(w.normal.model) + " " + std::to_string(w.powered.model);
                    check(map != "M2C" || (w.normal.model == m.normal && w.powered.model == m.powered), what);
                    check((w.normal.model != 0) == (m.normal != 0) && (w.powered.model != 0) == (m.powered != 0),
                          what + " has models");
                    check((!m.normal || models.count(w.normal.model)) && (!m.powered || models.count(w.powered.model)),
                          what + " is in the map");
                }
                continue;
            }
            // Everybody else's weapon that shoots something which flies has a model too.
            int id = 0;
            fcop::WeaponStats stats;
            if (!fcop::weapon_def(a, id, stats) || !stats.model) continue;
            check(models.count(stats.model), map + " weapon " + std::to_string(id) + " model is in the map");
        }
        check(found == 15, map + " definitions " + std::to_string(found));
    }
}

// The mortar of the player in mission 1: its muzzle effect 140 leads to the glow 141, which draws a purple ribbon
// behind the shell, a point every 614 / 512 cells, and fades once the shell is gone.
RE_TEST_DATA(shots_draw_the_trail_of_their_muzzle_effect) {
    const std::wstring missions = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::EffectData data =
        fcop::load_effects(fcop::load_mission(missions + L"GlblData"), fcop::load_mission(missions + L"M2C"));
    const fcop::EffectDef& glow = data.defs[1].at(141);
    check(glow.kind == 87 && glow.gap == 614 / 512.0f && glow.from == 0x60407F && glow.to == 0x180040 &&
              glow.stages[0] == 1024 / 4800.0f,
          "effect 141");
    // The picture before it stays at the gun, that of the flare goes along with the shell.
    check(!data.defs[1].at(140).follows && data.defs[1].at(151).follows, "which picture follows");
    fcop::Effects effects(data);
    fcop::EffectEvent flash;
    flash.effect = 140;
    flash.bank = 1;
    flash.shot = 7;
    effects.play(flash);
    float x = 0;
    for (int i = 0; i < 60; ++i) {
        effects.step();
        x += 0.25f;
        effects.follow(7, {x, 0, 0}, {1, 0, 0});
    }
    check(effects.trails().size() == 1 && effects.trails()[0].shot == 7, "one trail");
    const fcop::Trail& t = effects.trails()[0];
    check(t.head.x == x && t.points.size() >= 3, "points " + std::to_string(t.points.size()));
    const float apart = t.points.back().at.x - t.points[t.points.size() - 2].at.x;
    check(std::abs(apart - glow.gap) < 0.001f, "a gap apart: " + std::to_string(apart));
    check(t.points.front().age < glow.life && t.points.front().age > t.points.back().age, "the old ones are gone");
    for (int i = 0; i < 40; ++i) effects.step();
    check(effects.trails().empty(), "faded after the shot");
}

// Program (TestActorPair 0x450190): a shot meets the model boxes of the legs and of the cockpit. The boxes are those of
// M2C (3DBB, 512 to a cell): standing, and the pose of the hover.
RE_TEST(a_passing_shot_meets_the_walker_and_the_hover_up_to_their_boxes) {
    const auto cells = [](float n) { return n / 512; };
    for (const bool hover : {false, true}) {
        Range r;
        Game g(r);
        if (hover) {
            g.player.legs = {
                {0, cells(88.f), cells(-168.f)}, 0, {cells(132.f), cells(89.f), cells(168.f)}, cells(214.f)};
            g.player.cockpit = {
                {0, cells(119.f), cells(71.f)}, 0, {cells(102.f), cells(98.f), cells(230.f)}, cells(252.f)};
        }
        const float y = g.player.y + cells(100.f);  // in the legs, the hover's cockpit reaches down here too
        // Whether a shot, a point, that flies the whole line meets the player.
        const auto passing = [&](fcop::Vec3 at, const fcop::Vec3& step) {
            fcop::World::Body shot;
            for (int i = 0; i < 200; ++i) {
                shot.place.t = shot.middle = at;
                at.x += step.x;
                at.z += step.z;
                if (g.player.met_by(shot)) return true;
            }
            return false;
        };
        // The walker stands at (4, -16) and looks east: the legs are the wider of the two boxes.
        const float side = cells(132.f), back = cells(hover ? -336.f : -148.f), front = cells(hover ? 301.f : 180.f);
        for (const float gap : {-0.02f, 0.02f}) {
            const bool hits = gap < 0;
            const std::string what = std::string(hover ? "hover" : "walker") + (hits ? " inside " : " outside ");
            for (const float z : {-16 - side - gap, -16 + side + gap})
                check(passing({6, y, z}, {-0.02f, 0, 0}) == hits, what + "from the front");
            for (const float x : {4 + back - gap, 4 + front + gap})
                check(passing({x, y, -18}, {0, 0, 0.02f}) == hits, what + "from the side");
        }
    }
}

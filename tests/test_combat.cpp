#include <algorithm>
#include <cmath>
#include <set>
#include <string>

#include "data/effects.h"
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
    int reach = 0;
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
    // With another weapon in the gun slot, the scene already has its definition.
    Game(const Range& r, const Gun& gun, const fcop::EffectData* effects = nullptr)
        : world(r.terrain, r.scene),
          combat(r.scene, gun.id < 16 ? fcop::Loadout{gun.id, 16, 32} : fcop::Loadout{0, gun.id, 32}, effects) {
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

// Whether every map has these weapons with these values.
void same_in_every_map(const std::string& game_dir, std::initializer_list<const Gun*> guns) {
    constexpr const wchar_t* kMaps[] = {L"ConFt", L"HK",   L"JOKE", L"LAX1", L"LAX2", L"M1A1", L"M2C", L"M3A",
                                        L"M3B",   L"M4A1", L"Mp",   L"OV",   L"OVMP", L"Slim", L"Un"};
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
                                      (gun->normal.type != 13 || a.i16(at + 16) == b.reach);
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
    check(g.points(10) == 47 && g.ammo(0) == 3749 && g.combat.beams().size() == 1, "three points and one bolt");
    g.hold(fcop::kGun, 6);
    check(g.points(10) == 41 && g.ammo(0) == 3747 && lost() == 0, "every third step, the target only");
    g.hold(0, 5);
    check(g.combat.beams().empty(), "the bolt goes out");
    g.boost();
    check(g.power() == 625, "625 boosted shots");
    g.hold(fcop::kGun, 1);
    check(g.points(10) == 35 && g.combat.beams().size() == 3, "six points and three bolts");
    check(lost() == 12 && g.points(20) == 50, "two of the three beside it, six points each: " + std::to_string(lost()));
}

// Damage 6 (block+12) for whoever a flame touches, once per flame. The flames of effect 40: 2048 / 512 = 4 cells a
// second for 6144 / 4096 = 1.5 s, one every 134 / 512 cells. 3000 shots and a quarter more, one each step.
RE_TEST_DATA(flamethrower_burns_what_its_flames_touch) {
    const std::wstring missions = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::EffectData effects =
        fcop::load_effects(fcop::load_mission(missions + L"GlblData"), fcop::load_mission(missions + L"M2C"));
    const fcop::EffectDef& flame = effects.defs[1].at(kFlameEffect);
    check(flame.kind == 87 && flame.speed == 4 && flame.life == 1.5f && flame.gap == 134 / 512.0f &&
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

// Damage 50 (block+12), powered 100, 75 shots (block+2) and a quarter more, reload 16 * 4096 / 218 = 300 ticks: every
// 38th step. The light of effect 100: 16384 / 512 = 32 cells a second for (1228 + 37) / 4096 s, so 9.9 cells far. It
// goes through everybody, each once, and ends at walls (program).
RE_TEST_DATA(concussion_beam_goes_through_everybody) {
    const std::wstring missions = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::EffectData effects =
        fcop::load_effects(fcop::load_mission(missions + L"GlblData"), fcop::load_mission(missions + L"M2C"));
    const fcop::EffectDef& light = effects.defs[1].at(kBeamEffect);
    check(light.kind == 87 && light.speed == 32 && light.life == 1265 / 4096.0f && light.radius == 38 / 512.0f &&
              light.chain == 101,
          "effect 100");
    Range r;
    r.scene.actors.push_back(weapon(5, kConcussion));
    r.turret(10, 4, 0, 500);
    r.turret(11, 7, 0, 500);
    r.turret(12, 6, 2, 500);   // beside it
    r.turret(13, 12, 0, 500);  // too far
    Game g(r, kConcussion, &effects);
    check(g.ammo(1) == 93, "93 shots");
    g.hold(fcop::kHeavy, 1);
    check(g.ammo(1) == 92 && g.combat.rays().size() == 1 && g.combat.shots().empty(), "a beam, not a shot");
    g.hold(0, 12);
    check(g.points(10) == 450 && g.points(11) == 450, "50 points for both in the way");
    check(g.combat.rays().size() == 1 && g.combat.rays()[0].far_end > 9.8f && g.combat.rays()[0].far_end < 9.9f,
          "it stands there, 9.9 cells long");
    g.hold(0, 24);
    check(g.points(10) == 450 && g.points(11) == 450 && g.combat.rays().empty(), "once each, then it is gone");
    check(g.points(12) == 500 && g.points(13) == 500, "nobody beside it or beyond it");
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

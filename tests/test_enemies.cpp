#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "data/mission_file.h"
#include "re/test.h"
#include "sim/combat.h"
#include "sim/enemies.h"
#include "support.h"

using re::test::check;

namespace {

constexpr float kEast = 1.5707963f;  // heading of something that looks at growing x
constexpr float kFull = 6250;        // the player's 5000 hit points (actor field 4) and a quarter more

void put16(std::vector<std::uint8_t>& f, std::size_t at, int v) {
    f[at] = static_cast<std::uint8_t>(v);
    f[at + 1] = static_cast<std::uint8_t>(v >> 8);
}

// Flags, hit points, contact damage and team at the start of the class's part.
fcop::Actor living(std::uint32_t number, int kind, std::uint32_t flags, int hit_points, int contact, int team) {
    fcop::Actor a;
    a.number = number;
    a.kind = static_cast<std::uint8_t>(kind);
    a.fields.assign(128, 0);
    put16(a.fields, 0, static_cast<int>(flags));
    put16(a.fields, 2, static_cast<int>(flags >> 16));
    put16(a.fields, 4, hit_points);
    put16(a.fields, 6, contact);
    a.fields[8] = static_cast<std::uint8_t>(team);
    return a;
}

// 64x64 flat cells, the player of M2C at (player_x, -32) and enemies west of them, looking their way.
struct Range {
    fcop::Terrain terrain;
    fcop::Scene scene;

    Range() {
        terrain.width = terrain.depth = 64;
        fcop::GroundFace f;
        f.corners = 4;
        f.v[0] = {0, 0, -64};
        f.v[1] = {64, 0, -64};
        f.v[2] = {64, 0, 0};
        f.v[3] = {0, 0, 0};
        terrain.ground.push_back(f);
        fcop::Model box;
        box.shapes.push_back({});
        for (int i = 0; i < 8; ++i)
            box.shapes[0].push_back({(i & 1) ? 0.5f : -0.5f, (i & 2) ? 1.0f : 0.0f, (i & 4) ? 0.5f : -0.5f});
        scene.models.emplace(1, box);
        scene.actors = {living(1, 1, 0x80240, 5000, 1, 31)};
    }
    void add(fcop::Actor a, float x = 20, float z = -32, bool disabled = false) {
        a.disabled = disabled;
        scene.actors.push_back(a);
        if (!disabled) scene.instances.push_back({1, a.number, fcop::stand({x, 0, z}, kEast)});
    }
};

struct Game {
    fcop::Enemies enemies;
    fcop::World world;
    fcop::Combat combat;
    fcop::Player player;
    int steps = 0;

    // The player stands far cells east of an enemy at x 20.
    Game(Range& r, float away, float z = -32)
        : enemies(r.scene), world(r.terrain, r.scene), combat(r.scene), scene_(r.scene) {
        player.place(20 + away, z, 0, world);
    }
    void step() {
        player.step(0, world, 0);
        enemies.step(scene_, combat, player, world);
        combat.step(0, player, world);
        ++steps;
    }
    void run(int n) {
        for (int i = 0; i < n; ++i) step();
    }
    int lost() const { return static_cast<int>(std::lround((1 - player.health) * kFull)); }
    // The steps at which the player lost something, and how much.
    std::vector<std::pair<int, int>> hits(int n) {
        std::vector<std::pair<int, int>> out;
        for (int i = 0; i < n; ++i) {
            const int before = lost();
            step();
            if (lost() > before) out.push_back({steps, lost() - before});
        }
        return out;
    }
    fcop::Scene& scene_;
};

// The records of M2C the scenes are built from.
struct Records {
    std::vector<fcop::Actor> all;

    explicit Records(const std::string& game_dir) {
        const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
        all = fcop::load_actors(fcop::load_mission(root + L"\\missions\\M2C")).actors;
    }
    const fcop::Actor* find(std::uint32_t number) const {
        for (const fcop::Actor& a : all)
            if (a.number == number) return &a;
        return nullptr;
    }
    // A range with the weapons of M2C and the actor on it.
    bool range(std::uint32_t number, Range& r) const {
        const fcop::Actor* a = find(number);
        if (!a) return false;
        for (const fcop::Actor& w : all)
            if (w.kind == 98) r.scene.actors.push_back(w);
        r.add(*a);
        return true;
    }
};

// What an enemy of M2C does, every number read from its files:
// hp     actor field 4, destroyed below zero (program)
// reach  cells: field 12 of the gun block * 16 / 8192
// damage field 12 of the weapon definition (class 98)
// first  steps of 8 ticks from the first hit to the second and the third: delay and reload of the definition
//        (fields 10 and 8) * 4096 / 218 ticks, for class 27 at least the two waits (fields 46 and 48)
struct Expected {
    std::uint32_t actor;
    int kind, hit_points;
    float reach;
    int damage, second, third;
};

void behaves(const Records& m2c, const Expected& want) {
    const std::string who = "class " + std::to_string(want.kind) + " act" + std::to_string(want.actor);
    Range beyond, within;
    check(m2c.range(want.actor, beyond) && m2c.range(want.actor, within), who + " is in M2C");
    if (beyond.scene.actors.size() < 2) return;

    Game blind(beyond, want.reach + 0.2f);
    blind.run(200);
    check(blind.lost() == 0 && blind.combat.shots().empty(),
          who + " does not see beyond " + std::to_string(want.reach));

    Game g(within, 5);
    const fcop::Enemy* e = g.enemies.find(want.actor);
    const fcop::Body* body = g.combat.body(want.actor);
    check(e && e->kind == want.kind && !e->weapons.empty(), who + " has a gun for the player");
    check(body && body->vitals.hit_points == want.hit_points, who + " hit points");
    if (!e || e->weapons.empty()) return;
    check(std::abs(e->weapons[0].block.range - want.reach) < 0.01f, who + " reach");

    // Weapons that reload every few shots: three hits show both gaps.
    const auto hits = g.hits(600);
    check(hits.size() >= 3, who + " hits: " + std::to_string(hits.size()));
    if (hits.size() < 3) return;
    check(hits[0].second == want.damage, who + " damage " + std::to_string(hits[0].second));
    const int second = hits[1].first - hits[0].first, third = hits[2].first - hits[0].first;
    check(std::abs(second - want.second) <= 2 && std::abs(third - want.third) <= 3,
          who + " rate " + std::to_string(second) + " " + std::to_string(third));
}

}  // namespace

// Class 5, vehicle with weapon 2: a shot every (8 + 32) * 4096 / 218 = 751 ticks.
RE_TEST_DATA(enemy_vehicle) {
    behaves(Records(game_dir), {31, 5, 45, 8, 100, 94, 188});
}

// Class 6, standing turret with weapon 2.
RE_TEST_DATA(enemy_turret) {
    behaves(Records(game_dir), {44, 6, 30, 12, 100, 94, 188});
}

// Class 8, gun turret with weapon 8: two shots 3 apart (56 ticks), then the reload of 32 (601) and 3 again.
RE_TEST_DATA(enemy_gun_turret) {
    behaves(Records(game_dir), {38, 8, 50, 12, 100, 7, 89});
}

// Class 20, carrier with a mounted gun, weapon 2.
RE_TEST_DATA(enemy_carrier) {
    behaves(Records(game_dir), {112, 20, 30, 8, 100, 94, 188});
}

// Class 26, walker with weapon 1: two shots 16 apart (300 ticks), then the reload of 32 and 16 again.
RE_TEST_DATA(enemy_walker) {
    behaves(Records(game_dir), {182, 26, 3, 8, 5, 38, 150});
}

// Class 27, pop-up shooter with weapon 4: its waits 32 and 24 (1052 ticks) are longer than the reload of 16.
RE_TEST_DATA(enemy_popup_shooter) {
    behaves(Records(game_dir), {202, 27, 30, 12, 75, 139, 277});
}

// Class 28, the one path turret of M2C that is there without a script: hit points 60, its guns on the slots 5 to 7.
// Class 30: the three of M2C have their weapon off (flag 0x100) until a script turns it on.
RE_TEST_DATA(enemy_path_turret_and_scripted_gun) {
    const Records m2c(game_dir);
    Range r;
    check(m2c.range(27, r), "act27");
    Game g(r, 5);
    const fcop::Enemy* e = g.enemies.find(27);
    check(e && e->kind == 28 && !e->weapons.empty() && g.combat.body(27)->vitals.hit_points == 60,
          "path turret with a gun and 60 hit points");
    check(!g.hits(300).empty(), "it shoots the player");

    Range off;
    check(m2c.range(435, off), "act435");
    Game quiet(off, 5);
    const fcop::Enemy* gun = quiet.enemies.find(435);
    check(gun && !gun->weapons.empty() && gun->weapons[0].off && quiet.hits(300).empty(),
          "class 30 waits for its script");
    check(quiet.enemies.order(435, 30, 1) && !quiet.hits(300).empty(), "message 30 turns it on");
}

// sac612: every 100 * 5 = 500 ticks a walker, 7 at once, 10 in all.
RE_TEST_DATA(enemy_spawner) {
    const Records m2c(game_dir);
    const fcop::Actor* a = m2c.find(612);
    check(a && a->spawner && !a->disabled && a->kind == 26 && a->spawn_every == 500 && a->spawn_alive == 7 &&
              a->spawn_total == 10,
          "sac612 of M2C");
    if (!a) return;
    Range r;
    r.add(*a);
    Game g(r, 30);
    check(g.enemies.all().empty() && g.combat.body(612) == nullptr, "nothing before its time");
    g.run(63);
    check(g.enemies.all().size() == 1, "the first after 500 ticks");
    g.run(63 * 8);
    check(g.enemies.all().size() == 7, "seven at once: " + std::to_string(g.enemies.all().size()));
}

// A walker of one block per second on a square path: field 34 = 273 gives ((273*256)/300 >> 4) = 14 units a tick,
// 0.51 cells a second. It stands still once it sees the player.
RE_TEST(walkers_follow_their_path_and_stop_to_shoot) {
    Range r;
    fcop::Actor walker = living(10, 26, 0x81000, 3, 0, 0);
    walker.slots = {{"Cobj", 1}, {"Cnet", 7}};
    walker.east = 20;
    walker.south = 32;
    put16(walker.fields, 34, 273);
    put16(walker.fields, 16, 1);      // weapon 1
    put16(walker.fields, 20, 0x101);  // mode 1, a class
    put16(walker.fields, 22, 1);      // the player
    put16(walker.fields, 24, 4096);
    put16(walker.fields, 26, 4096);
    put16(walker.fields, 28, 2048);  // 4 cells
    fcop::Actor weapon;
    weapon.number = 2;
    weapon.kind = 98;
    weapon.fields.assign(32, 0);
    weapon.fields[0] = weapon.fields[1] = 1;  // id and type
    weapon.fields[6] = 1;
    r.scene.actors.push_back(weapon);
    fcop::PathNode a, b;
    a.at = {20, 0, -32};
    b.at = {28, 0, -32};
    a.link[0] = 1;
    b.link[0] = 0;
    r.scene.paths[7] = {a, b};
    r.add(walker);
    Game g(r, 30);
    g.run(375);  // ten seconds
    const fcop::Enemy* e = g.enemies.find(10);
    check(e != nullptr, "the walker is there");
    if (!e) return;
    check(std::abs(e->at.x - 25.1f) < 0.3f, "ten seconds along the path: " + std::to_string(e->at.x));
    check(std::abs(g.combat.body(10)->centre().x - e->at.x) < 0.01f, "its body goes along");
    g.player.place(e->at.x + 3, -32, 0, g.world);
    g.step();
    const float stood = g.enemies.find(10)->at.x;
    g.run(100);
    check(g.enemies.find(10)->sees_player() && g.enemies.find(10)->at.x == stood, "stops to shoot");
}

// Contact damage is actor field 6, both ways, unless flag 0x80. A soldier of 3 hit points loses the player's 1 every
// step and is gone in the fourth; a mine (a prop of M2C with flags 0x41, 150) costs the player once.
RE_TEST(touching_hurts_both) {
    Range r;
    r.add(living(10, 26, 0x81000, 3, 0, 0), 25, -32);
    r.add(living(11, 11, 0x41, 1, 150, 0), 40, -32);
    r.add(living(12, 11, 0xC1, 1, 0, 0), 50, -32);
    Game g(r, 5);
    g.run(3);
    check(g.combat.body(10)->alive && g.lost() == 0, "three steps over a soldier");
    g.run(1);
    check(!g.combat.body(10)->alive, "run over");
    g.player.place(40, -32, 0, g.world);
    g.run(10);
    check(g.lost() == 150 && !g.combat.body(11)->alive, "the mine: " + std::to_string(g.lost()));
    g.player.place(50, -32, 0, g.world);
    g.run(10);
    check(g.combat.body(12)->alive, "flag 0x80 takes nothing");
}

RE_TEST(armour_at_zero_is_death) {
    Range r;
    r.add(living(10, 11, 0x41, 100, 7000, 0), 25, -32);
    Game g(r, 5);
    g.run(2);
    check(g.player.health == 0 && g.player.state == fcop::State::Dead, "dead");
}

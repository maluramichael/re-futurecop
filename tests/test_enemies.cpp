#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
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
        box.bounds.push_back({{0, 0.5f, 0}, 0.9f, {0.5f, 0.5f, 0.5f}, 0.75f});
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
    unsigned held = 0;  // the player's buttons

    // The player stands far cells east of an enemy at x 20.
    Game(Range& r, float away, float z = -32)
        : enemies(r.scene), world(r.terrain, r.scene), combat(r.scene), scene_(r.scene) {
        player.place(20 + away, z, 0, world);
    }
    void step() {
        player.step(held, world, 0);
        enemies.step(scene_, combat, player, world);
        combat.step(held, player, world);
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
    fcop::MissionFile file;
    std::vector<fcop::Actor> all;

    explicit Records(const std::string& game_dir) {
        const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
        file = fcop::load_mission(root + L"\\missions\\M2C");
        all = fcop::load_actors(file).actors;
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

// Program (UpdateEnemyWeapons 0x44e5e0): reload and delay run whether or not the gun has a target, so whoever comes
// back after that time is shot at once. act44 reloads for 751 ticks.
RE_TEST_DATA(enemy_gun_loads_without_a_target) {
    Range r;
    check(Records(game_dir).range(44, r), "act44 is in M2C");
    Game g(r, 5);
    const auto next_hit = [&] {
        const int from = g.steps, before = g.lost();
        while (g.lost() == before && g.steps - from < 300) g.step();
        return g.steps - from;
    };
    const int loaded = next_hit();
    check(loaded < 60, "the first shot: " + std::to_string(loaded));
    g.player.place(20 + 14, -32, 0, g.world);  // out of its 12 cells
    g.run(228 - g.steps);                      // it looks for a target every 76 steps, in step 229 again
    g.player.place(20 + 5, -32, 0, g.world);
    const int again = next_hit();
    check(again <= loaded + 3, "loaded again: " + std::to_string(again) + ", at first " + std::to_string(loaded));
}

// Which way a gun lets a shot go (program, FireEnemyWeapon 0x44d960): it takes the cosine of the angle off the nose
// against 0xec83 / 65536, about 22.5 degrees. Flag 1 of the gun block holds the shot back when the target is within
// that ahead, 2 when it is within that behind, 4 when it is in neither. With 0x800 the cosine has to reach
// 62000 / 65536, about 18.9 degrees. act44 of M2C without its turn speed (field 40), so that it cannot aim.
RE_TEST_DATA(enemy_fires_by_sector) {
    const Records m2c(game_dir);
    const auto fires = [&](int sector, float degrees) {
        Range r;
        check(m2c.range(44, r), "act44 is in M2C");
        fcop::Actor& a = r.scene.actors.back();
        put16(a.fields, 40, 0);
        put16(a.fields, 18, (a.i16(18) & ~0x807) | sector);
        const float off = degrees * 3.14159265f / 180;
        Game g(r, 5 * std::cos(off), -32 + 5 * std::sin(off));
        g.run(200);
        return g.lost() > 0;
    };
    struct Case {
        int sector;
        float degrees;
        bool fires;
    };
    for (const Case& c :
         {Case{6, 21, true}, Case{6, 24, false}, Case{6, -21, true}, Case{6, -24, false}, Case{6, 180, false},
          Case{2, 90, true}, Case{2, 155, true}, Case{2, 160, false}, Case{4, 0, true}, Case{4, 90, false},
          Case{4, 170, true}, Case{1, 21, false}, Case{1, 24, true}, Case{1, 180, true}, Case{0x806, 17, true},
          Case{0x806, 21, false}, Case{0, 180, true}})
        check(fires(c.sector, c.degrees) == c.fires, "sector flags " + std::to_string(c.sector) + " at " +
                                                         std::to_string(static_cast<int>(c.degrees)) + " degrees");
}

namespace {

// The ways of 60 shots act44 of M2C fires with a weapon of type 1 straight at the walker 5 cells east, its gun block
// with these flags.
std::vector<fcop::Vec3> ways_of_shots(const Records& m2c, int flags) {
    Range r;
    check(m2c.range(44, r), "act44 is in M2C");
    fcop::Actor& a = r.scene.actors.back();
    put16(a.fields, 40, 0);
    put16(a.fields, 18, (a.i16(18) & ~0x81f) | flags);
    for (fcop::Actor& w : r.scene.actors)
        if (w.kind == 98) w.fields[1] = 1;
    Game g(r, 5);
    std::vector<fcop::Vec3> out;
    for (int i = 0; i < 20000 && out.size() < 60; ++i) {
        g.player.health = 1;
        g.step();
        for (const fcop::EffectEvent& e : g.combat.take_events())
            if (e.shot && (e.way.x != 0 || e.way.z != 0)) out.push_back(e.way);
    }
    check(out.size() == 60, "it keeps firing with flags " + std::to_string(flags));
    return out;
}

// Whether one part of the ways strays from straight by up to 0x1000 / 65536 both ways, or not at all.
void check_strays(std::vector<float> parts, float straight, bool on, const std::string& what) {
    constexpr float kMost = 0x1000 / 65536.0f, kNear = 1e-4f;
    const auto [low, high] = std::minmax_element(parts.begin(), parts.end());
    const float least = *low - straight, most = *high - straight;
    const bool wide = least < -kMost / 2 && most > kMost / 2, inside = least >= -kMost - kNear && most <= kMost + kNear;
    check(on ? wide && inside : least > -kNear && most < kNear,
          what + ": " + std::to_string(least) + " to " + std::to_string(most));
}

}  // namespace

// Program (FireEnemyWeapon 0x44d960): the flags 8 and 0x10 of the gun block add -0x1000 to 0xfff / 65536 at random to
// the unit way of a shot, 8 to the upright part, 0x10 to each of the two level ones with bits of its own.
RE_TEST_DATA(enemy_gun_flags_spread_the_aim) {
    const Records m2c(game_dir);
    const fcop::Vec3 straight = ways_of_shots(m2c, 0).front();
    for (const int flags : {0, 8, 0x10, 0x18}) {
        std::vector<float> east, up, south, apart;
        for (const fcop::Vec3& way : ways_of_shots(m2c, flags)) {
            east.push_back(way.x);
            up.push_back(way.y);
            south.push_back(way.z);
            apart.push_back(std::abs(way.x - straight.x - way.z + straight.z));
        }
        const std::string with = " with flags " + std::to_string(flags);
        const bool level = (flags & 0x10) != 0;
        check_strays(east, straight.x, level, "east" + with);
        check_strays(up, straight.y, (flags & 8) != 0, "up" + with);
        check_strays(south, straight.z, level, "south" + with);
        check(!level || *std::max_element(apart.begin(), apart.end()) > 1 / 32.0f, "each level part on its own");
    }
}

// Program (FireEnemyWeapon 0x44d960): a blocked shot goes back, the gun is unloaded and its timer set back 0 to 255
// ticks, so the retry comes a delay and that much later, not at once when the way is free. act44 of M2C without its
// turn speed: 60 degrees off its nose sector flags 6 block it, straight ahead they do not.
RE_TEST_DATA(enemy_blocked_shot_waits) {
    const Records m2c(game_dir);
    int longest = 0;
    for (int blocked = 200; blocked < 250; blocked += 7) {
        Range r;
        check(m2c.range(44, r), "act44 is in M2C");
        fcop::Actor& a = r.scene.actors.back();
        put16(a.fields, 40, 0);
        put16(a.fields, 18, (a.i16(18) & ~0x807) | 6);
        Game g(r, 2.5f, -32 + 4.33f);
        g.run(blocked);
        check(g.combat.shots().empty(), "it holds its fire");
        g.player.place(25, -32, 0, g.world);
        int wait = 0;
        for (; wait < 100 && g.combat.shots().empty(); ++wait) g.step();
        longest = std::max(longest, wait);
    }
    // Its delay is 150 ticks: at most 405 ticks, 51 steps.
    check(longest > 10 && longest <= 52, "the longest wait: " + std::to_string(longest) + " steps");
}

// Program (FireEnemyWeapon 0x44d960): the types 4, 5, 6 and 20 leave before the sector check. The gun of act44 with
// one of them fires at a walker 90 degrees off its nose, which sector flags 6 would hold back.
RE_TEST_DATA(enemy_shell_knows_no_fire_sector) {
    const Records m2c(game_dir);
    for (const int type : {4, 5, 6, 20}) {
        Range r;
        check(m2c.range(44, r), "act44 is in M2C");
        fcop::Actor& a = r.scene.actors.back();
        put16(a.fields, 40, 0);
        put16(a.fields, 18, (a.i16(18) & ~0x807) | 6);
        for (fcop::Actor& w : r.scene.actors)
            if (w.kind == 98) w.fields[1] = static_cast<std::uint8_t>(type);
        Game g(r, 0, -27);
        int steps = 0;
        for (; steps < 200 && g.combat.shots().empty(); ++steps) g.step();
        check(!g.combat.shots().empty(), "type " + std::to_string(type) + " flies");
    }
}

// Program (FireEnemyWeapon 0x44d960): only the types 1 to 3, 7, 15, 16, 18, 19 and 21 are held back by a wall. The
// others are let go and end at it on their own: act44 with every type in turn, a wall between it and the walker.
RE_TEST_DATA(enemy_wall_holds_back_only_the_checked_types) {
    const Records m2c(game_dir);
    for (int type = 1; type <= 21; ++type) {
        Range r;
        check(m2c.range(44, r), "act44 is in M2C");
        for (fcop::Actor& w : r.scene.actors)
            if (w.kind == 98) w.fields[1] = static_cast<std::uint8_t>(type);
        fcop::GroundFace wall;
        wall.corners = 4;
        wall.plane = 1;
        wall.v[0] = {23, 0, -40};
        wall.v[1] = {23, 0, -24};
        wall.v[2] = {23, 100, -24};
        wall.v[3] = {23, 100, -40};
        r.terrain.ground.push_back(wall);
        Game g(r, 7);
        bool fired = false;
        for (int i = 0; i < 300; ++i) {
            g.step();
            if (!g.combat.take_fired().empty()) fired = true;
        }
        const bool checked =
            type <= 3 || type == 7 || type == 15 || type == 16 || type == 18 || type == 19 || type == 21;
        check(fired != checked, "type " + std::to_string(type) + (checked ? " waits at the wall" : " is let go"));
        check(g.lost() == 0, "type " + std::to_string(type) + " hurts nobody behind the wall");
    }
}

// Program (FireEnemyWeapon 0x44d960, LaunchProjectileSpread 0x44d7c0): a type 8 gun of an actor on the move is let go
// whatever its sector says, and its grenade leaves with the actor's way instead of towards the target. Standing, it
// keeps its sector. act31 of M2C drives east, the walker stands north of it, behind the sectors 2 and 4.
RE_TEST_DATA(enemy_moving_type_8_knows_no_sector) {
    const Records m2c(game_dir);
    const auto shot = [&](bool drives) {
        Range r;
        check(m2c.range(31, r), "act31 is in M2C");
        fcop::Actor& a = r.scene.actors.back();
        put16(a.fields, 18, (a.i16(18) & ~0x807) | 7);
        put16(a.fields, 32, 0);
        put16(a.fields, 34, drives ? 300 : 0);  // its cruise speed
        a.east = 20;
        a.south = 32;
        for (fcop::Actor& w : r.scene.actors)
            if (w.kind == 98) w.fields[1] = 8;
        std::vector<fcop::PathNode> net(2);
        net[0].at = {20, 0, -32};
        net[1].at = {60, 0, -32};
        net[0].link[0] = 1;
        for (const fcop::ActorSlot& slot : a.slots)
            if (slot.type == "Cnet") r.scene.paths[slot.number] = net;
        Game g(r, 0, -27);
        for (int i = 0; i < 200 && g.combat.shots().empty(); ++i) g.step();
        return g.combat.shots().empty() ? fcop::Vec3{} : g.combat.shots().front().way;
    };
    const fcop::Vec3 moving = shot(true), standing = shot(false);
    check(moving.x > 0.1f && std::abs(moving.z) < 0.1f, "it leaves the way the shooter drives");
    check(standing.x == 0 && standing.z == 0, "standing it is held back");
}

// Program (UpdateSwingingShooter 0x41d510): marker 2 of the firing animation lets the shot go through
// FireEnemyWeapon, sector included. act202 without flag 4, so it does not turn: the walker leaves its sector while the
// animation runs.
RE_TEST_DATA(enemy_popup_shot_keeps_its_fire_sector) {
    const Records m2c(game_dir);
    const fcop::Resource* cobj = fcop::find_resource(m2c.file.resources, "Cobj", 44);
    check(cobj != nullptr, "Cobj44 is in M2C");
    if (!cobj) return;
    const fcop::Model model = fcop::parse_model(cobj->data);
    // Whether the shot of the first firing animation leaves, the walker having moved to degrees off the nose.
    const auto fires = [&](float degrees) {
        Range r;
        check(m2c.range(202, r), "act202 is in M2C");
        r.scene.models[1] = model;
        fcop::Actor& a = r.scene.actors.back();
        put16(a.fields, 32, 0x40);
        Game g(r, 5);
        const fcop::Enemy* e = g.enemies.find(202);
        if (!e || !e->popup.on) return false;
        for (int i = 0; i < 400 && e->popup.playing != e->popup.fire; ++i) g.step();
        check(e->popup.playing == e->popup.fire && g.combat.shots().empty(), "the firing animation starts");
        const float off = degrees * 3.14159265f / 180;
        g.player.place(20 + 5 * std::cos(off), -32 + 5 * std::sin(off), 0, g.world);
        for (int i = 0; i < 100 && e->popup.playing == e->popup.fire; ++i) {
            g.step();
            if (!g.combat.shots().empty()) return true;
        }
        return false;
    };
    check(fires(10), "inside the sector the shot leaves");
    check(!fires(60), "outside it does not");
}

// The same cosine takes the height along: it is that of the 3D way to the target (FireEnemyWeapon 0x44d960). A turret
// whose field 44 has 2 pitches its nose after the target, up to 45 degrees (UpdateTurretActor 0x41c3e0). The walker
// stands 5 cells ahead of act44, high above it. Flag 4 holds the shot back beyond 22.5 degrees off the nose.
RE_TEST_DATA(enemy_fire_sector_takes_the_height_along) {
    const Records m2c(game_dir);
    const auto fires = [&](int sector, int turret, float degrees) {
        Range r;
        check(m2c.range(44, r), "act44 is in M2C");
        fcop::Actor& a = r.scene.actors.back();
        put16(a.fields, 18, (a.i16(18) & ~0x807) | sector);
        put16(a.fields, 40, 500);  // it can turn: act44 itself stands fixed
        put16(a.fields, 44, turret);
        a.fields[33] = 1;
        Game g(r, 5);
        // The muzzle is at the middle of the box, 0.5 up, the walker is aimed at its middle, 189/512 over its feet.
        const float height = 5 * std::tan(degrees * 3.14159265f / 180) + 0.5f - 189 / 512.0f;
        for (int i = 0; i < 200; ++i) {
            g.player.y = height;
            g.enemies.step(g.scene_, g.combat, g.player, g.world);
            if (!g.combat.shots().empty()) return true;
            g.combat.step(0, g.player, g.world);
        }
        return g.lost() > 0;
    };
    check(fires(4, 4, 21) && !fires(4, 4, 24), "the sector ends at 22.5 degrees upwards too");
    check(!fires(1, 4, 21) && fires(1, 4, 24), "above the sector ahead it is no longer ahead");
    check(fires(4, 6, 40), "a turret that tilts aims up");
    check(fires(4, 6, 65) && !fires(4, 6, 70), "up to 45 degrees");
}

// The nose of a vehicle goes with its path (program 0x424bc0), unless the path flag 0x100 keeps it level. act31 of M2C
// stands on a piece that climbs 35 degrees to the east, towards the walker above it.
RE_TEST_DATA(enemy_vehicle_fires_along_its_climbing_path) {
    const Records m2c(game_dir);
    const auto fires = [&](int path_flags) {
        Range r;
        check(m2c.range(31, r), "act31 is in M2C");
        fcop::Actor& a = r.scene.actors.back();
        put16(a.fields, 18, (a.i16(18) & ~0x807) | 4);
        put16(a.fields, 32, path_flags);
        put16(a.fields, 34, 0);  // it does not drive
        a.east = 20;             // at the first node
        a.south = 32;
        std::vector<fcop::PathNode> net(2);
        net[0].at = {20, 0, -32};
        net[1].at = {30, 7, -32};
        net[0].link[0] = 1;
        for (const fcop::ActorSlot& slot : a.slots)
            if (slot.type == "Cnet") r.scene.paths[slot.number] = net;
        Game g(r, 5);
        for (int i = 0; i < 200; ++i) {
            g.player.y = 3.63f;  // 35 degrees over the middle of the vehicle
            g.enemies.step(g.scene_, g.combat, g.player, g.world);
            if (!g.combat.shots().empty()) return true;
            g.combat.step(0, g.player, g.world);
        }
        return g.lost() > 0;
    };
    check(fires(0), "it fires up its path");
    check(!fires(0x100), "level it does not");
}

RE_TEST(enemy_vehicle_model_follows_its_path_pitch) {
    const auto placed = [](int path_flags) {
        Range r;
        auto& floor = r.terrain.ground.front();
        for (auto& corner : floor.v) corner.y = (corner.x + corner.z + 12) / 4;
        auto a = living(2, 5, 0x2000, 100, 0, 0);
        a.east = 20;
        a.south = 32;
        a.slots.push_back({"Cnet", 1});
        put16(a.fields, 32, path_flags);
        auto& net = r.scene.paths[1];
        net.resize(2);
        net[0].at = {20, 0, -32};
        net[1].at = {30, 7, -32};
        net[0].link[0] = 1;
        r.add(a);
        if (path_flags & 0x300) {
            // Scene loading can leave a tilt in home. A new pose must replace it about the same origin.
            fcop::Transform lean;
            lean.m[0][0] = lean.m[1][1] = 0.8f;
            lean.m[1][0] = -(lean.m[0][1] = 0.6f);
            r.scene.instances.back().place = fcop::combine(lean, r.scene.instances.back().place);
            r.scene.instances.back().place.t = net[0].at;
        }
        Game g(r, 5);
        for (int step = 0; step < 32; ++step) g.enemies.step(r.scene, g.combat, g.player, g.world);
        g.enemies.pose(r.scene);
        const auto& place = r.scene.instances.back().place;
        const auto centre = fcop::apply(place, {0, 0.5f, 0});
        const auto middle = g.combat.body(a.number)->middle();
        check(std::abs(centre.x - middle.x) < 0.001f && std::abs(centre.y - middle.y) < 0.001f &&
                  std::abs(centre.z - middle.z) < 0.001f,
              "the model and target centre use the same pose");
        return place;
    };
    check(placed(0).m[1][2] > 0.5f, "the vehicle nose pitches up along its climbing path");
    for (const int flags : {0x100, 0x300}) {
        const auto t = placed(flags);
        check(t.m[1][1] > 0.999f && std::abs(t.m[1][2]) < 0.001f, "flag 0x100 keeps the vehicle level");
    }
    const auto t = placed(0x200);
    check(std::abs(t.m[0][1] + 0.236f) < 0.001f && std::abs(t.m[2][1] + 0.236f) < 0.001f && t.m[1][2] > 0.2f &&
              t.m[1][2] < 0.3f,
          "flag 0x200 follows the terrain's pitch and roll, replacing the load tilt");
}

// Class 8, gun turret with weapon 8: two shots 3 apart (56 ticks), then the reload of 32 (601) and 3 again.
RE_TEST_DATA(enemy_gun_turret) {
    behaves(Records(game_dir), {38, 8, 50, 12, 100, 7, 89});
}

// Gives the actor added last its own gun model in place of the box.
fcop::Model own_gun(const Records& m2c, Range& r) {
    const std::uint32_t number = static_cast<std::uint32_t>(r.scene.actors.back().slots.at(0).number);
    const fcop::Resource* cobj = fcop::find_resource(m2c.file.resources, "Cobj", number);
    check(cobj != nullptr, "the gun model is in M2C");
    if (!cobj) return {};
    const fcop::Model model = fcop::parse_model(cobj->data);
    r.scene.models.emplace(number, model);
    r.scene.instances.back().model = number;
    return model;
}

// Program (FireEnemyWeapon 0x44d960): a shot leaves point 0 of the gun's model as it stands, and its muzzle ring
// shows there. Turret 90 of mission 1 with its own gun model.
RE_TEST_DATA(enemy_shot_starts_at_the_gun) {
    const Records m2c(game_dir);
    Range r;
    check(m2c.range(90, r), "act90 is in M2C");
    const fcop::Model model = own_gun(m2c, r);
    Game g(r, 5);
    for (int i = 0; i < 600 && g.combat.shots().empty(); ++i) g.run(1);
    check(!g.combat.shots().empty(), "the turret fires");
    if (g.combat.shots().empty()) return;
    const fcop::Shot shot = g.combat.shots().front();
    const fcop::Vec3 point = fcop::mount(model, 0, 0);
    const float x = shot.start.x - 20, z = shot.start.z + 32;
    check(std::abs(shot.start.y - point.y) < 0.01f && std::abs(std::hypot(x, z) - std::hypot(point.x, point.z)) < 0.01f,
          "the shot starts at point 0 of the gun: " + std::to_string(std::hypot(x, z)) + " out, " +
              std::to_string(shot.start.y) + " up");
    check(std::hypot(x, z) > 0.2f && x > 0, "out at the barrel, towards the walker");
    for (const fcop::EffectEvent& e : g.combat.take_events()) {
        if (e.shot != shot.id) continue;
        check(e.at.x == shot.start.x && e.at.y == shot.start.y && e.at.z == shot.start.z, "the ring is there too");
        return;
    }
    check(false, "the shot has its muzzle effect");
}

// Program (UpdateEnemyWeapons 0x44e5e0): a blocked gun loads again on its other point. Turret 217 of mission 1 next to
// the walker, held from turning: from one of its two points the walker is outside the fire sector.
RE_TEST_DATA(enemy_turret_close_by_fires_on) {
    const Records m2c(game_dir);
    Range r;
    check(m2c.range(217, r), "act217 is in M2C");
    put16(r.scene.actors.back().fields, 40, 0);
    own_gun(m2c, r);
    Game g(r, 2, -31);
    const std::size_t hits = g.hits(1200).size();
    check(hits >= 3, "it fires on: " + std::to_string(hits) + " hits");
}

namespace {

// Mission 1 with its own scene and terrain, the walker standing somewhere.
struct Park {
    Records m2c;
    fcop::TileShapes shapes{};
    fcop::Terrain terrain;
    fcop::Scene scene;
    fcop::Enemies enemies;
    fcop::World world;
    fcop::Combat combat;
    fcop::Player player;

    Park(const std::string& game_dir, float x, float z)
        : m2c(game_dir),
          shapes(shapes_of(game_dir)),
          terrain(fcop::build_terrain(m2c.file, shapes)),
          scene(fcop::build_scene(m2c.file, terrain)),
          enemies(scene),
          world(terrain, scene),
          combat(scene) {
        player.place(x, z, 0, world);
    }
    static fcop::TileShapes shapes_of(const std::string& game_dir) {
        fcop::TileShapes out{};
        fcop::load_tile_shapes(fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\FCopLAPD.exe", out);
        return out;
    }
    void run(int steps) {
        for (int i = 0; i < steps; ++i) enemies.step(scene, combat, player, world);
    }
    // Where the actor of this number, or a spawner's copy of it, is aimed at.
    std::optional<fcop::Vec3> middle(std::uint32_t number) const {
        for (const fcop::Enemy& e : enemies.all())
            if ((e.actor & 0xFFFF) == number) return combat.body(e.actor)->middle();
        return std::nullopt;
    }
};

void check_middle(const std::optional<fcop::Vec3>& at, const fcop::Vec3& original, float within, const char* what) {
    check(at.has_value(), std::string(what) + " is there");
    if (!at) return;
    check(std::hypot(at->x - original.x, at->y - original.y, at->z - original.z) < within,
          std::string(what) + " is aimed at " + std::to_string(at->x) + " " + std::to_string(at->y) + " " +
              std::to_string(at->z));
}

}  // namespace

// Running original, mission 1, the walker at (106.341, -127.441) looking west: its lock on turret 75 is the gun, an
// actor of its own, and a shot homes on that one's middle (actor+0x5c), not on the middle of base and gun.
RE_TEST_DATA(a_turret_is_aimed_at_the_middle_of_its_gun) {
    Park park(game_dir, 106.341f, -127.441f);
    park.run(1);
    check_middle(park.middle(75), {100.566f, 0.055f, -127.64f}, 0.025f, "turret 75");
}

// Running original, mission 1 (step "middle" of tools/oracle): the gun of path turret 310 has bit 6 of field 56 and is
// the actor locked on, seen from the south, the north and the west.
RE_TEST_DATA(a_path_turret_is_aimed_at_the_middle_of_its_gun) {
    const struct {
        float x = 0, z = 0;
        fcop::Vec3 middle;
    } seen_from[] = {{82.469f, -138.473f, {82.469f, -1.1481f, -133.5581f}},
                     {82.469f, -128.464f, {82.469f, -1.1481f, -133.3784f}},
                     {77.464f, -133.468f, {82.3789f, -1.1481f, -133.4683f}}};
    const bool whole_group = false;
    for (const auto& seen : seen_from) {
        Park park(game_dir, seen.x, seen.z);
        park.enemies.spawn_now(310, whole_group);
        park.run(200);
        check_middle(park.middle(310), seen.middle, 0.01f, "path turret 310");
    }
}

// The same for path turrets without that bit: the lock is on the vehicle, by the middle of its own model alone, however
// the gun turns. 349 faces north; 403 leaves its node east or west.
RE_TEST_DATA(a_path_turret_with_a_bare_gun_is_aimed_at_the_middle_of_its_vehicle) {
    Park north(game_dir, 110.734f, -88.7f);
    north.run(60);
    check_middle(north.middle(349), {110.7344f, 0.2910f, -83.6625f}, 0.01f, "path turret 349");

    Park park(game_dir, 92.891f, -126.5f);
    park.run(60);
    std::optional<fcop::Vec3> at = park.middle(403);
    if (at) at->x = 92.8906f + std::abs(at->x - 92.8906f);
    check_middle(at, {92.9468f, -1.2090f, -121.5625f}, 0.01f, "path turret 403");
}

// Class 20, carrier with a mounted gun, weapon 2.
RE_TEST_DATA(enemy_carrier) {
    behaves(Records(game_dir), {112, 20, 30, 8, 100, 94, 188});
}

// Class 26, walker with weapon 1: two shots 16 apart (300 ticks), then the reload of 32 and 16 again.
RE_TEST_DATA(enemy_walker) {
    behaves(Records(game_dir), {182, 26, 3, 8, 5, 38, 150});
}

// Class 27, pop-up shooter act202 with its model Cobj44 (slot 0), weapon 4. From M2C: fields 50 to 53 are 0, 1, 2, 3,
// the tracks of the model for hidden, coming out, hiding and out. Tracks 1 and 2 run 8 frames of 30 ticks: 30 steps.
// Fields 46 and 48 are 32 and 24: * 4096 / 218 = 601 and 450 ticks. Flags (field 32) are 0x44 without 0x20, so after
// the first wait each may be up to half as long again. Reach 12 cells.
RE_TEST_DATA(enemy_popup_shooter) {
    const Records m2c(game_dir);
    const fcop::Resource* cobj = fcop::find_resource(m2c.file.resources, "Cobj", 44);
    check(cobj != nullptr, "Cobj44 is in M2C");
    if (!cobj) return;
    const fcop::Model model = fcop::parse_model(cobj->data);

    Range beyond, within;
    check(m2c.range(202, beyond) && m2c.range(202, within), "act202 is in M2C");
    beyond.scene.models[1] = within.scene.models[1] = model;
    Game blind(beyond, 12.2f);
    blind.run(400);
    check(blind.combat.shots().empty() && blind.enemies.find(202)->popup.state == fcop::Hide::Down,
          "it stays hidden beyond its reach");

    Game g(within, 5);
    const fcop::Enemy* e = g.enemies.find(202);
    check(e && e->popup.on && !e->weapons.empty() && g.combat.body(202)->vitals.hit_points == 30,
          "a pop-up with a gun and 30 hit points");
    if (!e || !e->popup.on) return;
    const auto track = [&] { return within.scene.instances.at(0).track; };
    // Steps until it is in another state, and whether the player lost anything on the way.
    const auto next = [&](int& steps) {
        const fcop::Hide from = e->popup.state;
        const int before = g.lost();
        for (steps = 0; e->popup.state == from && steps < 400; ++steps) g.step();
        return g.lost() > before;
    };
    int steps = 0;
    check(track() == 0, "hidden shows track 0");
    check(!next(steps) && steps == 76 && e->popup.state == fcop::Hide::Rising && track() == 1,
          "out after 601 ticks: " + std::to_string(steps));
    check(!next(steps) && steps == 30 && e->popup.state == fcop::Hide::Up && track() == 4,
          "up after its 8 frames, at once firing (track 4): " + std::to_string(steps));
    const bool hit = next(steps);
    check(hit, "it shoots while it is out");
    check(steps >= 57 && steps <= 85 && e->popup.state == fcop::Hide::Ducking && track() == 2,
          "stays out 450 to 674 ticks: " + std::to_string(steps));
    next(steps);
    check(steps == 30 && e->popup.state == fcop::Hide::Down && track() == 0, "hides again: " + std::to_string(steps));
    g.run(40);  // what is still on its way arrives
    check(!next(steps), "nothing from hiding");
    check(steps + 40 >= 76 && steps + 40 <= 113, "hidden 601 to 900 ticks: " + std::to_string(steps + 40));
}

// The same actor with the offset the shooters of LAX1 have: up (field 42) 450 / 512 = 0.88 cells at field 44 = 614,
// 614 * 16 / 300 = 32 units of 1/8192 cell a tick: 225 ticks, 29 steps. Flag 2 as in M4A1: no hit while hidden.
RE_TEST_DATA(enemy_popup_shooter_that_moves_out) {
    const Records m2c(game_dir);
    Range r;
    check(m2c.range(202, r), "act202");
    fcop::Actor& a = r.scene.actors.back();
    put16(a.fields, 32, 0x46);
    put16(a.fields, 42, 450);
    put16(a.fields, 44, 614);
    Game g(r, 5);
    const fcop::Enemy* e = g.enemies.find(202);
    check(e && e->popup.on, "a pop-up");
    if (!e) return;
    const float low = g.combat.body(202)->centre().y;
    g.run(1);
    check((g.combat.body(202)->vitals.flags & 0x81) == 0x81, "no hit and no target while hidden");
    for (int i = 0; i < 400 && e->popup.state != fcop::Hide::Rising; ++i) g.step();
    int steps = 0;
    for (; e->popup.state == fcop::Hide::Rising; ++steps) g.step();
    g.enemies.pose(r.scene);
    check(steps == 29, "29 steps to come out: " + std::to_string(steps));
    check(std::abs(g.combat.body(202)->centre().y - low - 450 / 512.0f) < 0.01f &&
              std::abs(r.scene.instances.at(0).place.t.y - 450 / 512.0f) < 0.01f,
          "up by 0.88 cells, body and model");
    check((g.combat.body(202)->vitals.flags & 0x81) == 0, "can be hit once out");
}

// A shooter of M2C with its own model, the player in front of it. Its flags (field 32) can be changed.
struct PopUpScene {
    Range r;
    std::unique_ptr<Game> g;
    const fcop::Enemy* e = nullptr;

    PopUpScene(const Records& m2c, std::uint32_t actor, std::uint32_t model, int flags) {
        const fcop::Resource* cobj = fcop::find_resource(m2c.file.resources, "Cobj", model);
        check(cobj && m2c.range(actor, r), "act" + std::to_string(actor) + " and its model are in M2C");
        if (!cobj) return;
        r.scene.models[1] = fcop::parse_model(cobj->data);
        put16(r.scene.actors.back().fields, 32, flags);
        g = std::make_unique<Game>(r, 5.0f);
        e = g->enemies.find(actor);
        check(e && e->popup.on, "a pop-up");
    }
    // Steps until it is in this state, at most 2000.
    int until(fcop::Hide state) {
        int steps = 0;
        for (; e->popup.state != state && steps < 2000; ++steps) g->step();
        return steps;
    }
};

// Field 32, flag 1 (as act101 of M3B): only a script moves it. Message 85 brings it out (value) or hides it (0),
// message 86 sets the speed of the resting animations in sixteenths (program, 0x41dc80).
RE_TEST_DATA(enemy_popup_waits_for_its_script) {
    const Records m2c(game_dir);
    PopUpScene s(m2c, 202, 44, 0x45);
    if (!s.e) return;
    s.g->run(400);
    check(s.e->popup.state == fcop::Hide::Down && s.g->combat.shots().empty(), "hidden for good");
    check(s.g->enemies.order(202, 85, 1), "it hears message 85");
    s.until(fcop::Hide::Up);
    s.g->run(400);
    check(s.e->popup.state == fcop::Hide::Up, "out until told otherwise");
    s.g->enemies.order(202, 85, 0);
    check(s.e->popup.state == fcop::Hide::Ducking, "hides on 0");
    s.until(fcop::Hide::Down);
    s.g->run(400);
    check(s.e->popup.state == fcop::Hide::Down, "and stays");

    const auto ran = [&] {
        const int before = s.e->popup.elapsed;
        s.g->run(1);
        return s.e->popup.elapsed - before;
    };
    check(ran() == 8, "8 ticks a step");
    s.g->enemies.order(202, 86, 64);
    check(ran() == 32, "64 sixteenths: four times as fast");
    s.g->enemies.order(202, 86, 0);
    check(ran() == 8, "0 is the normal speed");
}

// Flag 0x10 (act338 of M4A1): while out it turns 8 of 4096 a tick, without end (program).
RE_TEST_DATA(enemy_popup_turns_around) {
    const Records m2c(game_dir);
    PopUpScene s(m2c, 202, 44, 0x10);
    if (!s.e) return;
    s.until(fcop::Hide::Up);
    const float from = s.e->aim;
    s.g->run(16);
    const float turned = std::remainder(s.e->aim - from, 6.2831853f);
    // 16 steps of 8 ticks are 1024 of 4096: a quarter turn.
    check(std::abs(turned - 1.5707963f) < 0.01f, "a quarter turn in 128 ticks: " + std::to_string(turned));
}

// Flag 0x40 (the shooters of M2C): the sound of the actor (byte 13 of its class part) only while it moves.
RE_TEST_DATA(enemy_popup_sounds_while_it_moves) {
    const Records m2c(game_dir);
    for (const int flags : {0x44, 0x04}) {
        PopUpScene s(m2c, 202, 44, flags);
        if (!s.e) return;
        check(s.r.scene.actors.back().u8(13) == 72, "its sound is 72");
        std::vector<fcop::Hide> heard;
        for (int i = 0; i < 400; ++i) {
            s.g->step();
            for (const fcop::EffectEvent& event : s.g->combat.take_events())
                if (event.sound == 72) heard.push_back(s.e->popup.state);
        }
        const std::vector<fcop::Hide> moving = {fcop::Hide::Rising, fcop::Hide::Ducking};
        check(
            flags & 0x40 ? heard.size() >= 2 && std::equal(moving.begin(), moving.end(), heard.begin()) : heard.empty(),
            "heard " + std::to_string(heard.size()) + " times");
    }
}

// Flag 0x80 (the shooters of M3B): it comes out only when the hidden animation stands at its last frame. The hidden
// track of this test runs over the eight frames of Cobj44, 300 ticks each.
RE_TEST_DATA(enemy_popup_leaves_at_the_end_of_its_animation) {
    const Records m2c(game_dir);
    PopUpScene s(m2c, 202, 44, 0x84);
    if (!s.e) return;
    fcop::Track& hidden = s.r.scene.models[1].tracks[0];
    hidden.from = 0;
    hidden.to = 7;
    hidden.frame_time = 300;
    // The wait of 601 ticks ends in frame 2, frame 7 comes after 2100 ticks.
    const int steps = s.until(fcop::Hide::Rising);
    check(steps >= 2100 / 8 && steps <= 2400 / 8, "out at frame 7: " + std::to_string(steps));
}

// The shot comes with the animation of field 54: marker 1 of the track it shows while out starts it, marker 2 of the
// firing track lets the shot go. Soldier act193 with Cobj23: the firing track 22 runs frames 136 to 150, 30 ticks
// each, marker 2 at frame 142.
RE_TEST_DATA(enemy_popup_fires_with_its_animation) {
    const Records m2c(game_dir);
    PopUpScene s(m2c, 193, 23, 0x04);
    if (!s.e) return;
    s.until(fcop::Hide::Up);
    int steps = 0;
    while (s.e->popup.playing != 22 && steps < 100) s.g->step(), ++steps;
    check(s.e->popup.playing == 22 && s.g->combat.shots().empty(), "the firing animation starts, nothing flies yet");
    for (steps = 0; s.g->combat.shots().empty() && s.g->lost() == 0 && steps < 100; ++steps) s.g->step();
    check(steps >= 21 && steps <= 24, "the shot leaves at frame 142, 180 ticks later: " + std::to_string(steps));
}

// A vehicle of the path turret kind (class 20, its box stands in the way like a standing one) on a straight path from
// x 20 to 40: field 34 = 546 gives ((546 * 256) / 300 >> 4) = 29 units a tick, 1.06 cells a second. The walker heads
// west (2048 of 4096).
fcop::Actor driver(Range& r, int kind, std::uint32_t flags) {
    fcop::Actor a = living(10, kind, flags, 1000, 0, 0);
    a.slots = {{"Cobj", 1}, {"Cnet", 7}};
    a.east = 20;
    a.south = 32;
    put16(a.fields, 34, 546);
    put16(a.fields, 38, 4096);
    put16(a.fields, 40, 819);
    put16(a.fields, 42, 8192);
    fcop::PathNode from, to;
    from.at = {20, 0, -32};
    to.at = {40, 0, -32};
    from.link[0] = 1;
    to.link[0] = 0;
    r.scene.paths[7] = {from, to};
    return a;
}

RE_TEST(what_drives_stops_the_walker) {
    Range r;
    r.add(driver(r, 20, 0x81040));
    Game g(r, 30);
    g.run(375);  // ten seconds: at x 30.6
    const fcop::Enemy* e = g.enemies.find(10);
    check(e && std::abs(e->at.x - 30.6f) < 0.3f, "on its way");
    if (!e) return;

    // Where it started nothing stands any more.
    g.player.place(22, -32, 2048, g.world);
    g.held = fcop::kForward;
    g.run(60);
    check(g.player.x < 19, "walks over where it was: " + std::to_string(g.player.x));

    // Into where it is now: from 4 cells ahead, towards each other.
    g.player.place(e->at.x + 4, -32, 2048, g.world);
    float closest = 100;
    for (int i = 0; i < 150; ++i) {
        g.step();
        closest = std::min(closest, std::hypot(g.player.x - e->at.x, g.player.z - e->at.z));  // it may go around
    }
    // It drives on while he is thrown back, so the two overlap more than at a body that stands.
    check(closest > 0.4f, "stopped by it: " + std::to_string(closest));
}

// Recorded in the original: a vehicle keeps its speed through where the walker stands. With flag 0x40 it throws the
// walker aside, without it the walker stays; both cost him the contact damage.
RE_TEST(what_drives_does_not_wait_for_the_walker) {
    for (const std::uint32_t flags : {0x81040u, 0x81000u}) {
        Range r;
        fcop::Actor a = driver(r, 20, flags);
        put16(a.fields, 6, 10);  // contact damage
        r.add(a);
        Game g(r, 5);  // standing at x 25
        g.run(400);
        const fcop::Enemy* e = g.enemies.find(10);
        check(e && std::abs(e->at.x - (20 + 400 * 8 * 29 / 8192.0f)) < 0.4f,
              "unhindered: " + std::to_string(e ? e->at.x : 0));
        const float moved = std::hypot(g.player.x - 25, g.player.z + 32);
        check((flags & 0x40) ? moved > 0.3f : moved < 0.01f, "the walker moved " + std::to_string(moved));
        check(g.lost() > 0, "hurt: " + std::to_string(g.lost()));
    }
}

// Braking behind each other, recorded in the running original (docs/kampf.md, tools/oracle). Speeds in the comments are
// the program's units a tick.
// Vehicles with a radius of half a cell on net 7, nodes 0 to 3 at x 20, 40 and 60 and the fork (40, -50) off node 1.
namespace {

constexpr std::uint32_t kInTheWay = 0x2000;

struct Road : Range {
    Road() {
        scene.models.at(1).bounds = {{{0, 0.5f, 0}, 0.5f, {0.5f, 0.5f, 0.5f}, 0.5f}};
        std::vector<fcop::PathNode> net(4);
        net[0].at = {20, 0, -32};
        net[1].at = {40, 0, -32};
        net[2].at = {60, 0, -32};
        net[3].at = {40, 0, -50};
        const int links[4][3] = {{1, -1, -1}, {0, 2, 3}, {1, -1, -1}, {1, -1, -1}};
        for (int n = 0; n < 4; ++n) std::copy(links[n], links[n] + 3, net[n].link);
        scene.paths[7] = scene.paths[8] = net;
    }
    // Field 34 is the speed: 1092 is 58 units a tick, 2.12 cells a second.
    fcop::Actor& drives(std::uint32_t number, float x, int speed, int kind = 5, std::uint32_t net = 7) {
        fcop::Actor a = living(number, kind, kInTheWay, 1000, 0, 0);
        a.slots = {{"Cobj", 1}, {"Cnet", net}};
        a.east = x;
        a.south = 32;
        put16(a.fields, 34, speed);
        put16(a.fields, 38, 4096);  // as fast in turns
        put16(a.fields, 40, 819);
        put16(a.fields, 42, 8192);
        add(a, x);
        return scene.actors.back();
    }
    void stands(std::uint32_t number, float x, float z, std::uint32_t flags = kInTheWay) {
        add(living(number, 11, flags, 10, 0, 0), x, z);
    }
};

float speed(int field) {
    return static_cast<float>(((field * 256 / 300) >> 4) * 300) / 8192;
}

bool about(float a, float b) {
    return std::abs(a - b) < 0.01f;
}

// A speed in cells a second as the program's units a tick.
float units(float speed) {
    return speed * 8192 / 300;
}

const fcop::Enemy& of(const Game& g, std::uint32_t number) {
    return *g.enemies.find(number);
}

// How slow the one number 10 gets on its way from x 20 past somebody, and where it is in the end.
struct Drive {
    float slowest = 100, x = 0;
};
Drive drive(Road& r, int steps = 300) {
    Game g(r, 30);
    g.run(2);
    Drive d;
    for (int i = 0; i < steps; ++i) {
        g.step();
        d.slowest = std::min(d.slowest, of(g, 10).speed);
    }
    d.x = of(g, 10).at.x;
    return d;
}

}  // namespace

// Program (ChooseNextPathNode 0x440f70): where the record's mode (byte 50) and value (field 48) point, the path
// follower sets off and looks. From node 1 the ways lead west (node 0), east (2) and south (3). The walker is within
// the range of 32 cells (field 46).
RE_TEST(a_path_follower_sets_off_the_way_its_mode_says) {
    const auto sets_off = [](int mode, int value, float walker_x, int node, float heading) {
        Road r;
        fcop::Actor& a = r.drives(10, 40, 1092);
        put16(a.fields, 46, 16384);
        put16(a.fields, 48, value);
        a.fields[50] = static_cast<std::uint8_t>(mode);
        Game g(r, walker_x - 20);
        g.step();
        check(of(g, 10).to == node && std::abs(of(g, 10).heading - heading) < 0.01f,
              "mode " + std::to_string(mode) + " value " + std::to_string(value) + " walker " +
                  std::to_string(walker_x) + ": node " + std::to_string(of(g, 10).to));
    };
    constexpr float kSouth = 2 * kEast;
    sets_off(6, 0, 30, 0, -kEast);
    sets_off(6, 2, 30, 2, kEast);
    sets_off(6, 3, 30, 3, kSouth);
    sets_off(1, 1, 58, 2, kEast);
    sets_off(1, 1, 22, 0, -kEast);
    sets_off(9, 1, 58, 0, -kEast);
}

// The same rule at every junction, chosen as soon as the vehicle is on its way there. It comes from node 0, from node 1
// the ways lead east (node 2) and south (3). A script's message replaces mode and value until the way is chosen.
RE_TEST(a_path_follower_turns_at_a_junction_the_way_its_mode_says) {
    const auto turns = [](int mode, int value, float walker_x, float walker_z, int message, int node) {
        Road r;
        fcop::Actor& a = r.drives(10, 20, 1092);
        put16(a.fields, 46, 16384);
        put16(a.fields, 48, value);
        a.fields[50] = static_cast<std::uint8_t>(mode);
        Game g(r, 0);
        g.player.x = walker_x;
        g.player.z = walker_z;
        if (message) check(g.enemies.order(10, message, node == 2 ? 2 : 3), "it hears the message");
        g.step();
        const std::string who = "mode " + std::to_string(mode) + " message " + std::to_string(message) + ": ";
        check(of(g, 10).to == 1 && of(g, 10).next == node, who + "next " + std::to_string(of(g, 10).next));
        g.enemies.order(10, 7, node == 2 ? 3 : 2);
        for (int i = 0; i < 600 && of(g, 10).to == 1; ++i) g.step();
        check(of(g, 10).to == node, who + "a later message comes too late: " + std::to_string(of(g, 10).to));
    };
    turns(1, 1, 45, -30, 0, 2);
    turns(1, 1, 38, -45, 0, 3);
    turns(9, 1, 45, -30, 0, 3);
    turns(6, 2, 38, -45, 0, 2);
    turns(6, 3, 45, -30, 0, 3);
    turns(1, 1, 38, -45, 7, 2);
    turns(0, 0, 45, -30, 7, 3);
}

// The walker 18 cells behind the junction and 38 from the vehicle is out of the range of 32: any way then.
RE_TEST(the_range_of_a_path_follower_counts_from_where_it_is) {
    for (const int range : {32, 40}) {
        Road r;
        for (std::uint32_t n = 10; n < 26; ++n) {
            fcop::Actor& a = r.drives(n, 20, 1092);
            put16(a.fields, 46, range * 512);
            put16(a.fields, 48, 1);
            a.fields[50] = 1;
        }
        Game g(r, 38);
        g.step();
        int south = 0;
        for (std::uint32_t n = 10; n < 26; ++n) south += of(g, n).next == 3;
        check(range == 40 ? south == 0 : south > 0, std::to_string(range) + ": south " + std::to_string(south));
    }
}

// Recorded in the running original (mission 1, soldier 618): at the end of a way one that may not turn back (path flag
// 1) stops, and a script that lets it go has it look again.
RE_TEST(a_path_follower_turns_back_only_with_its_flag) {
    for (const int flag : {0, 1}) {
        Road r;
        fcop::Actor& a = r.drives(10, 40, 1092);
        put16(a.fields, 32, flag);
        put16(a.fields, 48, 2);
        a.fields[50] = 6;
        Game g(r, 5);
        g.run(400);
        const fcop::Enemy& e = of(g, 10);
        check(flag ? !e.stopped && e.at.x < 59 : e.stopped && std::abs(e.at.x - 60) < 0.01f,
              "flag " + std::to_string(flag) + ": x " + std::to_string(e.at.x));
        if (flag) continue;
        g.enemies.order(10, 19, 1);
        g.run(10);
        check(e.stopped && std::abs(e.at.x - 60) < 0.01f, "still no way on");
    }
}

// Program (AdvancePathMover 0x4402a0): with path flag 0x8000 it does not wait there but goes from the mission.
RE_TEST(a_path_follower_with_its_flag_leaves_where_its_way_ends) {
    for (const int flag : {0, 0x8000}) {
        Road r;
        fcop::Actor& a = r.drives(10, 40, 1092);
        put16(a.fields, 32, flag);
        put16(a.fields, 48, 2);
        a.fields[50] = 6;
        Game g(r, 5);
        g.run(400);
        const std::vector<std::uint32_t> left = g.enemies.take_left();
        check(left == (flag ? std::vector<std::uint32_t>{10} : std::vector<std::uint32_t>{}),
              "flag " + std::to_string(flag) + ": " + std::to_string(left.size()) + " left");
        check(g.enemies.take_left().empty(), "only once");
    }
}

// On a round of three the node before the last one is taken only when there is no other way, however well it lies.
RE_TEST(the_node_before_the_last_is_the_last_resort) {
    for (const bool other : {false, true}) {
        Road r;
        std::vector<fcop::PathNode>& net = r.scene.paths[7];
        net[1].link[2] = -1;
        net[2].link[1] = 0;
        if (other) net[2].link[2] = 3;
        fcop::Actor& a = r.drives(10, 20, 1092);
        a.fields[50] = 6;  // to node 0
        Game g(r, 5);
        for (int i = 0; i < 800 && of(g, 10).from != 2; ++i) g.step();
        check(of(g, 10).to == (other ? 3 : 0), "node " + std::to_string(of(g, 10).to));
    }
}

// Field 40 is what it gets faster a tick, 42 what it gets slower, in the units of the speed.
RE_TEST(a_vehicle_starts_from_standing) {
    Road r;
    put16(r.drives(10, 20, 1092).fields, 40, 81);
    Game g(r, 30);
    g.step();
    check(about(of(g, 10).speed, ((69 * fcop::kStepTicks) >> 4) * 300 / 8192.0f),
          "after a step: " + std::to_string(of(g, 10).speed));
    g.run(3);
    check(about(of(g, 10).speed, speed(1092)), "then as fast as it can: " + std::to_string(of(g, 10).speed));
}

RE_TEST(a_vehicle_stops_for_what_stands_ahead) {
    Road r;
    r.drives(10, 20, 1092);
    r.stands(11, 26, -32);
    const Drive d = drive(r);
    check(d.slowest == 0, "stands: " + std::to_string(d.slowest));
    check(d.x > 23.8f && d.x < 24.2f, "the middles 2 cells apart: " + std::to_string(d.x));
}

// A car of M3A (141) with something in the cone of 60 degrees but not straight ahead: half its speed plus a quarter of
// its own, step by step, until it holds half. The program counts in whole units, the engine does not.
RE_TEST(a_vehicle_slows_with_the_recorded_speeds) {
    Road r;
    r.drives(10, 20, 2650);
    r.stands(11, 26, -33.2f);
    Game g(r, 30);
    g.run(2);
    for (int i = 0; i < 100 && units(of(g, 10).speed) > 140; ++i) g.step();
    for (const float recorded : {105.0f, 87.0f, 78.0f, 74.0f, 72.0f, 71.0f, 70.0f}) {
        check(std::abs(units(of(g, 10).speed) - recorded) < 1.8f,
              std::to_string(recorded) + ": " + std::to_string(units(of(g, 10).speed)));
        g.step();
    }
}

// The program's length is a little longer off the axes: 12 degrees beside the way is within its 16 degrees by the exact
// length and outside by its own, the vehicle only gets slower.
RE_TEST(a_vehicle_stops_only_nearly_straight_ahead) {
    Road r;
    r.drives(10, 20, 2650);
    r.stands(11, 26, -32.42f);
    const Drive d = drive(r);
    check(units(d.slowest) > 60, "never stands: " + std::to_string(units(d.slowest)));
}

RE_TEST(a_foot_soldier_only_slows_down_to_a_quarter) {
    Road r;
    r.drives(10, 20, 1092, 26);
    r.stands(11, 26, -32);
    const Drive d = drive(r);
    check(about(d.slowest, speed(1092) / 4), "a quarter: " + std::to_string(d.slowest));

    Road soldier;  // of M3A, speed 13: recorded down to 3
    soldier.drives(10, 20, 250, 26);
    soldier.stands(11, 26, -32);
    const float slow = units(drive(soldier, 2000).slowest);
    check(slow > 3 && slow < 3.5f, "from 13: " + std::to_string(slow));
}

RE_TEST(a_vehicle_does_not_stop_beside_its_way) {
    // 1.5 cells beside it: at first within 16 degrees but too far away, then outside of them.
    Road beside;
    beside.drives(10, 20, 1092);
    beside.stands(11, 26, -33.5f);
    const Drive slow = drive(beside);
    check(slow.slowest > speed(1092) * 0.49f && slow.slowest < speed(1092) * 0.6f,
          "towards half its speed: " + std::to_string(slow.slowest));
    check(slow.x > 30, "and past it: " + std::to_string(slow.x));
}

RE_TEST(who_is_no_obstacle) {
    const auto unhindered = [](Road& r, const std::string& what) {
        const Drive d = drive(r);
        check(about(d.slowest, speed(1092)), what + ": " + std::to_string(d.slowest));
    };
    Road no_flag;
    no_flag.drives(10, 20, 1092);
    no_flag.stands(11, 26, -32, 0);
    unhindered(no_flag, "without flag 0x2000");

    Road high;
    high.drives(10, 20, 1092);
    high.add(living(11, 11, kInTheWay, 10, 0, 0), 26, -32);
    high.scene.instances.back().place.t.y = 0.7f;
    unhindered(high, "0.7 cells higher");

    Road never;
    put16(never.drives(10, 20, 1092).fields, 32, 8);
    never.stands(11, 26, -32);
    unhindered(never, "path flag 8");

    Road wide;
    wide.drives(10, 20, 1092);
    wide.stands(11, 26, -35.2f);
    unhindered(wide, "more than 2 cells between them");
}

// 300 ticks after the last sight of it the vehicle drives on, not before (recorded: 38 steps).
RE_TEST(a_vehicle_waits_a_second_after_the_way_is_free) {
    Road r;
    r.drives(10, 20, 1092);
    r.stands(11, 26, -32);
    Game g(r, 30);
    g.run(200);
    check(of(g, 10).speed == 0, "stands");
    g.combat.damage(11, 1000, g.world);
    int steps = 0;
    while (of(g, 10).speed == 0 && steps < 100) {
        g.step();
        ++steps;
    }
    check(std::abs(steps - 300 / fcop::kStepTicks) <= 1, "a second: " + std::to_string(steps));
    check(about(of(g, 10).speed, speed(1092)), "at its speed again: " + std::to_string(of(g, 10).speed));
}

// Program (AdvancePathMover 0x4402a0): in a turn it keeps the part of its speed that field 38 names, of 4096, by the
// angle up to 90 degrees. It slows down as soon as it knows the way on and is as fast as before once the turn is behind
// it. Recorded in the running original: the cars of mission 2 (141, field 38 = 3072) drive 105 in their turns.
RE_TEST(a_vehicle_slows_in_a_turn_by_its_angle) {
    struct Case {
        const char* what;
        int part, flags;
        fcop::Vec3 on;  // the node after the turn at (40, -32)
        float units;
    };
    const Case cases[] = {
        {"a right angle, recorded", 3072, 0, {40, 0, -50}, 105.75f},
        {"half of it, half as much", 3072, 0, {50, 0, -42}, 123.4f},
        {"more than it counts the same", 3072, 0, {30, 0, -42}, 105.75f},
        {"straight on", 3072, 0, {60, 0, -32}, 141},
        {"only upwards", 3072, 0, {60, 5, -32}, 141},
        {"all of its speed", 4096, 0, {40, 0, -50}, 141},
        {"less than an eighth does not count", 400, 0, {40, 0, -50}, 141},
        {"path flag 2, a quarter", 3072, 2, {50, 0, -42}, 35.25f},
        {"path flag 0x800, on the spot", 3072, 0x800, {40, 0, -50}, 141},
    };
    for (const Case& c : cases) {
        Road r;
        r.scene.paths[7][3].at = c.on;
        fcop::Actor& a = r.drives(10, 20, 2650);
        put16(a.fields, 32, c.flags);
        put16(a.fields, 38, c.part);
        put16(a.fields, 48, 3);
        a.fields[50] = 6;  // to node 3
        Game g(r, 0);
        g.run(3);
        const auto drives = [&](float wanted, const char* when) {
            const float now = units(of(g, 10).speed);
            check(std::abs(now - wanted) < 0.6f, std::string(c.what) + ", " + when + ": " + std::to_string(now));
        };
        drives(c.units, "it knows the way on");
        while (of(g, 10).to == 1 && g.steps < 1000) g.step();
        drives(c.units, "past the node");
        while (of(g, 10).turning && g.steps < 1000) g.step();
        g.run(1);
        check(of(g, 10).along < 10.4f, std::string(c.what) + ": half of the way on at most");
        drives(141, "the turn behind it");
    }
}

// Two more path flags (program, StartPathSegment 0x440920): with 0x400 it goes back the way it came without a turn.
// With 0x1000 its body never turns, so that every way that leads elsewhere than at the start counts as a turn.
RE_TEST(path_flags_change_what_counts_as_a_turn) {
    const auto drives = [](int start, int goal, int flags, int to) {
        Road r;
        std::vector<fcop::PathNode>& net = r.scene.paths[7];
        net.push_back({});
        net[4].at = {40, 0, -62};
        net[4].link[0] = 3;
        net[3].link[1] = 4;
        fcop::Actor& a = r.drives(10, static_cast<float>(start), 2650);
        put16(a.fields, 32, flags);
        put16(a.fields, 38, 3072);
        put16(a.fields, 48, goal);
        a.fields[50] = 6;
        Game g(r, 0);
        while (of(g, 10).to != to && g.steps < 1000) g.step();
        while (of(g, 10).along < 9.5f && g.steps < 1000) g.step();
        return units(of(g, 10).speed);
    };
    check(std::abs(drives(40, 2, 1, 2) - 105.75f) < 0.6f, "a turn back is one of a right angle");
    check(std::abs(drives(40, 2, 1 | 0x400, 2) - 141) < 0.6f, "none with flag 0x400");
    check(std::abs(drives(20, 4, 0, 3) - 141) < 0.6f, "straight on after the turn");
    check(std::abs(drives(20, 4, 0x1000, 3) - 105.75f) < 0.6f, "still a turn with flag 0x1000");
}

// After braking in a turn it drives on with the part for a right angle, however flat the turn is.
RE_TEST(a_vehicle_that_braked_in_a_turn_drives_on_slower) {
    Road r;
    r.scene.paths[7][3].at = {50, 0, -42};
    fcop::Actor& a = r.drives(10, 20, 2650);
    put16(a.fields, 38, 3072);
    put16(a.fields, 48, 3);
    a.fields[50] = 6;
    r.stands(11, 26, -32);
    Game g(r, 30);
    g.run(100);
    check(of(g, 10).speed == 0, "stands");
    g.combat.damage(11, 1000, g.world);
    g.run(50);
    check(std::abs(units(of(g, 10).speed) - 105.75f) < 0.6f, "drives " + std::to_string(units(of(g, 10).speed)));
}

// Car 321 of mission 2 on its own way: recorded were 140 on the highway, whose bends are a degree or two, and 105
// where it turns off at a right angle.
RE_TEST_DATA(a_car_of_mission_2_drives_its_turns_with_the_recorded_speeds) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::MissionFile file = fcop::load_mission(root + L"M3A");
    Range r;
    r.scene.paths = fcop::build_scene(file, {}).paths;
    for (const fcop::Actor& a : fcop::load_actors(file).actors)
        if (a.number == 321) r.add(a, a.east, -a.south);
    Game g(r, 0);
    std::set<int> speeds;  // whole units, as the program counts
    for (int i = 0; i < 6000 && g.enemies.find(321); ++i) {
        g.step();
        speeds.insert(static_cast<int>(units(of(g, 321).speed)));
    }
    check(speeds.count(105) && speeds.count(140) && speeds.count(141), "105, 140 and 141 are among its speeds");
    check(!speeds.empty() && *speeds.begin() >= 105,
          "never slower: " + std::to_string(speeds.empty() ? 0 : *speeds.begin()));
}

// Same net, same node ahead: only who has the longer way to it brakes, to half the speed of the one in front. On
// another net who has the other one in front of it does.
RE_TEST(the_one_behind_brakes) {
    for (const std::uint32_t net : {7u, 8u}) {
        Road r;
        r.drives(10, 20, 1092);
        r.drives(11, 20, 546, 5, net);
        Game g(r, 30);
        g.enemies.order(10, 19, 0);
        g.run(130);  // the lead of the other one: 3.7 cells
        g.enemies.order(10, 19, 1);
        g.run(2);
        float front = 100, behind = 100, nearest = 100;
        for (int i = 0; i < 450; ++i) {
            g.step();
            front = std::min(front, of(g, 11).speed);
            behind = std::min(behind, of(g, 10).speed);
            nearest = std::min(nearest, of(g, 11).at.x - of(g, 10).at.x);
        }
        const std::string who = "net " + std::to_string(net) + ": ";
        check(about(front, speed(546)), who + "the one in front drives on: " + std::to_string(front));
        check(about(behind, speed(546) / 2), who + "half its speed: " + std::to_string(behind));
        check(nearest > 2.5f, who + "it never catches up: " + std::to_string(nearest));
    }
}

// Oncoming on the same net: both brake, neither stands for good.
RE_TEST(two_that_meet_brake_and_pass) {
    Road r;
    r.drives(10, 20, 1092);
    r.drives(11, 60, 1092);
    Game g(r, 30);
    // Number 11 is past node 1 when 10 sets off.
    g.enemies.order(10, 7, 2);
    g.enemies.order(11, 7, 0);
    g.enemies.order(10, 19, 0);
    g.run(400);
    g.enemies.order(10, 19, 1);
    g.run(2);
    float slowest = 100;
    int passed = 0;
    for (int i = 0; i < 1200 && !passed; ++i) {
        g.step();
        slowest = std::min({slowest, of(g, 10).speed, of(g, 11).speed});
        if (of(g, 10).at.x > of(g, 11).at.x) passed = i;
    }
    check(passed > 0, "they pass");
    check(slowest < speed(1092) * 0.6f, "slower: " + std::to_string(slowest));
}

// The walker has the flag in some missions (M1A1, M3A, M4A1, Precinct Assault) and none in others (M2C, M3B).
// Recorded: a car of M3A slows from 109 to 54 behind him, in M2C one drives into him.
RE_TEST(vehicles_brake_for_a_walker_with_the_flag) {
    for (const bool flag : {false, true}) {
        Road r;
        r.scene.actors[0] = living(1, 1, flag ? 0x82240 : 0x80240, 5000, 1, 31);
        r.scene.actors[0].slots = {{"Cobj", 1}};
        r.drives(10, 20, 1092);
        Game g(r, 6);
        g.run(flag ? 120 : 70);
        const float x = of(g, 10).at.x, fast = of(g, 10).speed;
        if (flag)
            check(fast == 0 && x > 23.8f && x < 24.2f, "waits 2 cells before the walker: " + std::to_string(x));
        else
            check(about(fast, speed(1092)), "does not brake: " + std::to_string(fast));
    }
}

RE_TEST_DATA(which_walkers_vehicles_brake_for) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const std::pair<const wchar_t*, bool> missions[] = {{L"M2C", false}, {L"M3A", true},  {L"M3B", false},
                                                        {L"M1A1", true}, {L"M4A1", true}, {L"LAX1", false},
                                                        {L"ConFt", true}};
    for (const auto& [name, blocks] : missions)
        for (const fcop::Actor& a : fcop::load_actors(fcop::load_mission(root + name)).actors)
            if (a.kind == 1) check(((a.i32(0) & 0x2000) != 0) == blocks, "the walker of " + std::to_string(a.number));
}

// A walker (class 26) is in the way only with flag 0x40, as the standing ones of the props (program).
RE_TEST(a_walker_on_its_path_is_in_the_way_with_flag_0x40) {
    for (const bool stops : {true, false}) {
        Range r;
        fcop::Actor a = driver(r, 26, stops ? 0x81040u : 0x81000u);
        put16(a.fields, 34, 0);  // it stands on its node
        r.add(a);
        Game g(r, 3);
        g.player.place(23, -32, 2048, g.world);
        g.held = fcop::kForward;
        g.run(60);
        check(stops ? g.player.x > 20.5f : g.player.x < 19,
              std::string(stops ? "stopped: " : "walked through: ") + std::to_string(g.player.x));
    }
}

// Class 28, the one path turret of M2C that is there without a script: hit points 60, its guns on the slots 3 to 6.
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
// 0.51 cells a second. It stands still once it sees the player, with fewer than five hit points it walks on at a
// quarter of its pace, as the soldiers 11 and 12 at the gate of mission 2 do in the running original.
RE_TEST(walkers_follow_their_path_and_stop_to_shoot) {
    Range r;
    fcop::Actor walker = living(10, 26, 0x81000, 5, 0, 0);
    walker.slots = {{"Cobj", 1}, {"Cnet", 7}};
    walker.east = 20;
    walker.south = 32;
    put16(walker.fields, 34, 273);
    put16(walker.fields, 40, 819);
    put16(walker.fields, 42, 8192);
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
    g.combat.edit(10)->vitals.hit_points = 4;
    g.run(75);
    const float walked = std::abs(g.enemies.find(10)->at.x - stood);
    check(g.enemies.find(10)->sees_player() && std::abs(walked - 0.256f) < 0.02f,
          "badly hurt it walks on, two seconds: " + std::to_string(walked));

    // Bit 1 of field 59: the soldiers of spawner 612 in mission 1 stand and shoot with three hit points.
    for (fcop::Actor& actor : r.scene.actors)
        if (actor.number == 10) {
            put16(actor.fields, 4, 3);
            actor.fields[59] = 2;
        }
    Game held(r, 30);
    held.run(375);
    held.player.place(held.enemies.find(10)->at.x + 3, -32, 0, held.world);
    held.step();
    const float stays = held.enemies.find(10)->at.x;
    held.run(100);
    check(held.enemies.find(10)->sees_player() && held.enemies.find(10)->at.x == stays, "with bit 1 it stands");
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
    // Pushed out over two steps: it costs in each, and 1 hit point is destroyed below zero.
    check(g.lost() == 300 && !g.combat.body(11)->alive, "the mine: " + std::to_string(g.lost()));
    g.player.place(50, -32, 0, g.world);
    g.run(10);
    check(g.combat.body(12)->alive, "flag 0x80 takes nothing");
}

// How foot soldiers die, read from the program and checked on the models of M2C. Class 26 draws one of ten tracks from
// 58 on (68 for the empty 67), class 27 names its track in field 56. The last frame of each carries the signal 3. The
// rest comes after 58 to 63 only.
RE_TEST_DATA(ways_soldiers_fall) {
    const Records m2c(game_dir);
    const fcop::Resource* cobj = fcop::find_resource(m2c.file.resources, "Cobj", 23);
    check(cobj != nullptr, "Cobj23 is in M2C");
    if (!cobj) return;
    fcop::Scene scene;
    scene.models.emplace(23, fcop::parse_model(cobj->data));
    const auto text = [&](std::uint32_t number) {
        std::string out;
        const fcop::Actor* a = m2c.find(number);
        if (!a) return out;
        for (const fcop::Fall& f : fcop::falls(scene, *a))
            out += std::to_string(f.track) + ":" + std::to_string(f.ticks) + (f.rest ? " " : "- ");
        return out;
    };
    // 13 to 22 frames of 30 ticks, over when the last one begins.
    check(text(182) == "58:600 59:570 60:570 61:540 62:570 63:570 64:540- 65:570- 66:630- 68:360- ", text(182));
    check(text(193) == "60:570 ", "act193, class 27: " + text(193));
    check(text(318).empty(), "act318 has none (255): " + text(318));
}

// Soldier act182 of M2C is shot down: it neither blocks, shoots, moves nor takes hits while the animation runs, and
// is destroyed, for the script and for its rest, when that is over.
RE_TEST_DATA(a_shot_soldier_falls_before_it_is_destroyed) {
    const Records m2c(game_dir);
    const fcop::Resource* cobj = fcop::find_resource(m2c.file.resources, "Cobj", 23);
    check(cobj != nullptr, "Cobj23 is in M2C");
    if (!cobj) return;
    Range r;
    r.scene.models.emplace(23, fcop::parse_model(cobj->data));
    r.scene.models.emplace(24, fcop::Model{});
    check(m2c.range(182, r), "act182 is in M2C");
    r.scene.instances.back().model = 23;
    Game g(r, 5);
    g.run(1);
    g.combat.damage(182, 4, g.world);
    const auto hits = g.combat.take_hits();
    check(hits.size() == 1 && hits[0].destroyed, "the script hears of the hit at once");
    const fcop::Body* body = g.combat.body(182);
    check(!body->alive && body->falling && g.combat.take_destroyed().empty(), "falling, not destroyed");
    g.run(1);
    const fcop::Fall fall = g.enemies.find(182)->fall;
    check(fall.track >= 58 && fall.track <= 68 && r.scene.instances.at(0).track == fall.track,
          "shows track " + std::to_string(fall.track));
    const fcop::Vec3 at = g.enemies.find(182)->at;
    g.combat.take_fired();
    g.player.place(at.x, at.z, 0, g.world);  // right through it
    int steps = 1;
    while (g.combat.body(182)->falling && steps < 200) {
        g.combat.damage(182, 50, g.world);
        g.step();
        ++steps;
    }
    check(steps == fall.ticks / 8 + 1, "over after " + std::to_string(steps) + " steps");
    check(g.combat.take_hits().empty() && g.combat.take_fired().empty(), "no hits, no shots");
    check(g.enemies.find(182)->at.x == at.x && g.enemies.find(182)->at.z == at.z, "stays where it was hit");
    const auto gone = g.combat.take_destroyed();
    check(gone.size() == 1 && gone[0] == 182, "destroyed once");
    fcop::leave_wreck(r.scene, 182);
    check(fall.rest ? r.scene.instances.size() == 1 && r.scene.instances[0].model == 24 : r.scene.instances.empty(),
          "the rest Cobj24 lies there, or nothing after the tracks that leave none");
}

// Forty copies of act182 shot at once: every way to fall is drawn, each is over in the first step after its last frame
// has begun, and leaves its rest or nothing.
RE_TEST_DATA(soldiers_draw_every_way_to_fall) {
    const Records m2c(game_dir);
    const fcop::Resource* cobj = fcop::find_resource(m2c.file.resources, "Cobj", 23);
    const fcop::Actor* soldier = m2c.find(182);
    check(cobj && soldier, "Cobj23 and act182 are in M2C");
    if (!cobj || !soldier) return;
    constexpr int kSoldiers = 40, kFirst = 1000;
    Range r;
    r.scene.models.emplace(23, fcop::parse_model(cobj->data));
    r.scene.models.emplace(24, fcop::Model{});
    for (int i = 0; i < kSoldiers; ++i) {
        fcop::Actor a = *soldier;
        a.number = kFirst + i;
        r.add(a, 4.0f + i, -10);
        r.scene.instances.back().model = 23;
    }
    Game g(r, 30);
    g.run(1);
    for (int i = 0; i < kSoldiers; ++i) g.combat.damage(kFirst + i, 4, g.world);
    std::set<int> drawn;
    int over = 0;
    for (int step = 1; step <= 100; ++step) {
        g.step();
        for (const std::uint32_t actor : g.combat.take_destroyed()) {
            ++over;
            const fcop::Fall fall = g.enemies.find(actor)->fall;
            drawn.insert(fall.track);
            const std::string who = "track " + std::to_string(fall.track);
            check(step == fall.ticks / 8 + 1, who + " is over after " + std::to_string(step) + " steps");
            fcop::leave_wreck(r.scene, actor);
        }
    }
    int rests = 0, left = 0;
    for (const fcop::Instance& i : r.scene.instances) (i.model == 24 ? rests : left) += 1;
    int with_rest = 0;
    for (int i = 0; i < kSoldiers; ++i) with_rest += g.enemies.find(kFirst + i)->fall.rest;
    check(over == kSoldiers && left == 0, "all are gone: " + std::to_string(over) + ", " + std::to_string(left));
    check(rests == with_rest, "rests: " + std::to_string(rests) + " of " + std::to_string(with_rest));
    check(drawn == std::set<int>{58, 59, 60, 61, 62, 63, 64, 65, 66, 68}, "all ten tracks are drawn");
}

// Whether a death flies away from the walker.
static bool thrown(const std::vector<fcop::EffectEvent>& events) {
    return std::any_of(events.begin(), events.end(), [](const fcop::EffectEvent& e) {
        return std::abs(std::hypot(e.away.x, e.away.y, e.away.z) - 1) < 0.001f;
    });
}

// Program: run over by the walker, or with four times its 3 hit points below zero, it is torn apart at once. Class 27
// falls whatever hits it.
RE_TEST_DATA(what_tears_a_soldier_apart) {
    const Records m2c(game_dir);
    const fcop::Resource* cobj = fcop::find_resource(m2c.file.resources, "Cobj", 23);
    check(cobj != nullptr, "Cobj23 is in M2C");
    if (!cobj) return;
    const auto dies = [&](std::uint32_t number, int damage) {
        Range r;
        r.scene.models.emplace(23, fcop::parse_model(cobj->data));
        check(m2c.range(number, r), "the soldier is in M2C");
        r.scene.instances.back().model = 23;
        Game g(r, damage ? 5.0f : 0.0f);
        if (damage)
            g.combat.damage(number, damage, g.world);
        else
            g.run(4);
        const fcop::Body* body = g.combat.body(number);
        const auto events = g.combat.take_events();
        int column = -1;
        for (const fcop::EffectEvent& e : events) column = std::max(column, e.column);
        check(thrown(events) == (damage == 0 && column == fcop::kTorn), "only who is run over is thrown");
        return std::string(body->alive ? "alive" : body->falling ? "falls" : "torn") + " " + std::to_string(column);
    };
    const std::string falls = "falls " + std::to_string(fcop::kFalls), torn = "torn " + std::to_string(fcop::kTorn);
    check(dies(182, 14) == falls, "11 below zero: " + dies(182, 14));
    check(dies(182, 15) == torn, "12 below zero: " + dies(182, 15));
    check(dies(182, 0) == torn, "run over: " + dies(182, 0));
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const fcop::EffectData effects = fcop::load_effects(fcop::load_mission(root + L"\\missions\\GlblData"), m2c.file);
    // Shot from three cells with that gun of the player until it dies: how, and the track it shows.
    const auto shot = [&](std::uint32_t number, int weapon) {
        Range r;
        r.scene.models.emplace(23, fcop::parse_model(cobj->data));
        for (const fcop::Actor& a : m2c.all)
            if (a.kind == 99) r.scene.actors.push_back(a);
        check(m2c.range(number, r), "the soldier is in M2C");
        r.scene.instances.back().model = 23;
        Game g(r, 3);
        fcop::Loadout guns = fcop::kStartLoadout;
        guns[0] = weapon;
        g.combat = fcop::Combat(r.scene, guns, &effects);
        g.player.heading = 2048;
        g.held = fcop::kGun;
        for (int i = 0; i < 300 && g.combat.body(number)->alive; ++i) g.step();
        g.held = 0;
        g.run(1);
        const fcop::Body* body = g.combat.body(number);
        return std::string(body->alive     ? "alive"
                           : body->falling ? "falls"
                                           : "torn") +
               " " + std::to_string(g.enemies.find(number)->fall.track);
    };
    const std::string electric = shot(182, 3), burnt = shot(182, 2), popup = shot(193, 3), rocket = shot(182, 16);
    check(rocket.rfind("torn", 0) == 0, "a rocket makes it forget other kinds of damage: " + rocket);
    check(electric == "falls 42", "electric gun: " + electric);
    check(burnt.rfind("falls ", 0) == 0 && burnt != "falls 42", "flamethrower: " + burnt);
    check(popup == "falls 60", "class 27, electric gun: " + popup);
    check(dies(193, 25) == falls && dies(193, 0) == falls, "class 27: " + dies(193, 25) + ", " + dies(193, 0));
}

// Who has no damage table goes quietly, but for a soldier torn apart (class 26). A turret of M1A1 names its effect
// itself (flag 0x40000).
RE_TEST_DATA(only_a_torn_soldier_explodes_without_a_table) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::MissionFile global = fcop::load_mission(root + L"GlblData");
    // How many particles and sounds the end of that actor starts, after so much damage at once.
    const auto shows = [&](const wchar_t* map, std::uint32_t number, int kind, int damage) {
        const fcop::MissionFile file = fcop::load_mission(root + map);
        const fcop::EffectData data = fcop::load_effects(global, file);
        Range r;
        for (const fcop::Actor& a : fcop::load_actors(file).actors) {
            const fcop::Vitals v = fcop::vitals(a);
            const bool bare = a.kind == kind && !a.disabled && !v.effects && !(v.flags & 0x80);
            if (number ? a.number != number : !bare) continue;
            check(a.kind == kind, "of class " + std::to_string(kind));
            const fcop::Resource* cobj = fcop::find_resource(file.resources, "Cobj", a.slots.at(0).number);
            check(cobj != nullptr, "its model is there");
            if (!cobj) return -1;
            r.scene.models.emplace(a.slots[0].number, fcop::parse_model(cobj->data));
            r.add(a);
            r.scene.instances.back().model = a.slots[0].number;
            number = a.number;
            break;
        }
        Game g(r, 5);
        const fcop::Body* body = g.combat.body(number);
        check(body != nullptr, "act" + std::to_string(number) + " can be hit");
        if (!body) return -1;
        g.combat.take_events();
        g.combat.damage(number, damage, g.world);
        fcop::Effects effects(data);
        int shown = 0;
        for (int step = 0; step < 400; ++step) {
            for (const fcop::EffectEvent& e : g.combat.take_events())
                if (e.column >= 0) effects.play(e);
            shown += static_cast<int>(effects.particles().size() + effects.take_sounds().size());
            g.step();
            effects.step();
        }
        check(!g.combat.body(number)->alive, "act" + std::to_string(number) + " is gone");
        return shown;
    };
    const int quiet = shows(L"M2C", 318, 27, 1000), torn = shows(L"M3A", 0, 26, 1000);
    const int gun = shows(L"M4A1", 4, 20, 1000), item = shows(L"Un", 57, 11, 1000),
              turret = shows(L"M1A1", 41, 8, 30000);
    check(quiet == 0, "act318 of M2C, class 27: " + std::to_string(quiet));
    check(gun == 0 && item == 0, "act4 of M4A1 and act57 of Un: " + std::to_string(gun) + ", " + std::to_string(item));
    check(torn > 0, "a soldier of M3A torn apart: " + std::to_string(torn));
    check(turret > 0, "act41 of M1A1: " + std::to_string(turret));
}

// Zuma Beach, soldier 83 (class 26) with weapon 7: type 14, 6 points a flame, with the flames of effect 52.
RE_TEST_DATA(flames_of_an_enemy_fly_before_they_burn) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::MissionFile file = fcop::load_mission(root + L"M3A");
    const fcop::EffectData effects = fcop::load_effects(fcop::load_mission(root + L"GlblData"), file);
    const fcop::EffectDef& look = effects.defs[0].at(52);
    check(look.kind == 87 && look.speed > 0 && look.life > 0, "effect 52 is a flame");
    // The step of the first flame and of the first wound, and what that cost.
    struct Burnt {
        int flame = 0, wound = 0, lost = 0;
    };
    const auto burnt = [&](float away) {
        Range r;
        const std::vector<fcop::Actor> all = fcop::load_actors(file).actors;
        for (const fcop::Actor& a : all) {
            if (a.kind == 98) r.scene.actors.push_back(a);
            if (a.number == 83) r.add(a);
        }
        Game g(r, away);
        g.combat = fcop::Combat(r.scene, fcop::kStartLoadout, &effects);
        Burnt out;
        for (int i = 0; i < 400 && !out.wound; ++i) {
            g.step();
            check(g.combat.shots().empty(), "no shot of another kind");
            if (!out.flame && !g.combat.flames().empty()) out.flame = g.steps;
            if (g.lost()) out.wound = g.steps, out.lost = g.lost();
        }
        return out;
    };
    const Burnt close = burnt(2.5f), away = burnt(4.5f);
    check(close.flame && close.wound > close.flame && close.lost == 6, "it burns: " + std::to_string(close.lost));
    check(away.flame && away.lost == 6, "from farther away too: " + std::to_string(away.lost));
    // Two cells more take the flame so much longer, less what it has grown by then.
    const float longer = (away.wound - away.flame - close.wound + close.flame) * fcop::kStepTicks / 300.0f;
    const float want = 2 / (look.speed + look.grow);
    check(std::abs(longer - want) < 0.06f, "two cells: " + std::to_string(longer) + " s, not " + std::to_string(want));
}

RE_TEST(armour_at_zero_is_death) {
    Range r;
    r.add(living(10, 11, 0x41, 100, 7000, 0), 25, -32);
    Game g(r, 5);
    g.run(2);
    check(g.player.health == 0 && g.player.state == fcop::State::Dead, "dead");
}

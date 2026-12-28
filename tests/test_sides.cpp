// Two sides that fight each other and the neutral turrets of Precinct Assault (docs/precinct-assault.md): whom an actor
// shoots at, whom its shots hit, who takes a turret and what that is worth. In scenes made for it.
#include <algorithm>
#include <string>
#include <vector>

#include "re/test.h"
#include "sim/combat.h"
#include "sim/enemies.h"
#include "sim/triggers.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kRed = 1, kBlue = 2, kNobody = 10;
constexpr int kRedPoints = 25, kBluePoints = 26, kRedEarned = 31, kBlueEarned = 32, kComment = 56;
constexpr std::uint32_t kPlayerNumber = 12;
constexpr int kEverybody = 0x200, kByRank = 0x40;  // flags of a gun block
constexpr std::uint8_t kEnd = 0;

void put16(std::vector<std::uint8_t>& f, std::size_t at, int v) {
    f[at] = static_cast<std::uint8_t>(v);
    f[at + 1] = static_cast<std::uint8_t>(v >> 8);
}

// Flat ground of 64x64 cells, the red player far off in a corner. Weapon 3 flies straight, weapon 5 hits at once,
// weapon 9 has a splash of two cells. All do 50.
struct Field {
    fcop::Terrain terrain;
    fcop::Scene scene;
    fcop::MissionScripts scripts;

    Field() {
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
        actor(kPlayerNumber, 1, kRed, 5000, 0x82240);
        weapon(3, 2, 0);
        weapon(5, 12, 0);
        weapon(9, 2, 1024);
        scripts.code = {kEnd};
    }
    fcop::Actor& actor(std::uint32_t number, int kind, int team, int points, int flags) {
        fcop::Actor a;
        a.number = number;
        a.kind = static_cast<std::uint8_t>(kind);
        a.fields.assign(128, 0);
        put16(a.fields, 0, flags);
        put16(a.fields, 2, flags >> 16);
        put16(a.fields, 4, points);
        a.fields[8] = static_cast<std::uint8_t>(team);
        put16(a.fields, 16, -1);
        scene.actors.push_back(a);
        return scene.actors.back();
    }
    void weapon(int id, int type, int radius) {
        fcop::Actor a;
        a.number = 900 + id;
        a.kind = 98;
        a.fields.assign(32, 0);
        a.fields[0] = static_cast<std::uint8_t>(id);
        a.fields[1] = static_cast<std::uint8_t>(type);
        a.fields[6] = 1;
        put16(a.fields, 8, 16);
        put16(a.fields, 12, 50);
        put16(a.fields, 14, radius);
        put16(a.fields, 18, 8192);
        put16(a.fields, 22, 10240);
        scene.actors.push_back(a);
    }
    // Looks for a team within 12 cells, all around and with a clear line, and hits everybody.
    static void gun(fcop::Actor& a, int id, int team, int flags = kEverybody) {
        put16(a.fields, 16, id);
        put16(a.fields, 18, flags);
        a.fields[20] = 3;
        a.fields[21] = 4;
        put16(a.fields, 22, team);
        put16(a.fields, 24, 4096);
        put16(a.fields, 26, 4096);
        put16(a.fields, 28, 6144);
        put16(a.fields, 30, 32);
        put16(a.fields, 40, 2457);
        a.fields[44] = 7;
    }
    void stand(std::uint32_t number, float x, float z) {
        scene.instances.push_back({1, number, fcop::stand({x, 0, z}, 0)});
    }
    fcop::Actor& turret(std::uint32_t number, int team, float x, float z, int points = 500, int id = 3) {
        fcop::Actor& a = actor(number, 8, team, points, 0x40);
        gun(a, id, kRed + kBlue - team);
        stand(number, x, z);
        return a;
    }
    // Class 36 as its spawner makes one: here it is there at once. It grows back after 25 seconds.
    void neutral(std::uint32_t number, float x, float z, int points = 500) {
        fcop::Actor& a = actor(number, 36, 0, points, 0x100148);
        gun(a, 3, kNobody);
        a.fields[10] = 3;
        a.fields[52] = kRed;
        a.fields[53] = kBlue;
        a.fields[54] = 1;
        a.fields[55] = 2;
        a.fields[56] = 60;
        put16(a.fields, 58, 1024);
        a.spawner = true;
        a.spawn_every = 7500;
        a.spawn_alive = 1;
        a.spawn_total = 65535;
        a.slots = {{"Cobj", 1}};
        stand(number, x, z);
        // Its use script keeps who took it (on the stack from the start) in variable 21 and counts the runs in 20.
        const std::uint32_t at = static_cast<std::uint32_t>(scripts.code.size());
        const fcop::Code code{0x95, 0x1D, 0x81, 0x94, 0x30, kEnd};
        scripts.code.insert(scripts.code.end(), code.begin(), code.end());
        scripts.actors[number].slot = {0, 0, at};
    }
    void tank(std::uint32_t number, int team, float x, float z) {
        actor(number, 5, team, 100, 0x40);
        stand(number, x, z);
    }
};

struct Fight {
    Field& field;
    std::vector<fcop::SpeechClip> clips;
    fcop::Triggers triggers;
    fcop::Enemies enemies;
    fcop::World world;
    fcop::Combat combat;
    fcop::Movers movers;
    fcop::ForceFields fields;
    fcop::Radio radio;
    fcop::Player player;
    std::vector<std::uint32_t> gone;

    explicit Fight(Field& f, float x = 60, float z = -60)
        : field(f),
          triggers(f.scripts, 1),
          enemies(f.scene),
          world(f.terrain, f.scene),
          combat(f.scene),
          movers(f.scene, world, combat),
          fields(f.scene),
          radio(clips) {
        triggers.start(f.scene, combat, enemies, movers, fields, radio);
        player.place(x, z, 0, world);
        for (const fcop::Actor& a : f.scene.actors)
            if (a.spawner) enemies.spawn_now(a.number, false);
    }
    void step(unsigned buttons = 0) {
        player.step(buttons, world, 0);
        enemies.step(field.scene, combat, player, world, triggers.spawns());
        combat.step(buttons, player, world);
        const std::vector<std::uint32_t> destroyed = combat.take_destroyed();
        for (const std::uint32_t actor : destroyed) fcop::leave_wreck(field.scene, actor);
        gone.insert(gone.end(), destroyed.begin(), destroyed.end());
        triggers.step(player, world, combat.take_hits(), destroyed, combat.take_fired(), {}, buttons & fcop::kAction);
    }
    void run(int steps) {
        for (int i = 0; i < steps; ++i) step();
    }
    int points(std::uint32_t actor) const { return combat.body(actor)->vitals.hit_points; }
    int variable(int n) const { return triggers.machine().variable(n); }
    // Red, blue, and what both earned.
    bool score(int red, int blue) const {
        return variable(kRedPoints) == red && variable(kBluePoints) == blue && variable(kRedEarned) == red &&
               variable(kBlueEarned) == blue;
    }
};

// The first copy a spawner makes.
constexpr std::uint32_t copy_of(std::uint32_t spawner, std::uint32_t n = 1) {
    return spawner + 0x10000u * n;
}

}  // namespace

RE_TEST(turrets_of_two_sides_destroy_each_other) {
    for (const int id : {3, 5}) {
        Field f;
        f.turret(20, kRed, 20, -30, 200, id);
        f.turret(21, kBlue, 28, -30, 200, id);
        Fight g(f);
        g.run(30);
        check(g.points(20) < 200 && g.points(21) < 200, "both are hurt");
        g.run(400);
        check(!g.gone.empty(), "one falls, weapon " + std::to_string(id));
        check(g.player.health == 1, "the player far off is left alone");
    }
}

RE_TEST(an_actor_shoots_at_its_target_and_nobody_else) {
    Field f;
    f.turret(20, kRed, 20, -30);
    f.turret(21, kRed, 20, -24);
    f.tank(30, kBlue, 28, -30);
    f.tank(31, kBlue, 20, -44);
    Fight g(f);
    g.run(300);
    check(g.gone == std::vector<std::uint32_t>{30}, "the one in range goes, the one 14 cells away stays");
    check(g.points(20) == 500 && g.points(21) == 500, "nobody of the own side is hurt");
    check(!g.enemies.find(20)->sees(), "nobody left to shoot at");
}

RE_TEST(a_gun_picks_the_nearest_or_by_rank) {
    for (const bool ranked : {false, true}) {
        Field f;
        Field::gun(f.turret(20, kRed, 20, -30, 500, 5), 5, kBlue, kEverybody | (ranked ? kByRank : 0));
        f.tank(30, kBlue, 24, -30);
        f.tank(31, kBlue, 12, -30);
        f.scene.actors.back().fields[11] = 10;
        Fight g(f);
        for (int i = 0; i < 100 && g.gone.empty(); ++i) g.step();
        check(!g.gone.empty() && g.gone[0] == (ranked ? 31u : 30u), ranked ? "the important one" : "the nearest");
    }
}

RE_TEST(shots_of_an_actor_hit_who_the_flags_allow) {
    fcop::WeaponStats shot;
    shot.type = 2;
    shot.damage = 40;
    shot.speed = 16;
    shot.range = 20;
    const auto left = [&](bool all, int flags, float radius) {
        Field f;
        f.turret(20, kRed, 20, -30);
        f.actor(40, 11, kRed, 100, flags);
        f.stand(40, 23, -30);
        f.tank(30, kBlue, 28, -30);
        Fight g(f);
        fcop::WeaponStats stats = shot;
        stats.radius = radius;
        g.combat.shoot(20, stats, {20, 0.5f, -30}, g.player, g.world, {30, all});
        g.combat.step(0, g.player, g.world);
        for (int i = 0; i < 200 && !g.combat.shots().empty(); ++i) g.combat.step(0, g.player, g.world);
        const std::vector<fcop::Hit> hits = g.combat.take_hits();
        check(std::all_of(hits.begin(), hits.end(), [](const fcop::Hit& h) { return h.by == 20; }), "it says who shot");
        return std::vector<int>{g.points(40), g.points(30), g.points(20)};
    };
    check(left(true, 0, 0) == std::vector<int>{60, 100, 500}, "a gun with the flag hits whoever is in between");
    check(left(false, 0, 0) == std::vector<int>{100, 100, 500}, "one without passes everybody");
    check(left(false, 0x200, 0) == std::vector<int>{60, 100, 500}, "but for actors that have the flag themselves");
    check(left(true, 0x80, 0)[0] == 100, "no damage where the player does none either");
    const std::vector<int> blast = left(true, 0, 6);
    check(blast[0] < 60 && blast[1] < 100 && blast[2] < 500, "a splash hurts all around, friends and the shooter too");
}

// The target of 28,-30 moves north with 3.75 cells a second. A shot of 16 cells a second takes three slices of
// 64 ticks to catch up and aims half a slice back: 2.1 cells north of where the middle of the target is.
RE_TEST(only_weapon_type_2_leads_and_flies_straight) {
    fcop::WeaponStats stats;
    stats.damage = 40;
    stats.range = 20;
    // How far the shot goes north for each cell it goes east.
    const auto north = [&](int type, float speed, std::uint32_t target, int stealth = 0) {
        Field f;
        f.turret(20, kRed, 20, -30);
        f.tank(30, kBlue, 28, -30);
        Fight g(f, 28, -30);
        const float step = 3.75f * fcop::kStepTicks / 300;
        g.combat.move(30, {0, 0, -step});
        g.player.vz = static_cast<decltype(g.player.vz)>(-step * 2097152);
        g.player.stealth = stealth;
        stats.type = type;
        stats.speed = speed;
        g.combat.shoot(20, stats, {20, 0.5f, -30}, g.player, g.world, {target});
        g.combat.step(0, g.player, g.world);  // a new shot is listed after the next step
        const fcop::Shot& shot = g.combat.shots().back();
        check(shot.target == -1, "it flies straight");
        return -shot.way.z / shot.way.x;
    };
    const auto is = [](float a, float b) { return std::abs(a - b) < 0.005f; };
    check(is(north(2, 16, 30), 2.1f / 8), "ahead of a moving actor: " + std::to_string(north(2, 16, 30)));
    check(is(north(2, 100, 30), 0.5f / 8), "a shot that fast looks half a slice ahead");
    check(is(north(1, 16, 30), 0.1f / 8), "another type aims where it is");
    check(is(north(2, 16, 0), 2.0f / 8), "ahead of the walker: " + std::to_string(north(2, 16, 0)));
    check(is(north(2, 16, 0, 100), 0), "straight at a hidden one");
}

// A flame burns its target and whoever of another side is within eight cells of the shooter. The flags that let shots
// of actors hit do not matter.
RE_TEST(flames_of_an_actor_burn_other_actors) {
    fcop::EffectData effects;
    fcop::EffectDef look;
    look.kind = 87;
    look.speed = 8;
    look.life = 2;
    look.gap = 0.25f;
    look.radius = 0.25f;
    effects.defs[0].emplace(40, look);
    fcop::WeaponStats stats;
    stats.type = 14;
    stats.damage = 6;
    stats.muzzle = 40;
    // Whether the one at x is burnt by the blue shooter at 20, and the player at px.
    const auto burns = [&](int team, float x, bool aimed, int flags = 0x40, float px = 20) {
        Field f;
        f.turret(20, kBlue, 20, -30);
        f.actor(30, 5, team, 100, flags);
        f.stand(30, x, -30);
        f.tank(31, kRed, 20, -50);
        fcop::World world(f.terrain, f.scene);
        fcop::Combat combat(f.scene, fcop::kStartLoadout, &effects);
        fcop::Player player;
        player.place(px, px == 20 ? -40.0f : -30.0f, 0, world);
        combat.shoot(20, stats, {20, 0.5f, -30}, player, world, {aimed ? 30u : 31u});
        // Towards the one at x, whoever it aims at.
        if (!aimed) combat.move(31, {x - 20, 0, 20});
        if (!aimed) combat.shoot(20, stats, {20, 0.5f, -30}, player, world, {31});
        for (int i = 0; i < 90; ++i) combat.step(0, player, world);
        return std::pair{combat.body(30)->vitals.hit_points < 100, player.health < 1};
    };
    check(burns(kRed, 24, false).first, "one of the other side in the way");
    check(!burns(kBlue, 24, false).first, "nobody of the own side");
    check(burns(kBlue, 24, true).first, "but the target, whatever its side");
    check(!burns(kRed, 29.5f, false).first && burns(kRed, 29.5f, true).first, "beyond eight cells only the target");
    check(!burns(kRed, 24, false, 0xC0).first, "not one that takes no damage");
    check(burns(kBlue, 30, false, 0x40, 24).second, "the player of the other side in the way");
}

// Program: no damage in a radius and no shield ball asks for a wall (DamageActorsInRadius 0x42f170,
// UpdateBeamSphere 0x44c5e0), a flame ends at it (FlameHitCallback 0x44b2b0). A wall at x = 23.
RE_TEST(walls_stop_flames_but_neither_splash_nor_a_shield_ball) {
    fcop::EffectData effects;
    fcop::EffectDef look;
    look.kind = 87;
    look.speed = 8;
    look.life = 2;
    look.gap = 0.25f;
    look.radius = 0.25f;
    effects.defs[0].emplace(40, look);
    fcop::WeaponStats rocket, ball, flame;
    rocket.type = 2;
    rocket.damage = 40;
    rocket.speed = 16;
    rocket.range = 1;  // it bursts in front of the wall
    rocket.radius = 6;
    ball.type = 13;
    ball.damage = 100;
    ball.radius = 4;
    flame.type = 14;
    flame.damage = 6;
    flame.muzzle = 40;
    for (const fcop::WeaponStats* stats : {&rocket, &ball, &flame}) {
        Field f;
        fcop::GroundFace wall;
        wall.corners = 4;
        wall.plane = 1;
        wall.v[0] = {23, 0, -40};
        wall.v[1] = {23, 0, -20};
        wall.v[2] = {23, 100, -20};
        wall.v[3] = {23, 100, -40};
        f.terrain.ground.push_back(wall);
        f.turret(20, kBlue, 21, -30);
        f.tank(30, kRed, 24, -30);
        fcop::World world(f.terrain, f.scene);
        fcop::Combat combat(f.scene, fcop::kStartLoadout, &effects);
        fcop::Player player;
        player.place(24, -31, 0, world);
        combat.shoot(20, *stats, {21, 0.5f, -30}, player, world, {30});
        for (int i = 0; i < 90; ++i) combat.step(0, player, world);
        const bool through = stats != &flame;
        const std::string weapon = "weapon type " + std::to_string(stats->type);
        check((combat.body(30)->vitals.hit_points < 100) == through, weapon + ": the actor behind the wall");
        check((player.health < 1) == through, weapon + ": the walker behind the wall");
    }
}

// Program: a shot dies right at the wall, not where a step behind it ends (UpdateProjectile 0x4231d0).
RE_TEST(a_shot_hits_a_wall_at_the_wall) {
    Field f;
    fcop::GroundFace wall;
    wall.corners = 4;
    wall.plane = 1;
    wall.v[0] = {23, 0, -40};
    wall.v[1] = {23, 0, -20};
    wall.v[2] = {23, 100, -20};
    wall.v[3] = {23, 100, -40};
    f.terrain.ground.push_back(wall);
    const fcop::World world(f.terrain, f.scene);
    fcop::Vec3 at;
    check(world.blocked({21, 0.5f, -30}, {25.05f, 0.9f, -30}, at), "the wall is in the way");
    check(std::abs(at.x - 23) < 0.001f && std::abs(at.y - (0.5f + 0.4f * 2 / 4.05f)) < 0.001f, "it hits the face");
}

// Program: the walls are looked for from where the stream began, on to the newest flame and from flame to flame
// (FlameHitCallback 0x44b2b0), and a flame that ends takes the older ones along (UpdateGlows 0x449430). A wall at
// x = 23 from z = -30 to -20, the stream passes south of it.
RE_TEST(a_flame_stream_ends_when_its_gun_steps_behind_a_wall) {
    fcop::EffectData effects;
    fcop::EffectDef look;
    look.kind = 87;
    look.speed = 8;
    look.life = 2;
    look.gap = 0.25f;
    look.radius = 0.25f;
    effects.defs[0].emplace(40, look);
    fcop::WeaponStats flame;
    flame.type = 14;
    flame.damage = 6;
    flame.muzzle = 40;
    Field f;
    fcop::GroundFace wall;
    wall.corners = 4;
    wall.plane = 1;
    wall.v[0] = {23, 0, -30};
    wall.v[1] = {23, 0, -20};
    wall.v[2] = {23, 100, -20};
    wall.v[3] = {23, 100, -30};
    f.terrain.ground.push_back(wall);
    f.turret(20, kBlue, 21, -35);
    f.tank(30, kRed, 29, -35);
    fcop::World world(f.terrain, f.scene);
    fcop::Combat combat(f.scene, fcop::kStartLoadout, &effects);
    fcop::Player player;
    player.place(18, -30, 0, world);  // flames are made within 16 cells of the walker
    const auto run = [&](const fcop::Vec3& gun, int steps) {
        combat.shoot(20, flame, gun, player, world, {30});
        for (int i = 0; i < steps; ++i) combat.step(0, player, world);
    };
    const auto past = [&] {
        return std::count_if(combat.flames().begin(), combat.flames().end(),
                             [](const fcop::Flame& it) { return it.at.z < -34 && it.at.x > 23; });
    };
    run({21, 0.5f, -35}, 12);
    check(past() > 0, "the stream is on its way");
    run({24.5f, 0.5f, -22}, 4);
    check(past() == 0, "cut: its gun is behind the wall from where it began");
    check(!combat.flames().empty(), "a new one from the new place");
}

// The same release for a flame that has burnt somebody: ten steps later it goes and the older ones with it.
RE_TEST(a_flame_that_has_burnt_out_takes_the_older_ones_along) {
    fcop::EffectData effects;
    fcop::EffectDef look;
    look.kind = 87;
    look.speed = 8;
    look.life = 2;
    look.gap = 0.25f;
    look.radius = 0.25f;
    effects.defs[0].emplace(40, look);
    fcop::WeaponStats flame;
    flame.type = 14;
    flame.damage = 1;
    flame.muzzle = 40;
    Field f;
    f.turret(20, kBlue, 21, -30);
    f.tank(30, kRed, 35, -30);  // what it aims at, out of reach
    f.tank(31, kRed, 23, -36);  // beside the stream
    fcop::World world(f.terrain, f.scene);
    fcop::Combat combat(f.scene, fcop::kStartLoadout, &effects);
    fcop::Player player;
    player.place(21, -40, 0, world);
    const auto run = [&](int steps) {
        for (int i = 0; i < steps; ++i) {
            combat.shoot(20, flame, {21, 0.5f, -30}, player, world, {30});
            combat.step(0, player, world);
        }
    };
    const auto farthest = [&] {
        float x = 0;
        for (const fcop::Flame& it : combat.flames()) x = std::max(x, it.at.x);
        return x;
    };
    run(30);
    check(farthest() > 27, "far out: " + std::to_string(farthest()));
    combat.move(31, {0, 0, 6});  // into it
    run(14);
    check(combat.body(31)->vitals.hit_points < 100, "it burns");
    check(farthest() < 27, "those far out are gone with the burnt one: " + std::to_string(farthest()));
}

// Program: an actor that is taken out of play loses its id (DeactivateActor 0x43b170), and the flames in the air of a
// shooter that is gone vanish with their stream (FlameHitCallback 0x44b2b0). One that still falls over is there.
RE_TEST(the_flames_of_a_destroyed_shooter_vanish_with_it) {
    fcop::EffectData effects;
    fcop::EffectDef look;
    look.kind = 87;
    look.speed = 8;
    look.life = 2;
    look.gap = 0.25f;
    look.radius = 0.25f;
    effects.defs[0].emplace(40, look);
    fcop::WeaponStats flame;
    flame.type = 14;
    flame.damage = 6;
    flame.muzzle = 40;
    for (const bool falls : {false, true}) {
        Field f;
        f.turret(20, kBlue, 21, -30);
        f.tank(30, kRed, 27, -30);
        const fcop::Actor shooter = f.actor(40, 8, kBlue, 500, 0x40);  // no place yet, add() gives it one
        fcop::World world(f.terrain, f.scene);
        fcop::Combat combat(f.scene, fcop::kStartLoadout, &effects);
        combat.add(shooter, {{20.5f, 0, -30.5f}, {21.5f, 1, -29.5f}}, falls);
        fcop::Player player;
        player.place(21, -40, 0, world);
        const auto run = [&](int steps) {
            for (int i = 0; i < steps; ++i) combat.step(0, player, world);
        };
        combat.shoot(40, flame, {21, 0.5f, -30}, player, world, {30});
        run(10);
        check(!combat.flames().empty() && combat.body(30)->vitals.hit_points == 100, "on their way");
        combat.damage(40, 1000, world);
        run(1);
        check(combat.flames().empty() != falls, falls ? "still there while it falls" : "gone with the shooter");
        if (falls) combat.lies(40);
        run(60);
        check(combat.flames().empty(), "none is left, and no new one is made");
        check(combat.body(30)->vitals.hit_points == 100, "nobody burnt");
    }
}

RE_TEST(the_player_takes_a_neutral_turret_with_the_action_key) {
    Field f;
    f.neutral(50, 20, -30);
    f.tank(30, kBlue, 29, -30);
    Fight g(f, 16.5f, -30);
    const std::uint32_t turret = copy_of(50);
    g.run(60);
    const fcop::Body* body = g.combat.body(turret);
    check(body && body->vitals.team == 0 && g.score(0, 0), "near is not enough");
    check(g.points(30) == 100 && !g.combat.target(), "it shoots at nobody, and nobody can lock on to it");
    g.step(fcop::kAction);
    body = g.combat.body(turret);
    check(body->vitals.team == kRed && body->radar == 1 && g.enemies.find(turret)->neutral.owner == 0, "it is red");
    check(g.score(1, 0), "a point");
    check(g.variable(20) == 1 && g.variable(21) == static_cast<int>(kPlayerNumber), "its script runs for the player");
    for (const fcop::Instance& i : f.scene.instances)
        if (i.actor == turret) check(i.shift.u == 60 && i.shift.v == 0, "in the colours of red");
    g.step(fcop::kAction);
    check(g.score(1, 0), "only once");
    g.run(200);
    check(g.gone == std::vector<std::uint32_t>{30}, "it shoots at blue");
}

RE_TEST(the_action_key_reaches_a_turret_from_four_cells) {
    for (const float away : {4.2f, 5.5f}) {
        Field f;
        f.neutral(50, 30, -30);
        Fight g(f, 30 - away, -30);
        g.step();
        g.step(fcop::kAction);
        check(g.score(away < 5 ? 1 : 0, 0), "from " + std::to_string(away));
    }
}

RE_TEST(a_tank_takes_a_neutral_turret_by_coming_near) {
    Field f;
    f.neutral(50, 20, -30);
    f.tank(30, kBlue, 17, -30);
    f.neutral(51, 40, -30);
    f.tank(31, kBlue, 48, -30);
    Fight g(f);
    g.run(3);
    const std::uint32_t turret = copy_of(50);
    check(g.combat.body(turret)->vitals.team == kBlue && g.combat.body(turret)->radar == 2, "it is blue");
    check(g.combat.body(copy_of(51))->vitals.team == 0, "the one eight cells away stays neutral");
    check(g.score(0, 1) && g.variable(21) == 30 && g.variable(kComment) == 0, "a point for blue, taken by the tank");
    for (const fcop::Instance& i : f.scene.instances)
        if (i.actor == turret) check(i.shift.u == 120, "in the colours of blue");
}

RE_TEST(the_opponent_takes_turrets_and_comments_on_them) {
    Field f;
    f.neutral(50, 20, -30, 60);
    f.actor(287, 37, kBlue, 1000, 0x240);
    f.stand(287, 22, -30);
    Fight g(f, 24, -40);
    g.run(2);
    check(g.score(0, 1) && g.variable(kComment) == 6, "one more for blue");
    g.combat.damage(copy_of(50), 100, g.world);
    g.step();
    check(g.score(1, 1) && g.variable(kComment) == 8, "destroyed it is a point for the player");
}

RE_TEST(a_taken_turret_pays_when_destroyed_and_grows_back_neutral) {
    Field f;
    f.neutral(50, 20, -30, 60);
    Fight g(f, 16.5f, -30);
    g.step();
    g.combat.damage(copy_of(50), 100, g.world);
    g.step();
    check(g.gone.size() == 1 && g.score(0, 0), "a neutral one is worth nothing");
    g.enemies.spawn_now(50, false);
    g.step();
    g.step(fcop::kAction);
    check(g.score(1, 0), "taken");
    g.combat.damage(copy_of(50, 2), 100, g.world);
    g.step();
    check(g.gone.size() == 2 && g.score(1, 1), "the other side gets a point");
    check(!g.combat.body(copy_of(50, 3)), "it is away");
    g.run(7500 / fcop::kStepTicks + 2);
    const fcop::Body* body = g.combat.body(copy_of(50, 3));
    check(body && body->alive && body->vitals.team == 0 && body->radar < 0, "after 25 seconds it is there and neutral");
    for (const fcop::Instance& i : f.scene.instances)
        if (i.actor == copy_of(50, 3)) check(i.shift.u == 0, "without the colours of a side");
}

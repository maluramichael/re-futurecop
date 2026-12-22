// The barriers of mission 1 against its real file: what the messages of its scripts do.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "data/mission_file.h"
#include "re/test.h"
#include "sim/triggers.h"
#include "support.h"

using re::test::check;

namespace {

struct Mission1 {
    fcop::MissionScripts scripts;
    fcop::Terrain terrain;
    fcop::Scene scene;
    std::vector<fcop::SpeechClip> clips;

    explicit Mission1(const std::string& game_dir) {
        const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
        const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\M2C");
        fcop::TileShapes shapes;
        fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes);
        terrain = fcop::build_terrain(mission, shapes);
        scene = fcop::build_scene(mission, terrain);
        scripts = fcop::load_scripts(mission);
    }
};

struct Sim {
    fcop::Scene scene;
    fcop::Triggers triggers;
    fcop::Enemies enemies;
    fcop::World world;
    fcop::Combat combat;
    fcop::Movers movers;
    fcop::ForceFields fields;
    fcop::Radio radio;
    fcop::Player player;

    static fcop::Scene& loaded(fcop::Scene& s, fcop::Triggers& t) {
        t.load(s);
        return s;
    }
    explicit Sim(const Mission1& m)
        : scene(m.scene),
          triggers(m.scripts, 1),
          enemies(loaded(scene, triggers)),
          world(m.terrain, scene),
          combat(scene),
          movers(scene, world, combat),
          fields(scene),
          radio(m.clips) {
        triggers.start(scene, combat, enemies, movers, fields, radio);
        for (const fcop::Actor& a : scene.actors)
            if (a.kind == 1) player.place(a.east, -a.south, 0, world);
    }
    void step() {
        movers.step(scene, world, combat, player, false);
        triggers.step(player, world, combat.take_hits(), combat.take_destroyed(), combat.take_fired(), {});
    }
    fcop::Vec3 at(std::uint32_t actor) const {
        for (const fcop::Instance& i : scene.instances)
            if (i.actor == actor) return i.place.t;
        return {};
    }
    const fcop::Lift* lift(std::uint32_t actor) const {
        for (const fcop::Lift& l : movers.lifts())
            if (l.actor == actor) return &l;
        return nullptr;
    }
};

}  // namespace

// 0x38 and 0x39 take target, number and value from the stack: the number is the push before the last.
RE_TEST_DATA(every_message_of_mission_1_has_an_effect_or_is_listed_as_open) {
    const Mission1 m(game_dir);
    std::set<int> sent;
    const auto scan = [&](const fcop::Code& code, std::size_t start) {
        if (start >= code.size() || !code[start]) return;
        const fcop::Listing l = fcop::disassemble(code, start);
        for (std::size_t i = 2; i < l.ops.size(); ++i)
            if (l.ops[i].op == 0x38 || l.ops[i].op == 0x39) sent.insert(l.ops[i - 2].value);
    };
    for (const auto& [number, actor] : m.scripts.actors) {
        for (const std::uint32_t at : actor.slot) scan(m.scripts.code, at);
        scan(actor.condition, 0);
        scan(actor.action, 0);
    }
    for (const fcop::ScriptTimer& t : m.scripts.timers) scan(m.scripts.timer_code, t.action);
    // With an effect (105, 124 and 126: trigger boxes and timers), and open in docs/formate.md.
    const std::set<int> handled{7, 19, 30, 60, 61, 62, 63, 64, 65, 75, 80, 82, 97, 105, 124, 126}, open{46, 50, 100};
    std::string all;
    for (const int n : sent) {
        all += std::to_string(n) + " ";
        check(handled.count(n) || open.count(n), "message " + std::to_string(n) + " is neither handled nor listed");
    }
    check(sent.count(82) && sent.count(80) && sent.count(60) && sent.count(61), "sent: " + all);
}

RE_TEST_DATA(walking_onto_the_car_park_of_mission_1_switches_to_the_zone_camera) {
    const Mission1 m(game_dir);
    Sim sim(m);
    const auto walk = [&](float z) {
        sim.player.x = 135;
        sim.player.y = 0;
        sim.player.z = z;
        sim.step();
        return sim.triggers.take_view();
    };
    check(walk(-127) == -1 && !sim.triggers.camera_zone(sim.player), "south of it");
    check(walk(-126) == 5 && sim.triggers.camera_zone(sim.player), "the box asks for view 5");
    check(walk(-127) == -1 && !sim.triggers.camera_zone(sim.player), "out again");
    // The box that fired is gone, the second one waits for the other player and keeps the zone.
    check(walk(-126) == -1 && sim.triggers.camera_zone(sim.player), "it asks only once");

    // 3DBB of the legs, the frame the hover ends in.
    const fcop::Model& legs = m.scene.models.at(18);
    check(legs.bounds.size() == 371 && std::abs(legs.bounds[358].centre.z + 165 / 512.0f) < 1e-4f &&
              std::abs(legs.bounds[358].centre.y - 88 / 512.0f) < 1e-4f &&
              std::abs(legs.bounds[0].radius - fcop::kWalkerRadius) < 1e-4f,
          "the middle and the radius of the model per frame");
}

RE_TEST_DATA(destroying_what_guards_it_opens_the_gate_of_mission_1) {
    const Mission1 m(game_dir);
    Sim s(m);
    const float shut = s.at(68).x, z = s.at(68).z;
    s.step();
    check(s.at(68).x == shut && s.at(68).z == z, "shut while actor 29 stands");
    s.combat.damage(29, 100000, s.world);
    for (int i = 0; i < 100; ++i) s.step();
    const float moved = std::hypot(s.at(68).x - shut, s.at(68).z - z);
    check(std::abs(moved - 0.8f) < 0.01f, "the gate slides 0.8 cells, moved " + std::to_string(moved));
}

RE_TEST_DATA(a_lift_of_mission_1_comes_down_when_called_and_carries_the_player_up) {
    const Mission1 m(game_dir);
    Sim s(m);
    const fcop::Lift* top = s.lift(61);
    check(top && std::abs(top->height - 2) < 0.01f, "lift 61 waits two cells up");
    if (!top) return;
    for (int i = 0; i < 200; ++i) s.step();
    check(std::abs(top->height - 2) < 0.01f, "and stays there without the player");
    check(s.movers.order(s.scene, s.world, s.combat, 61, 82, 1), "called");
    for (int i = 0; i < 200; ++i) s.step();
    check(std::abs(top->height) < 0.01f, "down, height " + std::to_string(top->height));

    const fcop::Lift* lift = s.lift(658);
    check(lift && lift->height == 0, "lift 658 waits at the bottom");
    if (!lift) return;
    const fcop::Vec3 at = s.at(658);
    s.player.place(at.x, at.z, 0, s.world);
    const float from = s.player.y;
    const auto ride = [&](bool action) {
        for (int i = 0; i < 200; ++i) {
            s.movers.step(s.scene, s.world, s.combat, s.player, action && i == 0);
            s.player.step(0, s.world);
        }
        return s.player.y - from;
    };
    check(std::abs(ride(false)) < 0.1f && lift->height == 0, "standing on it does not move it");
    const float up = ride(true);
    check(std::abs(up - 1) < 0.1f, "action carries one cell up, " + std::to_string(up));
    check(std::abs(ride(false) - 1) < 0.1f, "and it stays there with the player on it");
    check(std::abs(ride(true)) < 0.1f, "action again takes it down");

    s.player.place(at.x + 5, at.z, 0, s.world);
    s.movers.step(s.scene, s.world, s.combat, s.player, true);
    check(lift->height == 0 && lift->timer > 0, "action beside it does nothing");
}

// The same lift with other flags and waiting times (class fields 36 and 24).
RE_TEST_DATA(only_a_script_starts_a_lift_with_flag_4_and_one_without_waiting_time_needs_action) {
    const auto moved = [&](int flags, int wait, bool action) {
        Mission1 m(game_dir);
        for (fcop::Actor& a : m.scene.actors) {
            if (a.number != 658) continue;
            a.fields.at(36) = static_cast<std::uint8_t>(flags);
            for (std::size_t i = 24; i < 30; i += 2) {
                a.fields.at(i) = static_cast<std::uint8_t>(wait);
                a.fields.at(i + 1) = 0;
            }
        }
        Sim s(m);
        const fcop::Vec3 at = s.at(658);
        s.player.place(at.x, at.z, 0, s.world);
        for (int i = 0; i < 3; ++i) s.movers.step(s.scene, s.world, s.combat, s.player, action);
        const bool by_player = s.lift(658)->height > 0;
        if (flags == 4) {
            s.movers.order(s.scene, s.world, s.combat, 658, 82, 2);
            s.movers.step(s.scene, s.world, s.combat, s.player, false);
            check(s.lift(658)->height > 0, "flag 4: a script starts it");
        }
        return by_player;
    };
    check(!moved(4, 100, true), "flag 4: not by the player");
    check(!moved(0, 0, false), "no waiting time: not by standing on it");
    check(moved(0, 0, true), "no waiting time: by action");
    check(moved(0, 1, false), "with a waiting time it goes by itself");
}

namespace {

// A step with the actors of spawners, as the mission runs them.
void live(Sim& s) {
    s.enemies.step(s.scene, s.combat, s.player, s.world, s.triggers.spawns());
    s.step();
}

// The first actor a spawner made.
constexpr std::uint32_t copy_of(std::uint32_t spawner) {
    return spawner + 0x10000;
}

std::uint32_t model_of(const Sim& s, std::uint32_t actor) {
    for (const fcop::Instance& i : s.scene.instances)
        if (i.actor == actor) return i.model;
    return 0;
}

}  // namespace

// The sub-boss: below half its armour the saucer shields itself, flies to its last node and crashes there.
RE_TEST_DATA(the_saucer_of_mission_1_shields_itself_and_crashes_into_the_wall) {
    const Mission1 m(game_dir);
    Sim s(m);
    s.enemies.spawn_now(462, false);
    live(s);
    const std::uint32_t saucer = copy_of(462);
    check(s.combat.body(saucer) != nullptr, "the saucer is there");
    s.combat.damage(saucer, 100, s.world);
    live(s);
    check(s.combat.body(saucer)->vitals.hit_points == 900, "no shield at 900");
    s.combat.damage(saucer, 500, s.world);
    live(s);
    const fcop::Body* b = s.combat.body(saucer);
    check(b->vitals.hit_points == 250 && (b->vitals.flags & 0x80), "below 500 it shields itself at 250");
    int steps = 0;
    while (s.combat.body(saucer)->alive && steps < 5000) {
        live(s);
        ++steps;
    }
    check(!s.combat.body(saucer)->alive, "the saucer is gone after " + std::to_string(steps) + " steps");
    check(!s.combat.body(178)->alive, "and the wall it hit");
}

// The boss: the side towers lose their shield when the player is there, destroying both opens the dome and brings
// the cannon, whose blades change colour as they are hit. Destroying the cannon ends the mission.
RE_TEST_DATA(destroying_the_cannon_of_the_observatory_wins_mission_1) {
    const Mission1 m(game_dir);
    Sim s(m);
    check(s.combat.body(110)->vitals.flags & 0x80, "the towers are shielded");
    s.player.place(131.53f, -94.77f, 0, s.world);
    live(s);
    check(!(s.combat.body(110)->vitals.flags & 0x80) && !(s.combat.body(345)->vitals.flags & 0x80),
          "no longer with the player before the observatory");
    s.combat.damage(110, 10000, s.world);
    live(s);
    s.combat.damage(345, 10000, s.world);
    for (int i = 0; i < 3; ++i) live(s);
    const std::uint32_t cannon = copy_of(358), blades = copy_of(155);
    check(s.combat.body(cannon) && s.combat.body(blades), "the cannon and its blades are there");
    for (const fcop::Instance& i : s.scene.instances)
        if (i.actor == 115) check(i.track == 1, "the dome opens");
    check(s.combat.body(115)->open, "and stops no shot any more");
    check(model_of(s, blades) == 112, "blades whole");
    check(!(s.combat.body(cannon)->vitals.flags & fcop::kNoTarget), "the cannon can be locked on, as in the original");
    for (const auto& [damage, model] : {std::pair<int, std::uint32_t>{300, 113}, {200, 114}, {100, 115}}) {
        s.combat.damage(blades, damage, s.world);
        live(s);
        check(model_of(s, blades) == model, "blades turn to model " + std::to_string(model));
    }
    s.combat.damage(cannon, 10000, s.world);
    live(s);
    int steps = 0;
    while (s.triggers.outcome() == fcop::Outcome::Running && steps < 1000) {
        live(s);
        ++steps;
    }
    check(s.triggers.outcome() == fcop::Outcome::Won && steps == 225,
          "won after six seconds, " + std::to_string(steps));
}

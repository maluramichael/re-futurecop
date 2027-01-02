// The barriers of missions 1 to 4 against their real files: what the messages of their scripts do.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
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

    explicit Mission1(const std::string& game_dir, const wchar_t* map = L"M2C") {
        const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
        const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\" + map);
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

namespace {

// 0x38 to 0x3A take target, number and value from the stack: the number is the push before the last.
std::set<int> messages_of(const Mission1& m) {
    std::set<int> sent;
    const auto scan = [&](const fcop::Code& code, std::size_t start) {
        if (start >= code.size() || !code[start]) return;
        const fcop::Listing l = fcop::disassemble(code, start);
        for (std::size_t i = 2; i < l.ops.size(); ++i)
            if (l.ops[i].op >= 0x38 && l.ops[i].op <= 0x3A) sent.insert(l.ops[i - 2].value);
    };
    for (const auto& [number, actor] : m.scripts.actors) {
        for (const std::uint32_t at : actor.slot) scan(m.scripts.code, at);
        scan(actor.condition, 0);
        scan(actor.action, 0);
    }
    for (const fcop::ScriptTimer& t : m.scripts.timers) scan(m.scripts.timer_code, t.action);
    return sent;
}

}  // namespace

RE_TEST_DATA(every_message_of_mission_1_has_an_effect_or_is_listed_as_open) {
    const std::set<int> sent = messages_of(Mission1(game_dir));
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

// The running original (tools/oracle, facing at actor +0x78): the vehicles 111 and 219 look west from the start. The
// first link of 111's node is shut, its way is the other one.
RE_TEST_DATA(vehicles_of_mission_1_look_the_way_they_set_off) {
    const Mission1 m(game_dir, L"M2C");
    Sim s(m);
    s.step();
    s.enemies.step(s.scene, s.combat, s.player, s.world);
    for (const std::uint32_t number : {111u, 219u}) {
        const fcop::Enemy* e = s.enemies.find(number);
        check(e && std::abs(e->heading + 1.5707963f) < 0.02f,
              std::to_string(number) + " looks " + std::to_string(e ? e->heading : 0));
    }
}

// Mission 2, Zuma Beach (M3A).

RE_TEST_DATA(every_message_of_mission_2_has_an_effect) {
    const std::set<int> sent = messages_of(Mission1(game_dir, L"M3A"));
    const std::set<int> handled{7,  19, 30, 46, 50, 56,  60,  61,  62,  63,  64,
                                65, 75, 80, 82, 97, 100, 101, 105, 110, 124, 126};
    for (const int n : sent) check(handled.count(n), "message " + std::to_string(n) + " is not handled");
    check(sent.count(110) && sent.count(80), "the field and the doors are among them");
}

// Bit 1 of byte 0 of a node's entry shuts it until a script opens it. Read from byte 4, which no file sets, every
// node was open.
RE_TEST_DATA(nobody_drives_to_a_node_the_map_file_blocks) {
    const Mission1 m(game_dir, L"M3B");
    int shut = 0;
    for (const auto& [number, net] : m.scene.paths)
        for (const fcop::PathNode& n : net) shut += n.blocked;
    check(shut > 0, "the file blocks nodes");
    Sim s(m);
    std::map<std::uint32_t, int> heading;
    std::string wrong;
    for (int i = 0; i < 3000; ++i) {
        s.step();
        s.enemies.step(s.scene, s.combat, s.player, s.world);
        for (const fcop::Enemy& e : s.enemies.all()) {
            if (!e.path || e.to < 0) continue;
            const auto [at, first] = heading.emplace(e.actor, e.to);
            if (!first && at->second == e.to) continue;
            at->second = e.to;
            if ((*e.path)[e.to].blocked) wrong += " " + std::to_string(e.actor) + " to " + std::to_string(e.to);
        }
    }
    std::printf("     %d nodes blocked\n", shut);
    check(wrong.empty(), "driven to a blocked node:" + wrong);
}

// The low four bits of a node's height name the floor it stands on; read as a height they gave 512 cells.
RE_TEST_DATA(path_nodes_of_mission_2_stand_on_the_floors_of_the_map) {
    const Mission1 m(game_dir, L"M3A");
    check(m.scene.path_order.size() == 22 && m.scene.path_order.front() == 1, "22 nets, the first is number 1");
    int wrong = 0, nodes = 0;
    std::string where;
    for (const auto& [number, net] : m.scene.paths)
        for (const fcop::PathNode& n : net) {
            ++nodes;
            if (n.at.y < -5 || n.at.y > 5) {
                ++wrong;
                where += " " + std::to_string(number) + ": " + std::to_string(n.at.y);
            }
        }
    check(nodes > 1000 && wrong <= 2, std::to_string(wrong) + " nodes off the map's heights" + where);
    check(std::abs(m.scene.paths.at(22)[0].at.y + 827 / 512.0f) < 1e-4f, "mode 5: the value is the height itself");
}

// Scripts count the nets from 0 in the order of the file: net 0 of the script is Cnet 1.
RE_TEST_DATA(a_vehicle_of_mission_7_is_gone_at_the_end_of_its_way) {
    const Mission1 m(game_dir, L"LAX1");
    Sim s(m);
    int gone = 0;
    for (int i = 0; i < 6000; ++i) {
        live(s);
        gone = 0;
        for (const fcop::Actor& a : m.scene.actors) {
            if (a.kind != 5 || a.fields.size() < 34 || !(a.fields[33] & 0x80)) continue;
            const std::uint32_t actor = a.spawner ? copy_of(a.number) : a.number;
            const fcop::Body* body = s.combat.body(actor);
            if (!body || body->alive) continue;
            ++gone;
            check(!model_of(s, actor), "nothing of " + std::to_string(actor) + " is drawn");
        }
        if (gone) break;
    }
    check(gone > 0, "one is gone");
}

RE_TEST_DATA(scripts_count_the_path_nets_from_0) {
    Mission1 m(game_dir, L"M3A");
    check(m.scene.net(0) == &m.scene.paths.at(1) && m.scene.net(21) == &m.scene.paths.at(22), "the first and the last");
    check(!m.scene.net(22) && !m.scene.net(-1), "and none beyond");
}

RE_TEST_DATA(the_gate_of_mission_2_swings_open_when_its_generator_falls) {
    const Mission1 m(game_dir, L"M3A");
    Sim s(m);
    // Shut, a half reaches across the way (east and west), open along it.
    const auto across = [&](std::uint32_t half) {
        const fcop::Bounds& b = s.combat.body(half)->box;
        return b.high.x - b.low.x > b.high.z - b.low.z;
    };
    for (int i = 0; i < 10; ++i) s.step();
    check(across(22) && across(23), "shut while generator 91 stands");
    s.combat.damage(91, 100000, s.world);
    for (int i = 0; i < 400; ++i) s.step();
    check(!across(22) && !across(23), "both halves swung out of the way");
    const fcop::Bounds &west = s.combat.body(22)->box, &east = s.combat.body(23)->box;
    check(west.high.x < 87.75f && east.low.x > 88.25f,
          "each around its own post, to " + std::to_string(west.high.x) + " and " + std::to_string(east.low.x));
}

// Actor 284: round, 9 cells, off until message 110. Its pull grows with the square of the distance, so the middle is
// where it lets go.
RE_TEST_DATA(the_magnet_trap_of_mission_2_draws_to_its_middle_until_it_is_off) {
    const Mission1 m(game_dir, L"M3A");
    Sim s(m);
    const fcop::ForceField* f = nullptr;
    for (const fcop::ForceField& one : s.fields.all())
        if (one.actor == 284) f = &one;
    check(f && f->shape == 1 && f->radius > 9 && f->radius < 10 && f->strength > 0, "a round field that draws in");
    if (!f) return;
    const auto away = [&] { return std::hypot(s.player.x - f->at.x, s.player.z - f->at.z); };
    const auto run = [&](float from, int steps) {
        s.player.x = f->at.x + from;
        s.player.z = f->at.z;
        for (int i = 0; i < steps; ++i) s.fields.step(s.player);
        return away();
    };
    check(run(4, 100) == 4 && !s.fields.draws(), "off at the start");
    check(s.fields.order(284, 1), "message 110 turns it on");
    const float later = run(4, 100);
    check(later < 3.9f && s.fields.draws(), "it draws in, to " + std::to_string(later));
    const float last = run(4, 5000);
    check(last < 0.1f && s.player.x >= f->at.x, "to the middle and not past it, " + std::to_string(last));
    s.fields.order(284, 1);  // at rest again
    check(run(f->radius + 1, 100) == f->radius + 1, "outside it does nothing");
    check(s.fields.order(284, 0) && run(4, 100) == 4, "message 110 with 0 turns it off");
    check(!s.fields.order(91, 1), "an actor that is no field");
}

// Spawner 65, class 28: guns on the slots 3 to 6, each with hit points of its own where flag 1 says so.
RE_TEST_DATA(the_big_tank_of_mission_2_loses_its_guns_one_by_one) {
    const Mission1 m(game_dir, L"M3A");
    Sim s(m);
    s.enemies.spawn_now(65, false);
    live(s);
    const std::uint32_t tank = copy_of(65);
    const auto parts = [&] {
        int alive = 0;
        for (const fcop::Body& b : s.combat.bodies()) alive += b.actor == tank && b.part >= 0 && b.alive;
        return alive;
    };
    const auto guns = [&] {
        const fcop::Enemy* e = s.enemies.find(tank);
        return e ? static_cast<int>(e->weapons.size()) : 0;
    };
    const int before = parts(), armed = guns();
    check(before > 0 && armed > 0, "guns: " + std::to_string(armed) + ", with hit points: " + std::to_string(before));
    check(s.combat.body(tank)->vitals.hit_points == 1200, "1200 hit points on normal");
    check(s.combat.set_hit_points(tank, 100) && s.combat.body(tank)->vitals.hit_points == 100, "message 56 and 65");
    s.combat.damage(tank, 100000, s.world);
    live(s);
    check(!s.combat.body(tank) || !s.combat.body(tank)->alive, "the tank falls");
    check(parts() == 0, "and its guns with it");
}

// Mission 3, La Brea Tar Pits (M3B).

RE_TEST_DATA(every_message_of_mission_3_has_an_effect) {
    const std::set<int> sent = messages_of(Mission1(game_dir, L"M3B"));
    const std::set<int> handled{7,  19, 22, 30, 31, 32,  33,  34,  35,  38,  45,  46,  50, 51,
                                52, 56, 57, 58, 59, 60,  61,  62,  63,  64,  65,  69,  75, 80,
                                82, 83, 85, 86, 97, 100, 101, 103, 105, 110, 122, 124, 126};
    for (const int n : sent) check(handled.count(n), "message " + std::to_string(n) + " is not handled");
    check(sent.count(83) && sent.count(45) && sent.count(38),
          "the lift, the wheel and the boss's weapon are among them");
}

// Lift 250 behind the idol: it hangs still until message 83, then it goes up when the player asks for it.
RE_TEST_DATA(the_lift_of_mission_3_waits_for_its_message) {
    const Mission1 m(game_dir, L"M3B");
    Sim s(m);
    const fcop::Lift* lift = s.lift(250);
    check(lift && lift->count > 1, "a lift with stops");
    if (!lift) return;
    const float before = lift->height;
    const auto ride = [&] {
        const fcop::Vec3 at = s.at(250);
        s.player.place(at.x, at.z, 0, s.world);
        for (int i = 0; i < 400; ++i) {
            s.movers.step(s.scene, s.world, s.combat, s.player, i == 0);
            s.player.step(0, s.world, 0);
        }
        return s.lift(250)->height;
    };
    check(ride() == before, "it stands without the message");
    check(s.movers.order(s.scene, s.world, s.combat, 250, 83, 1), "it takes message 83");
    const float after = ride();
    check(std::abs(after - before) > 1,
          "then it moves, from " + std::to_string(before) + " to " + std::to_string(after));
    check(s.movers.order(s.scene, s.world, s.combat, 250, 83, 0) && ride() == after, "0 stops it again");
}

// A lift that runs by its own waiting time holds it while stopped. The maps named send message 83.
RE_TEST_DATA(a_stopped_lift_holds_its_waiting_time) {
    for (const wchar_t* map : {L"M3B", L"M1A1", L"LAX2", L"OV", L"M4A1"}) {
        const Mission1 m(game_dir, map);
        Sim s(m);
        for (const fcop::Lift& l : s.movers.lifts()) {
            if (l.waits || (l.flags & 0x05) || l.count < 2 || l.wait[l.at] <= 0) continue;
            const std::uint32_t actor = l.actor;
            const float before = l.height;
            const auto moves = [&] {
                for (int i = 0; i < 4000; ++i) {
                    s.movers.step(s.scene, s.world, s.combat, s.player, false);
                    if (s.lift(actor)->height != before) return true;
                }
                return false;
            };
            check(s.movers.order(s.scene, s.world, s.combat, actor, 83, 0) && !moves(), "0 holds it");
            check(s.movers.order(s.scene, s.world, s.combat, actor, 83, 1) && moves(), "1 lets it run again");
            return;
        }
    }
    check(false, "no lift with a waiting time of its own");
}

// Actor 26 is a wall that falls over: its box lies down.
RE_TEST_DATA(a_wall_of_mission_3_tips_over) {
    const Mission1 m(game_dir, L"M3B");
    Sim s(m);
    const fcop::Slider* wall = nullptr;
    for (const fcop::Slider& one : s.movers.sliders())
        if (one.actor == 26) wall = &one;
    check(wall && (wall->leans == 4 || wall->leans == 5) && wall->length > 0, "it leans");
    if (!wall) return;
    const auto high = [&] { return s.combat.body(26)->box.high.y - s.combat.body(26)->box.low.y; };
    const float before = high();
    check(s.movers.order(s.scene, s.world, s.combat, 26, 80, 1), "it takes message 80");
    for (int i = 0; i < 600; ++i) s.movers.step(s.scene, s.world, s.combat, s.player, false);
    check(wall->gone == wall->length, "all the way");
    check(std::abs(high() - before) > 0.2f, "from " + std::to_string(before) + " high to " + std::to_string(high()));
}

// The water wheel turns around all the time unless message 45 with 0 holds it.
RE_TEST_DATA(the_water_wheel_of_mission_3_turns) {
    const Mission1 m(game_dir, L"M3B");
    Sim s(m);
    const auto turned = [&](int steps) {
        const float before = s.enemies.find(55)->heading;
        for (int i = 0; i < steps; ++i) live(s);
        return std::abs(s.enemies.find(55)->heading - before);
    };
    check(s.enemies.find(55) && s.enemies.find(55)->spins, "actor 55 is one that spins");
    if (!s.enemies.find(55)) return;
    turned(5);
    check(turned(10) == 0, "the script of the start holds it");
    s.enemies.order(55, 45, 1);
    const float way = turned(10);
    check(std::abs(way - 10 * 8 * 2 * 2 * 3.14159265f / 4096) < 0.01f, "2 of 4096 a tick, " + std::to_string(way));
    s.enemies.order(55, 45, 0);
    check(turned(10) == 0, "message 45 with 0 holds it");
}

// The hit boxes of class 38 go along with the part of another actor.
RE_TEST_DATA(hit_boxes_of_mission_3_ride_on_actors) {
    const Mission1 m(game_dir, L"M3B");
    const std::map<std::uint32_t, std::uint32_t> rides{{453, 330}, {455, 331}, {456, 329}, {457, 39}, {458, 41},
                                                       {459, 43},  {460, 42},  {461, 44},  {462, 45}};
    std::size_t found = 0;
    for (const fcop::TriggerBox& box : m.scene.triggers) {
        if (!box.rides) continue;
        const auto one = rides.find(box.actor);
        check(one != rides.end() && one->second == box.rides,
              "box " + std::to_string(box.actor) + " rides on " + std::to_string(box.rides));
        ++found;
    }
    check(found == rides.size(), std::to_string(found) + " boxes ride");
}

// Recorded from the original (tools/oracle/scenarios/spawners.txt): the four cars come at step 188, a whole interval
// after the start. The crowd of the magnet arena waits for the walker, who is there from step 301 on: 19 soldiers come
// one after another within an interval of 1500 ticks, the last at step 496.
RE_TEST_DATA(the_crowd_of_mission_2_comes_one_after_another) {
    const Mission1 m(game_dir, L"M3A");
    Sim s(m);
    constexpr int kArrival = 301, kInterval = 188;
    std::map<std::uint32_t, int> came;
    for (int step = 1; step <= kArrival + kInterval + 1; ++step) {
        if (step == kArrival) s.player.place(82, -80, 0, s.world);  // in box 146, which sets flag 9
        live(s);
        for (const fcop::Enemy& e : s.enemies.all())
            if (e.spawner >= 0) came.emplace(e.actor & 0xffff, step);
    }
    for (const std::uint32_t car : {28, 29, 272, 282})
        check(came.count(car) && came[car] == kInterval,
              "car " + std::to_string(car) + " at " + std::to_string(came[car]));
    std::set<int> steps;
    for (const std::uint32_t one :
         {39, 42, 43, 44, 45, 81, 100, 106, 107, 108, 109, 120, 126, 132, 138, 141, 154, 155, 156}) {
        const int step = came.count(one) ? came[one] : 0;
        check(step > kArrival && step <= kArrival + kInterval + 1,
              "soldier " + std::to_string(one) + " at " + std::to_string(step));
        steps.insert(step);
    }
    check(steps.size() >= 14, "they come one by one, at " + std::to_string(steps.size()) + " different steps");
    check(!steps.empty() && *steps.rbegin() - *steps.begin() > kInterval / 2, "spread over the interval");
}

// The statues of the temple come out of spawners of class 11.
RE_TEST_DATA(spawners_of_mission_3_put_up_props) {
    const Mission1 m(game_dir, L"M3B");
    Sim s(m);
    check(!s.combat.body(copy_of(229)), "not there at the start");
    check(s.enemies.spawn_now(229, false) == 1, "the spawner hears it");
    live(s);
    const fcop::Body* b = s.combat.body(copy_of(229));
    check(b && b->alive && b->kind == 11, "the prop stands");
    check(model_of(s, copy_of(229)) == 85, "with the spawner's model");
}

// The hot ground (kinds 12 and 13) takes 8 and 16 hit points a step from the walker, the hover passes unharmed.
RE_TEST_DATA(the_ground_of_mission_3_burns) {
    const Mission1 m(game_dir, L"M3B");
    const fcop::World world(m.terrain, m.scene);
    std::map<int, int> walker, hover;
    for (int east = 0; east < 240; ++east)
        for (int north = 0; north < 160; ++north)
            for (const bool flies : {false, true}) {
                fcop::Player p;
                p.place(85 + east * 0.5f, -145 + north * 0.5f, 0, world);
                if (flies) p.start_as_hover();
                p.step(0, world, 0);
                if (p.state == fcop::State::Ground || p.state == fcop::State::Dead)
                    ++(flies ? hover : walker)[p.state == fcop::State::Dead ? -1 : p.scorched];
            }
    const auto show = [](const std::map<int, int>& all) {
        std::string out;
        for (const auto& [points, cells] : all) out += " " + std::to_string(points) + ":" + std::to_string(cells);
        return out;
    };
    check(walker.count(8) && walker.count(16) && walker.size() == 3, "8 and 16 for the walker," + show(walker));
    check(hover.size() == 1 && hover.count(0), "nothing for the hover," + show(hover));
}

// Once the script has turned them on they take hit points from whoever they touch, wherever the animation has taken
// them.
RE_TEST_DATA(the_riding_hit_boxes_of_mission_3_hurt) {
    const Mission1 m(game_dir, L"M3B");
    for (const fcop::TriggerBox& box : m.scene.triggers) {
        if (!box.rides) continue;
        const auto touch = [&](float above) {
            Sim s(m);
            // The way of the player: the switch at the sluice, then the one in front of the wheel turns them on.
            for (const std::uint32_t gate : {172u, 193u})
                for (const fcop::TriggerBox& one : m.scene.triggers) {
                    if (one.actor != gate) continue;
                    s.player.x = one.centre.x, s.player.y = one.centre.y, s.player.z = one.centre.z;
                    for (int i = 0; i < 3; ++i) s.triggers.step(s.player, s.world, {}, {}, {}, {}, i == 0);
                }
            s.combat.step(0, s.player, s.world);
            const float before = s.player.health;
            for (const fcop::Instance& i : s.scene.instances) {
                if (i.actor != box.rides) continue;
                const fcop::Model& model = s.scene.models.at(i.model);
                const int frame = fcop::shown_frame(i, model, s.triggers.machine().pointed(0) / 300.0f);
                const fcop::Vec3 at = fcop::apply(i.place, fcop::top_of(model, box.part, frame));
                s.player.x = at.x, s.player.y = at.y + above, s.player.z = at.z;
            }
            s.triggers.step(s.player, s.world, {}, {}, {}, {});
            s.combat.step(0, s.player, s.world);
            return before - s.player.health;
        };
        const std::string name = "box " + std::to_string(box.actor);
        const float taken = touch(0);
        check(box.hurts > 0 && taken > 0, name + " takes " + std::to_string(taken));
        check(touch(5) == 0, name + " leaves alone who is five cells above");
    }
}

// Mission 4, Venice Beach (OV).

namespace {

// The player goes to a trigger box and presses the action key there.
void press(Sim& s, std::uint32_t box) {
    for (const fcop::TriggerBox& one : s.scene.triggers) {
        if (one.actor != box) continue;
        s.player.x = one.centre.x, s.player.y = one.centre.y, s.player.z = one.centre.z;
        s.triggers.step(s.player, s.world, {}, {}, {}, {}, true);
        return;
    }
    check(false, "no box " + std::to_string(box));
}

int shown(const Sim& s, std::uint32_t actor) {
    int parts = 0;
    for (const fcop::Instance& i : s.scene.instances) parts += i.actor == actor && !i.hidden;
    return parts;
}

}  // namespace

RE_TEST_DATA(every_message_of_mission_4_has_an_effect) {
    const std::set<int> sent = messages_of(Mission1(game_dir, L"OV"));
    const std::set<int> handled{7,  19, 22, 30, 31,  32,  33,  34,  35,  45,  46,  50,  51, 52,
                                56, 57, 58, 59, 60,  61,  62,  63,  64,  65,  69,  70,  75, 80,
                                82, 83, 85, 97, 100, 101, 105, 110, 120, 121, 122, 124, 126};
    for (const int n : sent) check(handled.count(n), "message " + std::to_string(n) + " is not handled");
    check(sent.count(57) && sent.count(64) && sent.count(82), "sounds, the dives and the lift are among them");
}

// Ten boxes send message 60 to the team of the player: the death of who steps there.
RE_TEST_DATA(a_message_to_the_players_team_kills_in_mission_4) {
    const Mission1 m(game_dir, L"OV");
    Sim s(m);
    s.combat.step(0, s.player, s.world);
    check(s.player.health == 1, "well at the start");
    press(s, 392);
    s.combat.step(0, s.player, s.world);
    check(s.player.health == 0, "dead after box 392");
}

// The posts of a fence shoot at each other by actor number. The beam only shows, the box between them kills.
RE_TEST_DATA(the_electric_fence_of_mission_4_goes_off_with_its_switch) {
    const Mission1 m(game_dir, L"OV");
    Sim s(m);
    const auto off = [&](std::uint32_t post) {
        const fcop::Enemy* e = s.enemies.find(post);
        return !e || e->weapons.empty() || e->weapons[0].off;
    };
    const fcop::Enemy* post = s.enemies.find(653);
    check(post && post->weapons.size() == 1 && post->weapons[0].at_actor == 655, "post 653 aims at 655");
    check(!off(653) && !off(655), "on at the start");
    s.player.x = 200, s.player.z = -86;
    for (int i = 0; i < 60; ++i) {
        s.enemies.step(s.scene, s.combat, s.player, s.world, {});
        s.combat.step(0, s.player, s.world);
    }
    check(s.player.health == 1, "the beams do not hurt who stands by");
    press(s, 437);
    check(off(653) && off(655), "switch 437 turns it off");
}

RE_TEST_DATA(scenery_of_mission_4_waits_out_of_sight_for_its_switch) {
    const Mission1 m(game_dir, L"OV");
    Sim s(m);
    check(shown(s, 534) == 0 && shown(s, 543) == 0, "534 to 543 are hidden at the start");
    press(s, 532);
    check(shown(s, 534) > 0 && shown(s, 543) > 0, "switch 532 shows them");
}

// Message 57 changes the sound an actor makes all the time, 0 ends it.
RE_TEST_DATA(a_switch_of_mission_4_silences_the_fences) {
    const Mission1 m(game_dir, L"OV");
    Sim s(m);
    s.triggers.take_sounds();
    press(s, 448);
    const std::map<std::uint32_t, int> sounds = s.triggers.take_sounds();
    check(!sounds.empty(), std::to_string(sounds.size()) + " actors of team 4 hear it");
    for (const auto& [actor, code] : sounds) check(code == 0, "actor " + std::to_string(actor) + " falls silent");
    check(s.triggers.take_sounds().empty(), "told once");
}

// Lift 467 belongs to a spawner: nobody can stand on it before box 462 has set it off.
RE_TEST_DATA(a_lift_of_mission_4_steps_in_when_its_spawner_is_set_off) {
    const Mission1 m(game_dir, L"OV");
    Sim s(m);
    check(s.lift(467) && s.lift(467)->waits && shown(s, 467) == 0, "not there at the start");
    press(s, 462);
    s.movers.step(s.scene, s.world, s.combat, s.player, false);
    check(!s.lift(467)->waits && shown(s, 467) > 0, "there after box 462");
    const fcop::Vec3 at = s.at(467);
    fcop::World::Floor under;
    check(s.world.floor(at.x, at.z, 9, under) && std::abs(under.height - at.y) < 0.6f, "and one can stand on it");
}

RE_TEST_DATA(a_station_of_mission_4_steps_in_when_its_wall_falls) {
    const Mission1 m(game_dir, L"OV");
    Sim s(m);
    const auto waits = [&] {
        for (const fcop::Actor& a : s.scene.actors)
            if (a.number == 94) return a.disabled;
        return false;
    };
    check(waits(), "station 94 waits");
    s.combat.damage(27, 10000, s.world);
    live(s);
    check(!waits(), "until prop 27 falls");
}

// The submarine sails its lap forever. Boxes on the way let it dive and rise, and only up there it can be locked on.
RE_TEST_DATA(the_boss_of_mission_4_dives_out_of_reach) {
    const Mission1 m(game_dir, L"OV");
    Sim s(m);
    const std::uint32_t boss = copy_of(455);
    press(s, 116);
    for (int i = 0; i < 200 && !s.combat.body(boss); ++i) live(s);
    check(s.combat.body(boss) != nullptr, "switch 116 brings it");
    if (!s.combat.body(boss)) return;
    int up = 0, down = 0;
    float high = -9, low = 9;
    bool hit = false;
    for (int i = 0; i < 6000; ++i) {
        live(s);
        const fcop::Body* b = s.combat.body(boss);
        const bool reach = !(b->vitals.flags & fcop::kNoTarget);
        // The first hit sends it off from the casino.
        if (reach && !hit) s.combat.damage(boss, 100, s.world), hit = true;
        ++(reach ? up : down);
        high = std::max(high, b->centre().y), low = std::min(low, b->centre().y);
    }
    check(hit && up > 500 && down > 500,
          "in reach for " + std::to_string(up) + " steps, out of it for " + std::to_string(down));
    check(high - low > 1, "it dives, from " + std::to_string(high) + " to " + std::to_string(low));
}

// In the running original (tools/oracle/scenarios/venice.txt) the submarine waits at the quay with all 5000 points
// until the player shoots it, 160 steps after he came aboard, and then carries him along; he takes hits meanwhile. Its
// floor is at -1.531 at its middle, where it still leans a little: read as a hover, half a cell over it. Later a shell
// of its own mortar, which comes down on the player, may scratch it: here in step 172.
RE_TEST_DATA(the_walker_stands_on_the_submarine_of_mission_4_and_rides_along) {
    const Mission1 m(game_dir, L"OV");
    Sim s(m);
    const std::uint32_t boss = copy_of(455);
    press(s, 116);
    const auto fight = [&] {
        live(s);
        s.combat.step(0, s.player, s.world);
    };
    for (int i = 0; i < 600; ++i) fight();
    s.enemies.pose(s.scene);
    const fcop::Vec3 up = s.at(boss);
    check(std::abs(up.y + 2.5f) < 0.05f, "up at the quay, at " + std::to_string(up.y));
    s.player.place(up.x, up.z, 0, s.world);
    check(s.player.on == boss && std::abs(s.player.y + 1.531f) < 0.05f, "on its deck at " + std::to_string(s.player.y));
    const auto ride = [&] {
        s.player.step(0, s.world);
        fight();
    };
    for (int i = 0; i < 160; ++i) {
        ride();
        const fcop::Body* hull = s.combat.body(boss);
        if (!hull || hull->vitals.hit_points != 5000) {
            check(false, "submarine lost hit points at step " + std::to_string(i + 1));
            return;
        }
        const fcop::Vec3 at = hull->at;
        if (s.player.on != boss || std::hypot(at.x - up.x, at.y - up.y, at.z - up.z) > 0.01f) {
            check(false, "walker left the deck or submarine left the quay at step " + std::to_string(i + 1));
            return;
        }
    }
    check(s.player.health < 1, "the walker takes fire on deck");
    check(s.player.state == fcop::State::Ground, "standing still on it");
    const float off_x = s.player.x - up.x, off_z = s.player.z - up.z;
    check(std::hypot(off_x, off_z) < 0.1f, "not pushed off by its boxes");
    s.combat.damage(boss, 100, s.world);
    for (int i = 0; i < 150; ++i) ride();
    s.enemies.pose(s.scene);
    const fcop::Vec3 now = s.at(boss);
    check(std::hypot(now.x - up.x, now.z - up.z) > 3, "it has sailed off");
    check(s.player.on == boss && std::hypot(s.player.x - now.x, s.player.z - now.z) < 0.5f,
          "the walker with it, " + std::to_string(std::hypot(s.player.x - now.x, s.player.z - now.z)) + " cells off");
}

// Both halves of a drawbridge stand up over the canal. Lowered they are the floor the walker crosses it on.
RE_TEST_DATA(a_drawbridge_of_mission_4_carries_the_walker_once_it_is_down) {
    const Mission1 m(game_dir, L"OV");
    Sim s(m);
    const auto height = [&](float x) {
        fcop::World::Floor under;
        return s.world.floor(x, -86, 9, under) ? under.height : -9.0f;
    };
    check(height(184.6f) < -2 && height(185.4f) < -2, "water under the raised bridge");
    press(s, 359);
    for (int i = 0; i < 200; ++i) s.movers.step(s.scene, s.world, s.combat, s.player, false);
    for (const float x : {184.6f, 185.4f})
        check(std::abs(height(x) + 1) < 0.3f, "a floor between the banks, at " + std::to_string(height(x)));
}

// Mission 5, Hell's Gate Prison (M1A1).

RE_TEST_DATA(every_message_of_mission_5_has_an_effect_or_is_listed_as_open) {
    const std::set<int> sent = messages_of(Mission1(game_dir, L"M1A1"));
    // With an effect, and open in docs/formate.md.
    const std::set<int> handled{7,  19, 22, 30, 31,  32,  33,  34,  35,  38,  45,  46,  50,  51, 52,
                                56, 57, 58, 59, 60,  61,  62,  63,  64,  65,  69,  70,  75,  80, 82,
                                83, 85, 86, 97, 100, 101, 103, 105, 110, 120, 121, 122, 124, 126},
        open{91};
    for (const int n : sent)
        check(handled.count(n) || open.count(n), "message " + std::to_string(n) + " is neither handled nor listed");
    check(sent.count(91) && sent.count(82), "the warden's call and the lifts are among them");
}

// A path mover (class 5) whose record names a track of its model (class field 54) plays it before it is destroyed, with
// the effect of the fall from its damage table: act189 of M3B.
RE_TEST_DATA(a_shot_vehicle_plays_its_death_track_before_it_is_destroyed) {
    for (const wchar_t* map : {L"M1A1", L"M3B", L"LAX1"}) {
        const Mission1 m(game_dir, map);
        int named = 0;
        for (const fcop::Actor& a : m.scene.actors) {
            if (a.kind != 5 || a.u8(54) == 255 || a.slots.empty() || a.slots[0].type != "Cobj") continue;
            const auto model = m.scene.models.find(a.slots[0].number);
            if (model == m.scene.models.end() || model->second.tracks.empty()) continue;
            ++named;
            check(fcop::falls(m.scene, a).size() == 1, "act" + std::to_string(a.number) + " has a track that ends");
        }
        check(named > 0, "vehicles with a death track");
    }

    const Mission1 m(game_dir, L"M3B");
    Sim s(m);
    s.combat.take_events();
    s.combat.damage(189, 30000, s.world);
    const auto events = s.combat.take_events();
    check(events.size() == 1 && events[0].column == fcop::kFalls && events[0].table == 110, "the effect of the fall");
    const fcop::Body* body = s.combat.body(189);
    check(!body->alive && body->falling && s.combat.take_destroyed().empty(), "falling, not destroyed");
    s.enemies.step(s.scene, s.combat, s.player, s.world);
    for (const fcop::Instance& i : s.scene.instances)
        if (i.actor == 189) check(i.track == 64, "shows track " + std::to_string(i.track));
    int steps = 1;
    for (; body->falling && steps < 400; ++steps) s.enemies.step(s.scene, s.combat, s.player, s.world);
    const auto gone = s.combat.take_destroyed();
    check(gone.size() == 1 && gone[0] == 189, "destroyed once, after " + std::to_string(steps) + " steps");
}

// The numbers were read at the running original: actor +0x68, 8192 to a cell, which its effects take their size from.
RE_TEST_DATA(effect_sizes_count_from_the_radius_of_the_model) {
    const Mission1 third(game_dir, L"M3B"), second(game_dir, L"M3A");
    const auto units = [](const Mission1& m, std::uint32_t actor) {
        return static_cast<int>(std::lround(fcop::model_radius(m.scene, m.scene.instances, actor) * 8192));
    };
    check(units(third, 346) == 8416, "the idol: " + std::to_string(units(third, 346)));
    check(units(second, 58) == 11408, "a generator: " + std::to_string(units(second, 58)));
    check(units(second, 140) == 7536, "another one: " + std::to_string(units(second, 140)));
}

namespace {

const fcop::Enemy* first_copy(const Sim& sim, std::uint32_t spawner) {
    for (const fcop::Enemy& e : sim.enemies.all())
        if (e.actor >= 0x10000 && (e.actor & 0xFFFF) == spawner) return &e;
    return nullptr;
}

}  // namespace

// Class 9 in the campaign. The numbers of actor 187 of LAX1 are those of the original in the oracle (mission 7): it
// comes in 1.76 cells over the floor under its start point, which is random (3.26 high in the run measured), and
// flies 4 cells a second, less the more it climbs.
RE_TEST_DATA(aircraft_of_the_campaign_fly) {
    const Mission1 m(game_dir, L"LAX1");
    Sim sim(m);
    const auto script = sim.triggers.spawns();
    const auto step = [&] { sim.enemies.step(sim.scene, sim.combat, sim.player, sim.world, script); };
    const fcop::Enemy* found = nullptr;
    for (int i = 0; i < 300 && !found; ++i) {
        step();
        found = first_copy(sim, 187);
    }
    check(found != nullptr, "the spawner 187 made one");
    if (!found) return;
    const std::uint32_t who = found->actor;
    fcop::World::Floor under;
    sim.world.floor(found->at.x, found->at.z, 100.0f, under);
    const float above = found->at.y - under.height;
    check(std::abs(above - 1.76f) < 0.05f, "it starts " + std::to_string(above) + " over the floor");
    const fcop::Vec3 body = sim.combat.body(who)->centre();
    const float apart[] = {body.x - found->at.x, body.y - found->at.y, body.z - found->at.z};

    float flown = 0, turned = 0;
    fcop::Vec3 before = found->at;
    float heading = found->heading;
    constexpr int kSteps = 750;  // 20 s
    for (int i = 0; i < kSteps; ++i) {
        step();
        const fcop::Enemy* e = sim.enemies.find(who);
        flown += std::hypot(e->at.x - before.x, e->at.z - before.z);
        turned = std::max(turned, std::abs(std::remainder(e->heading - heading, 6.2831853f)));
        before = e->at;
        heading = e->heading;
    }
    const float speed = flown / (kSteps * 8 / 300.0f);
    check(speed > 3.4f && speed <= 4, "cells a second: " + std::to_string(speed));
    check(turned > 0.04f && turned < 0.1f, "most it turns in a step: " + std::to_string(turned));
    // Home is at 122.09 east and 184.66 south, it gives up a chase 20 cells from there.
    check(std::abs(before.x - 122.09f) < 25 && std::abs(before.z + 184.66f) < 25, "it stays around home");
    const fcop::Vec3 now = sim.combat.body(who)->centre();
    check(std::abs(now.x - before.x - apart[0]) < 0.01f && std::abs(now.y - before.y - apart[1]) < 0.01f &&
              std::abs(now.z - before.z - apart[2]) < 0.01f,
          "its hit box went along");
}

// Flag 8: it starts where fields 60 and 62 say, not at its spawner (OV 456 stands 13 cells north of that).
RE_TEST_DATA(aircraft_with_a_place_of_its_own_starts_there) {
    const Mission1 m(game_dir, L"OV");
    Sim sim(m);
    sim.enemies.spawn_now(456, false);
    sim.enemies.step(sim.scene, sim.combat, sim.player, sim.world);
    const fcop::Enemy* e = first_copy(sim, 456);
    check(e != nullptr, "the spawner 456 made one");
    if (!e) return;
    check(std::hypot(e->at.x - 76.06f, e->at.z + 100.75f) < 0.2f,
          "at " + std::to_string(e->at.x) + " " + std::to_string(e->at.z));
    const fcop::Vec3 body = sim.combat.body(e->actor)->centre();
    check(std::hypot(body.x - e->at.x, body.z - e->at.z) < 0.5f, "its hit box with it");
}

namespace {

// A crash, from the deadly hit to the step that destroys the aircraft.
struct Crash {
    std::uint32_t actor = 0;
    int steps = 0;                      // of the fall
    float high = 0;                     // over the ground when it was hit
    float over = 0;                     // and when it was destroyed
    float fastest = 0;                  // downwards, cells in a step
    int points_before = 0, points = 0;  // of the player, in the last step of the fall and after the next
};

// Shoots an aircraft that flies and lets it fall. What is destroyed goes to the scripts, as in the game.
Crash shoot_down(Sim& sim, std::uint32_t actor) {
    Crash out;
    out.actor = actor;
    // Looked up anew each time: a spawner may move them in memory.
    const auto at = [&] { return sim.enemies.find(actor)->at; };
    const auto body = [&]() -> const fcop::Body& { return *sim.combat.body(actor); };
    out.high = at().y - sim.world.ground_height(at());
    sim.combat.take_events();
    sim.combat.take_destroyed();
    sim.combat.damage(actor, 30000, sim.world);
    if (!body().falling) return out;
    check(!body().alive && sim.combat.take_events().empty() && sim.combat.take_destroyed().empty(),
          "nothing shows and nothing is destroyed while it falls");
    for (; out.steps < 1000 && body().falling; ++out.steps) {
        const float before = at().y;
        out.points_before = sim.triggers.machine().variable(25);
        sim.enemies.step(sim.scene, sim.combat, sim.player, sim.world);
        out.fastest = std::max(out.fastest, before - at().y);
        const std::vector<std::uint32_t> gone = sim.combat.take_destroyed();
        const bool destroyed = std::find(gone.begin(), gone.end(), actor) != gone.end();
        check(destroyed != body().falling, "destroyed on the ground and not before");
        sim.triggers.step(sim.player, sim.world, {}, gone, {}, {});
        out.points = sim.triggers.machine().variable(25);
    }
    out.over = at().y - sim.world.ground_height(at()) - body().radius / 2;
    const std::vector<fcop::EffectEvent> events = sim.combat.take_events();
    check(std::any_of(events.begin(), events.end(), [&](const auto& v) { return v.actor == actor && v.column == 0; }),
          "its explosion shows where it hit the ground");
    return out;
}

}  // namespace

// Program (0x420240, 0x420700): 10 of 16 aircraft fall to the ground before they are destroyed.
RE_TEST_DATA(a_shot_aircraft_crashes_before_it_is_destroyed) {
    const Mission1 m(game_dir, L"ConFt");
    Sim sim(m);
    std::uint32_t spawner = 0;  // a chopper of the other side, one point for the player by its removal script
    for (const fcop::Actor& a : m.scene.actors)
        if (!spawner && a.kind == 9 && a.spawner && fcop::vitals(a).team == 2 && a.u8(9) != 4) spawner = a.number;
    check(spawner != 0, "a chopper of the other side");
    if (!spawner) return;
    constexpr int kShot = 20;
    int crashed = 0;
    for (std::uint32_t n = 1; n <= kShot; ++n) {
        sim.enemies.spawn_now(spawner, false);
        for (int i = 0; i < 20; ++i) sim.enemies.step(sim.scene, sim.combat, sim.player, sim.world);
        const std::uint32_t actor = spawner + 0x10000 * n;
        check(sim.enemies.find(actor) != nullptr, "copy " + std::to_string(n));
        if (!sim.enemies.find(actor)) return;
        const Crash c = shoot_down(sim, actor);
        if (!c.steps) continue;
        ++crashed;
        const std::string who = "copy " + std::to_string(n) + ": ";
        check(c.high > 1 && c.steps > 10 && c.steps < 300,
              who + std::to_string(c.steps) + " steps down from " + std::to_string(c.high));
        check(c.over <= 0 && c.over > -c.fastest - 0.01f, who + "ends on the ground, " + std::to_string(c.over));
        check(c.points == c.points_before + 1, who + "its removal script runs when it hits the ground");
    }
    check(crashed >= 7 && crashed <= 18, std::to_string(crashed) + " of 20 crash");
}

// Sky Captain always crashes, and its time until it is back counts from the ground.
RE_TEST_DATA(sky_captain_always_crashes) {
    const Mission1 m(game_dir, L"ConFt");
    Sim sim(m);
    fcop::Supplies supplies(sim.scene);
    fcop::ScriptMachine& variables = sim.triggers.machine();
    sim.enemies.muster(sim.combat, sim.player, variables);
    std::uint32_t captain = 0;
    for (const fcop::Enemy& e : sim.enemies.all())
        if (e.lead.on) captain = e.actor;
    check(captain != 0, "Sky Captain is there");
    if (!captain) return;
    const auto step = [&] {
        sim.enemies.command(sim.scene, sim.combat, sim.player, variables, supplies);
        sim.enemies.step(sim.scene, sim.combat, sim.player, sim.world);
    };
    for (int life = 0; life < 4; ++life) {
        for (int i = 0; i < 100; ++i) step();
        const Crash c = shoot_down(sim, captain);
        check(c.steps > 10 && c.over <= 0, "falls in life " + std::to_string(life) + ", " + std::to_string(c.steps));
        check(c.points == c.points_before + 10, "ten points when it hits the ground");
        int away = 0;
        for (; away < 1000 && !sim.combat.body(captain)->alive; ++away) step();
        const int level = sim.enemies.find(captain)->lead.mind.level;
        check(std::abs(away * 8 - (14 - level) * 150) <= 16, "back after " + std::to_string(away) + " steps");
        check(!sim.enemies.find(captain)->flight.crashes, "and flies");
    }
}

// Mission 6, Studio City (Un).

RE_TEST_DATA(every_message_of_mission_6_has_an_effect) {
    const std::set<int> sent = messages_of(Mission1(game_dir, L"Un"));
    const std::set<int> handled{19, 30, 46, 56, 58, 60, 61, 62, 70, 75, 80, 82, 83, 105, 126};
    for (const int n : sent) check(handled.count(n), "message " + std::to_string(n) + " is not handled");
    check(sent.count(60) && sent.count(80) && sent.count(83), "the lifts and the barriers are among them");
}

RE_TEST_DATA(a_teleporter_of_mission_6_sends_the_walker_across_the_lava) {
    const Mission1 m(game_dir, L"Un");
    Sim s(m);
    fcop::Vec3 to;
    press(s, 31);
    check(s.triggers.take_sent(to) && std::abs(to.x - 86.9f) < 0.2f && std::abs(to.z + 135) < 0.2f,
          "to the tower of switch 78, at " + std::to_string(to.x) + " " + std::to_string(to.z));
    check(!s.triggers.take_sent(to), "once");
    // The main teleporter is one a script sets off.
    press(s, 58);
    check(!s.triggers.take_sent(to), "not there yet");
    s.triggers.post(0x3C, 58, 70, 1);
    press(s, 58);
    check(s.triggers.take_sent(to) && std::abs(to.x - 119.1f) < 0.2f && std::abs(to.z + 104.1f) < 0.2f,
          "into the room of the four switches, at " + std::to_string(to.x) + " " + std::to_string(to.z));
}

RE_TEST_DATA(the_posts_at_the_castle_switches_of_mission_6_fire_straight_ahead) {
    const Mission1 m(game_dir, L"Un");
    Sim s(m);
    int posts = 0;
    for (const fcop::Enemy& e : s.enemies.all())
        for (const fcop::EnemyWeapon& w : e.weapons) posts += w.ahead;
    check(posts == 6, "two at each switch: " + std::to_string(posts));
    // The box before the castle switches them on. They shoot north, a lane on each side of the switch: here the
    // walker stands in the western one of the switch farthest from the gate.
    press(s, 162);
    s.player.x = 159.56f, s.player.y = 0, s.player.z = -139.0f;
    for (int i = 0; i < 300 && s.player.health == 1; ++i) {
        s.step();
        s.enemies.step(s.scene, s.combat, s.player, s.world);
        s.combat.step(0, s.player, s.world);
    }
    check(s.player.health < 1, "their shots hit the walker");
}

// Mission 8, Long Beach (M4A1).

// beach.txt, shot pit: the original starts as a hover. The walker stands half a cell lower after transforming.
RE_TEST_DATA(the_hover_and_walker_rest_on_the_south_side_of_the_long_beach_pit_edge) {
    const Mission1 m(game_dir, L"M4A1");
    Sim s(m);
    s.player.place(80, -147, 0, s.world);
    s.player.start_as_hover();
    for (int i = 0; i < 120; ++i) s.player.step(0, s.world);
    check(std::abs(s.player.y + 2.1875f) < 0.05f, "hover height " + std::to_string(s.player.y));
    s.player.step(fcop::kTransform, s.world);
    for (int i = 0; i < 100; ++i) s.player.step(0, s.world);
    check(std::abs(s.player.y + 2.6875f) < 0.05f, "walker height " + std::to_string(s.player.y));
    s.player.place(80, -147 + 1 / 8192.0f, 0, s.world);
    check(std::abs(s.player.y + 3.59375f) < 0.05f, "one unit north of the edge");
}

RE_TEST_DATA(every_message_of_mission_8_has_an_effect) {
    const std::set<int> sent = messages_of(Mission1(game_dir, L"M4A1"));
    const std::set<int> handled{2, 7, 19, 30, 45, 46, 57, 64, 85, 60, 61, 62, 70, 75, 80, 82, 83, 97, 105, 124, 126};
    for (const int n : sent) check(handled.count(n), "message " + std::to_string(n) + " is not handled");
    check(sent.count(2), "the message that sends a vehicle after the walker is among them");
}

// Box 265 tells group 30 to go and to fire. The turret 113 is in it and stands: that is no message the engine misses.
RE_TEST_DATA(a_turret_of_mission_8_that_is_told_to_go_stays_where_it_is) {
    const Mission1 m(game_dir, L"M4A1");
    Sim s(m);
    const fcop::Vec3 before = s.at(113);
    press(s, 265);
    s.step();
    check(s.triggers.unhandled().empty(), "both messages are known");
    check(s.at(113).x == before.x && s.at(113).z == before.z, "it stands where it stood");
}

// A script asks for a sound by writing its number into the fourth pointed variable.
RE_TEST_DATA(a_box_of_mission_8_asks_for_a_sound_once) {
    const Mission1 m(game_dir, L"M4A1");
    Sim s(m);
    check(s.triggers.take_cue() == 0, "no sound at the start");
    press(s, 76);
    check(s.triggers.take_cue() == 94, "sound 94 of the first switch");
    check(s.triggers.take_cue() == 0, "once");
}

// Actor 66 sends message 2 value 1 to actor 250 when it is destroyed: 250 heads for the walker at every junction.
RE_TEST_DATA(a_vehicle_of_mission_8_comes_after_the_walker) {
    const Mission1 m(game_dir, L"M4A1");
    const auto distance = [&](bool hunt) {
        Sim s(m);
        s.player.x = 69, s.player.z = -161;  // beside a crossing of its net
        if (hunt) s.triggers.post(0x38, 250, 2, 1);
        constexpr int kSteps = 6000;  // it keeps a third of its speed in turns, so it takes a while to get around
        float sum = 0;
        for (int i = 0; i < kSteps; ++i) {
            live(s);
            const fcop::Enemy* e = s.enemies.find(250);
            if (e) sum += std::hypot(e->at.x - s.player.x, e->at.z - s.player.z);
        }
        return sum / kSteps;
    };
    const float alone = distance(false), hunting = distance(true);
    check(alone > 14, "on its own it drives all over the net: " + std::to_string(alone));
    check(hunting < 8, "after the walker it stays around it: " + std::to_string(hunting));
}

#include <algorithm>
#include <string>
#include <vector>

#include "data/actors.h"
#include "data/mission_file.h"
#include "data/scene.h"
#include "data/scripts.h"
#include "data/terrain.h"
#include "re/test.h"
#include "sim/script.h"
#include "sim/triggers.h"
#include "support.h"

using re::test::check;

namespace {

constexpr std::uint8_t kEnd = 0x00;
std::uint8_t small(int v) {
    return static_cast<std::uint8_t>(0x80 | v);
}

struct Asked {
    int op, a, b, c;
};

struct Machine {
    std::vector<Asked> asked;
    fcop::ScriptMachine vm;
    Machine()
        : vm(
              [this](int op, int a, int b, int c) {
                  asked.push_back({op, a, b, c});
                  return 1;
              },
              1) {}
    int run(const fcop::Code& code, int self = 0, int argument = 0, int id = -1) {
        return vm.run(code, 0, self, argument, id);
    }
};

}  // namespace

RE_TEST(script_machine_calculates_and_remembers) {
    Machine m;
    check(m.run({kEnd}) == 1, "an empty script is true");
    check(m.run({small(7), small(3), 0x28, kEnd}) == 4, "7 - 3");
    check(m.run({small(2), small(3), 0x25, kEnd}) == 1 && m.run({small(2), small(3), 0x23, kEnd}) == 0,
          "comparisons read in the order written: 2 is less than 3");
    check(m.run({0x01, 4, 0x02, 0, 0x27, kEnd}) == 123, "-5 + 128");
    check(m.run({0x03, 1, 0, kEnd}) == 256 && m.run({0x04, 0, 1, 0, 0, kEnd}) == 65536, "wide numbers");
    // var[17] = 9; var[17] -= 4 (the operation leaves the index)
    check(m.run({small(9), small(17), 0x1D, small(4), small(17), 0x34, kEnd}) == 17 && m.vm.variable(17) == 5,
          "variables");
    m.run({small(3), small(2), 0x1F, small(5), small(2), 0x20, kEnd});
    check(m.run({small(2), 0x12, kEnd}) == 3 && m.vm.flag(2) == 5, "timer and flag");
    m.vm.tick(8);
    check(m.run({small(2), 0x12, kEnd}) == 1, "the timer runs down");
    m.vm.tick(8);
    check(m.run({small(2), 0x12, kEnd}) == 0, "and stops at zero");
    // if 0: jump over "push 5", else: push 5; push 6
    check(m.run({small(0), 0x14, 2, small(5), small(6), kEnd}) == 6, "jump if zero");
    check(m.run({0x05, kEnd}, 0, 42) == 42, "argument");
    check(m.run({small(0), 0x27, kEnd}, 0, 0, 7) == 7, "the other actor is on the stack from the start");
    check(m.asked.empty() && m.vm.take_errors().empty(), "nothing asked, nothing wrong");
}

RE_TEST(script_machine_asks_the_world_and_reports_what_it_does_not_know) {
    Machine m;
    // 0 19 1 msg: message 19 with value 1 to itself. 61 70 1 spawner. 3 radio.
    m.run({small(0), small(19), small(1), 0x38, small(61), small(70), small(1), 0x3C, small(3), 0x0C, kEnd}, 585);
    check(m.asked.size() == 3, "three things asked");
    if (m.asked.size() == 3) {
        check(m.asked[0].op == 0x38 && m.asked[0].a == 585 && m.asked[0].b == 19 && m.asked[0].c == 1, "message");
        check(m.asked[1].op == 0x3C && m.asked[1].a == 61 && m.asked[1].b == 70 && m.asked[1].c == 1, "spawner");
        check(m.asked[2].op == 0x0C && m.asked[2].a == 3, "radio");
    }
    check(m.run({0x07, kEnd}) == 0, "an unknown opcode stops the script");
    const std::vector<std::string> errors = m.vm.take_errors();
    check(errors.size() == 1 && errors[0] == "unknown script opcode 7 at 0", "and is reported by number");
    check(fcop::disassemble({small(1), 0x07, kEnd}, 0).error == "unknown script opcode 7 at 1", "also in a listing");
    check(!fcop::disassemble({small(1)}, 0).error.empty(), "a script has to end");
}

RE_TEST(a_listing_goes_past_an_end_byte_that_a_jump_leads_over) {
    // if not: jump to the second branch; first branch ends the script itself.
    const fcop::Listing l = fcop::disassemble({small(1), 0x14, 3, small(2), kEnd, small(3), kEnd, small(9)}, 0);
    check(l.error.empty() && l.ops.size() == 6 && l.ops.back().op == 0, "both branches, nothing after them");
}

namespace {

// 64x64 flat cells: the player, one trigger box at (20, -32) and a spawner that waits.
struct Ground {
    fcop::Terrain terrain;
    fcop::Scene scene;
    fcop::MissionScripts scripts;

    Ground() {
        terrain.width = terrain.depth = 64;
        fcop::GroundFace f;
        f.corners = 4;
        f.v[0] = {0, 0, -64};
        f.v[1] = {64, 0, -64};
        f.v[2] = {64, 0, 0};
        f.v[3] = {0, 0, 0};
        terrain.ground.push_back(f);
        fcop::Actor player;
        player.number = 1;
        player.kind = 1;
        player.fields.assign(64, 0);
        scene.actors.push_back(player);
        scripts.radio = {"hello"};
    }
    fcop::Actor& trigger(std::uint32_t number, int flags, const fcop::Code& code) {
        fcop::Actor a;
        a.number = number;
        a.kind = 95;
        a.fields.assign(16, 0);
        scene.actors.push_back(a);
        scene.triggers.push_back({number, {20, 0, -32}, {1, 1, 1}, flags, -1});
        // Offset 0 is the empty script of every slot without one.
        if (scripts.code.empty()) scripts.code = {kEnd};
        scripts.actors[number].slot = {static_cast<std::uint32_t>(scripts.code.size()), 0, 0};
        scripts.code.insert(scripts.code.end(), code.begin(), code.end());
        return scene.actors.back();
    }
};

struct Run {
    std::vector<fcop::SpeechClip> clips;
    fcop::Triggers triggers;
    fcop::Enemies enemies;
    fcop::World world;
    fcop::Combat combat;
    fcop::Movers movers;
    fcop::ForceFields fields;
    fcop::Radio radio;
    fcop::Player player;

    static fcop::Scene& loaded(Ground& g, fcop::Triggers& t) {
        t.load(g.scene);
        return g.scene;
    }
    explicit Run(Ground& g)
        : clips{{"hello"}},
          triggers(g.scripts, 1),
          enemies(loaded(g, triggers)),
          world(g.terrain, g.scene),
          combat(g.scene),
          movers(g.scene, world, combat),
          fields(g.scene),
          radio(clips) {
        triggers.start(g.scene, combat, enemies, movers, fields, radio);
    }
    void step(float x, bool action = false) {
        player.place(x, -32, 0, world);
        triggers.step(player, world, {}, {}, {}, {}, action);
    }
};

}  // namespace

// A mission without Precinct Assault's definitions: the scripts still see one player.
RE_TEST(every_mission_has_one_player) {
    Ground g;
    Run r(g);
    check(r.triggers.machine().variable(3) == 1, "variable 3");
}

RE_TEST(a_trigger_box_fires_on_stepping_in) {
    Ground g;
    // var[20] += 1, then message 102 (value 1, which the engine does not know) to the player and 61 to nobody
    g.trigger(
        2, 0,
        {small(1), small(20), 0x30, small(1), small(102), small(1), 0x38, small(9), small(61), small(1), 0x38, kEnd});
    g.trigger(3, fcop::kBoxStays, {small(1), small(21), 0x30, kEnd});
    g.trigger(4, fcop::kBoxOff, {small(0), 0x0C, kEnd});
    Run r(g);
    r.step(5);
    check(r.triggers.machine().variable(20) == 0 && r.triggers.take_log().empty(), "nobody in");
    r.step(20);
    r.step(20);
    check(r.triggers.machine().variable(20) == 1, "a box fires once");
    check(r.triggers.machine().variable(21) == 2, "one that stays fires every step");
    check(r.radio.idle(), "one that is off stays quiet");
    const auto& unhandled = r.triggers.unhandled();
    check(unhandled.size() == 1 && unhandled[0].to == 1 && unhandled[0].message == 102 && unhandled[0].value == 1,
          "the message without effect is kept");
    const std::vector<std::string> log = r.triggers.take_log();
    check(std::count(log.begin(), log.end(), "trigger box 2 entered by 1") == 1 &&
              std::count(log.begin(), log.end(), "unhandled message 102 value 1 to 1") == 1 &&
              std::count(log.begin(), log.end(), "message 61 to 9: nobody there") == 1,
          "all three are said");
}

RE_TEST(a_script_switches_a_box_on_and_loads_only_what_its_condition_allows) {
    Ground g;
    // Switches box 4 on.
    g.trigger(2, 0, {small(4), small(124), small(1), 0x38, kEnd});
    g.trigger(4, fcop::kBoxOff, {small(0), 0x0C, kEnd});
    // Condition: var[0] == 1, which a new game does not have.
    g.trigger(5, fcop::kBoxStays, {small(1), small(22), 0x30, kEnd});
    g.scripts.actors[5].condition = {small(0), 0x10, small(1), 0x21, kEnd};
    Run r(g);
    check(g.scene.triggers.size() == 2 && g.scene.actors.size() == 3, "the third box never comes to be");
    r.step(20);
    check(!r.radio.idle(), "box 4 was switched on and fired in the same step");
    check(r.triggers.machine().variable(22) == 0, "no script of an actor that is not there");
}

RE_TEST(timed_events_repeat_as_often_as_said) {
    Ground g;
    g.scripts.timer_code = {kEnd, small(1), small(23), 0x30, kEnd};
    g.scripts.timers = {{2, 20, true, 0, 1}};  // twice, every 20 ticks
    Run r(g);
    for (int i = 0; i < 20; ++i) r.step(5);
    check(r.triggers.machine().variable(23) == 2, "twice and no more");
}

namespace {

const char* const kMissions[] = {"ConFt", "HK",   "JOKE", "LAX1", "LAX2", "M1A1", "M2C", "M3A",
                                 "M3B",   "M4A1", "Mp",   "OV",   "OVMP", "Slim", "Un",  "GlblData"};

}  // namespace

RE_TEST_DATA(every_script_of_every_mission_file_lists_without_an_unknown_byte) {
    const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
    std::size_t scripts = 0, radios = 0;
    for (const char* name : kMissions) {
        const fcop::MissionScripts s = fcop::load_scripts(fcop::load_mission(missions + fcop::test::wide(name)));
        check(s.error.empty(), std::string(name) + " reads");
        const auto list = [&](const fcop::Code& code, std::size_t at, const std::string& what) {
            if (at >= code.size()) {
                check(false, std::string(name) + " " + what + ": offset outside the code");
                return;
            }
            if (!code[at]) return;
            ++scripts;
            const fcop::Listing l = fcop::disassemble(code, at);
            check(l.error.empty(), std::string(name) + " " + what + ": " + l.error);
        };
        for (const auto& [number, actor] : s.actors) {
            const std::string who = "actor " + std::to_string(number);
            for (const std::uint32_t at : actor.slot)
                if (!s.code.empty()) list(s.code, at, who);
            if (!actor.condition.empty()) list(actor.condition, 0, who + " condition");
            if (!actor.action.empty()) list(actor.action, 0, who + " action");
        }
        for (const fcop::ScriptTimer& t : s.timers) {
            list(s.timer_code, t.condition, "timer condition");
            list(s.timer_code, t.action, "timer action");
        }
        for (const std::string& stream : s.radio) check(!stream.empty(), std::string(name) + ": radio has a stream");
        radios += s.radio.size();
        if (std::string(name) == "M2C")
            check(s.radio.size() == 57 && s.radio[3] == "1_01_04" && s.timers.size() == 19, "what mission 1 holds");
    }
    check(scripts == 3658 && radios == 1098, "scripts " + std::to_string(scripts) + " radio " + std::to_string(radios));
}

namespace {

// A contact trigger at (20, -32) with its use and removal scripts: var[20], var[21] and var[22] count the runs of the
// three slots, var[23] keeps the argument of the removal.
void contact(Ground& g, std::uint32_t number, int flags, int match, int value) {
    g.trigger(number, 0, {});
    g.scene.actors.back().kind = 14;
    g.scene.triggers.back() = {number, {20, 0, -32}, {1, 1, 1}, flags, value, match};
    const auto add = [&](int slot, const fcop::Code& code) {
        g.scripts.actors[number].slot[slot] = static_cast<std::uint32_t>(g.scripts.code.size());
        g.scripts.code.insert(g.scripts.code.end(), code.begin(), code.end());
    };
    add(fcop::kOnHit, {small(1), small(20), 0x30, kEnd});
    add(fcop::kOnRemoved, {small(1), small(21), 0x30, 0x05, small(23), 0x1D, kEnd});
    add(fcop::kOnUse, {small(1), small(22), 0x30, kEnd});
}

}  // namespace

RE_TEST(a_box_that_asks_for_the_action_key_waits_for_it) {
    Ground g;
    g.trigger(2, fcop::kBoxAction, {small(1), small(20), 0x30, kEnd});
    Run r(g);
    r.step(20);
    check(r.triggers.machine().variable(20) == 0, "nothing without the key");
    r.step(20, true);
    r.step(20, true);
    check(r.triggers.machine().variable(20) == 1, "with it the box fires, and once");
}

RE_TEST(a_contact_trigger_runs_its_script_or_goes) {
    Ground g;
    contact(g, 2, fcop::kBoxStays, fcop::kByClass, 1);
    contact(g, 3, 0, fcop::kByActor, 1);
    contact(g, 4, fcop::kBoxStays, fcop::kByClass, 20);  // waits for a class that is not there
    Run r(g);
    r.step(20);
    r.step(20);
    check(r.triggers.machine().variable(20) == 2, "one that stays runs its contact script every step");
    check(r.triggers.machine().variable(21) == 1 && r.triggers.machine().variable(23) == 1,
          "one that does not goes once, running its removal script with 1 and no contact script");
}

RE_TEST(messages_switch_a_contact_trigger_and_change_whom_it_waits_for) {
    Ground g;
    contact(g, 2, fcop::kBoxStays | fcop::kBoxOff | fcop::kContactRunsOnSwitch, fcop::kByActor, 9);
    // Messages to actor 2: wait for class (121) 1 (120), then on (122).
    g.trigger(3, 0,
              {small(2), small(121), small(1), 0x38, small(2), small(120), small(1), 0x38, small(2), small(122),
               small(1), 0x38, kEnd});
    g.scene.triggers.back().centre = {40, 0, -32};
    Run r(g);
    r.step(20);
    check(r.triggers.machine().variable(20) == 0, "off and waiting for somebody else");
    r.step(40);
    check(r.triggers.machine().variable(22) == 1, "switching it on runs its use script");
    r.step(20);
    check(r.triggers.machine().variable(20) == 1 && r.triggers.unhandled().empty(), "now it waits for the player");
}

RE_TEST(the_nearest_actor_that_uses_itself_runs_its_script_every_second) {
    Ground g;
    // var[20 + n] counts the runs of actor 2 + n: east 20, 30, 45 (too far) and a neutral turret next to the player.
    const float east[] = {20, 30, 45, 1};
    for (int n = 0; n < 4; ++n) {
        fcop::Actor a;
        a.number = 2 + n;
        a.kind = n == 3 ? 36 : 34;
        a.east = east[n];
        a.south = 32;
        a.fields.assign(16, 0);
        a.fields[2] = 0x10;  // flags 0x100000
        g.scene.actors.push_back(a);
        if (g.scripts.code.empty()) g.scripts.code = {kEnd};
        g.scripts.actors[a.number].slot = {0, 0, static_cast<std::uint32_t>(g.scripts.code.size())};
        const fcop::Code code{small(1), small(20 + n), 0x30, kEnd};
        g.scripts.code.insert(g.scripts.code.end(), code.begin(), code.end());
    }
    Run r(g);
    const auto ran = [&r](int n) { return r.triggers.machine().variable(20 + n); };
    r.step(5);
    check(ran(0) == 1 && ran(1) == 0, "the nearest, at once");
    for (int i = 0; i < 37; ++i) r.step(5);
    check(ran(0) == 1, "not again within a second");
    r.step(5);
    check(ran(0) == 2, "but after it");
    for (int i = 0; i < 38; ++i) r.step(30);
    check(ran(1) == 1 && ran(0) == 2, "the nearest is chosen anew each time");
    check(ran(2) == 0 && ran(3) == 0, "none farther than 17 cells, and no neutral turret");
}

RE_TEST_DATA(the_contact_triggers_of_the_mission_files) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    int contacts = 0, attached = 0, never = 0, silent = 0;
    for (const char* name : kMissions) {
        const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\" + fcop::test::wide(name));
        const fcop::MissionScripts s = fcop::load_scripts(mission);
        for (const fcop::Actor& a : fcop::load_actors(mission).actors) {
            if (a.kind != 14 && a.kind != 38) continue;
            (a.kind == 14 ? contacts : attached)++;
            never += (a.u8(20) & 0x09) != 0;
            const auto found = s.actors.find(a.number);
            const auto empty = [&s](std::uint32_t at) { return at >= s.code.size() || !s.code[at]; };
            silent += a.kind == 38 &&
                      (found == s.actors.end() ||
                       (empty(found->second.slot[0]) && empty(found->second.slot[1]) && empty(found->second.slot[2])));
        }
    }
    check(contacts == 150 && attached == 9, "contacts " + std::to_string(contacts) + " " + std::to_string(attached));
    check(silent == attached, "no attached hit box has a script");
    check(never == 0, "no file takes the toucher out or slows it down");

    fcop::TileShapes shapes;
    check(fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes), "face shapes");
    const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\M1A1");
    const fcop::Scene scene = fcop::build_scene(mission, fcop::build_terrain(mission, shapes));
    bool seen = false;
    for (const fcop::TriggerBox& t : scene.triggers) {
        if (t.actor != 68) continue;
        seen = true;
        check(t.match == fcop::kByClass && t.who == 1 && t.flags == (fcop::kBoxStays | fcop::kBoxAction),
              "actor 68 of M1A1 waits for the player and the action key");
        check(t.half.x == 614 / 512.0f && t.half.y == t.half.x, "with its radius on every axis");
    }
    check(seen, "it is in the scene");
}

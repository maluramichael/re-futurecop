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
          radio(m.clips) {
        triggers.start(scene, combat, enemies, movers, radio);
        for (const fcop::Actor& a : scene.actors)
            if (a.kind == 1) player.place(a.east, -a.south, 0, world);
    }
    void step() {
        movers.step(scene, world, combat, player);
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
    const std::set<int> handled{7, 19, 30, 60, 61, 62, 63, 64, 65, 75, 80, 82, 105, 124, 126}, open{46, 50, 97, 100};
    std::string all;
    for (const int n : sent) {
        all += std::to_string(n) + " ";
        check(handled.count(n) || open.count(n), "message " + std::to_string(n) + " is neither handled nor listed");
    }
    check(sent.count(82) && sent.count(80) && sent.count(60) && sent.count(61), "sent: " + all);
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
    for (int i = 0; i < 200; ++i) {
        s.movers.step(s.scene, s.world, s.combat, s.player);
        s.player.step(0, s.world);
    }
    check(std::abs(s.player.y - from - 1) < 0.1f, "carried one cell up, " + std::to_string(s.player.y - from));
}

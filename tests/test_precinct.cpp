#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "data/actors.h"
#include "data/mission_file.h"
#include "data/scripts.h"
#include "data/terrain.h"
#include "re/test.h"
#include "sim/script.h"
#include "support.h"

using re::test::check;

// The rules of Precinct Assault are in the scripts of its maps. These tests run the scripts of all six and read off
// what they do (docs/precinct-assault.md).
namespace {

const char* const kMaps[] = {"ConFt", "HK", "JOKE", "Mp", "OVMP", "Slim"};

// Script variables. Of a pair the first is the player's (red), the second the opponent's (blue).
constexpr int kPlayers = 3, kReached = 16, kGoal = 17, kLevel = 19;
constexpr int kPoints[] = {25, 26}, kTanks[] = {27, 29}, kChoppers[] = {28, 30}, kEarned[] = {31, 32};
constexpr int kEndCountdown = 2;  // a pointed variable
constexpr int kRedWalker = 12;    // the actor numbers of the player and of whoever plays blue
constexpr int kUnitLimit = 20;

struct Asked {
    int op, to, message, value;
};

struct Map {
    fcop::MissionScripts scripts;
    fcop::ActorList list;
    std::vector<Asked> asked;

    Map(const std::string& game_dir, const char* name) {
        const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
        const fcop::MissionFile file = fcop::load_mission(missions + fcop::test::wide(name));
        scripts = fcop::load_scripts(file);
        list = fcop::load_actors(file);
    }
    fcop::ScriptMachine machine() {
        asked.clear();
        return fcop::ScriptMachine(
            [this](int op, int a, int b, int c) {
                asked.push_back({op, a, b, c});
                return 1;
            },
            1);
    }
    void run(fcop::ScriptMachine& vm, std::uint32_t actor, fcop::Slot slot, int other = -1) const {
        const auto found = scripts.actors.find(actor);
        if (found != scripts.actors.end())
            vm.run(scripts.code, found->second.slot[slot], static_cast<int>(actor), 0, other);
    }
    bool loads(std::uint32_t actor, int players, int level) {
        fcop::ScriptMachine vm = machine();
        vm.set_variable(kPlayers, players);
        vm.set_variable(kLevel, level);
        return vm.run(scripts.actors.at(actor).condition, 0, static_cast<int>(actor)) != 0;
    }
};

// What the removal of an actor gives the other side; the points and the sum earned have to agree.
int reward(Map& map, const fcop::Actor& a) {
    const int other = fcop::vitals(a).team == 1 ? 1 : 0;
    fcop::ScriptMachine vm = map.machine();
    map.run(vm, a.number, fcop::kOnRemoved);
    const int points = vm.variable(kPoints[other]);
    return vm.variable(kEarned[other]) == points ? points : -1;
}

}  // namespace

RE_TEST_DATA(precinct_units_and_turrets_give_points_to_the_other_side) {
    for (const char* name : kMaps) {
        Map map(game_dir, name);
        std::map<std::pair<int, int>, int> made;  // class and team to the number of spawners
        for (const fcop::Actor& a : map.list.actors) {
            const int team = fcop::vitals(a).team;
            const bool big = a.kind == 28 || (a.kind == 9 && a.u8(9) == 4);
            if (!a.spawner || (team != 1 && team != 2) || (a.kind != 5 && a.kind != 8 && a.kind != 9 && a.kind != 28))
                continue;
            const std::string who = std::string(name) + " actor " + std::to_string(a.number);
            check(reward(map, a) == (big ? 5 : 1), who + ": 5 points for the big ones, 1 for the rest");
            if (a.kind != 8) check(a.spawn_alive == (big ? 1 : kUnitLimit), who + ": how many live at once");
            ++made[{big && a.kind == 9 ? 90 : a.kind, team}];
        }
        for (const int team : {1, 2})
            check(made[{5, team}] == 5 && made[{9, team}] == 5 && made[{28, team}] == 1 && made[{90, team}] == 1,
                  std::string(name) + ": tanks and choppers from the base and four outposts, one of each big one");
    }
}

RE_TEST_DATA(precinct_death_of_a_walker_moves_ten_points) {
    for (const char* name : kMaps) {
        Map map(game_dir, name);
        for (const fcop::Actor& a : map.list.actors) {
            if (a.kind != 1 && a.kind != 37) continue;
            const std::string who = std::string(name) + " actor " + std::to_string(a.number);
            const int own = fcop::vitals(a).team == 1 ? 0 : 1;
            for (const int before : {25, 4}) {
                fcop::ScriptMachine vm = map.machine();
                vm.set_variable(kPoints[own], before);
                map.run(vm, a.number, fcop::kOnRemoved);
                check(vm.variable(kPoints[1 - own]) == 10, who + ": ten to the other side");
                check(vm.variable(kPoints[own]) == std::max(0, before - 10), who + ": ten lost, never below zero");
            }
        }
    }
}

RE_TEST_DATA(precinct_generators_cost_1_2_and_50_points) {
    for (const char* name : kMaps) {
        Map map(game_dir, name);
        std::map<int, int> prices;
        for (const fcop::Actor& a : map.list.actors) {
            if (a.kind != 95 && a.kind != 14) continue;
            const std::string who = std::string(name) + " actor " + std::to_string(a.number);
            for (int side = 0; side < 2; ++side) {
                fcop::ScriptMachine rich = map.machine();
                rich.set_variable(kPoints[side], 100);
                map.run(rich, a.number, fcop::kOnHit);
                const int price = 100 - rich.variable(kPoints[side]);
                if (price == 0) continue;
                ++prices[price];
                fcop::ScriptMachine poor = map.machine();
                poor.set_variable(kPoints[side], price - 1);
                map.run(poor, a.number, fcop::kOnHit);
                check(poor.variable(kPoints[side]) == price - 1 && map.asked.empty(), who + ": not without the points");
                if (price == 50) continue;
                check(rich.variable(kTanks[side]) + rich.variable(kChoppers[side]) == 1, who + ": counts one unit");
                fcop::ScriptMachine full = map.machine();
                full.set_variable(kPoints[side], 100);
                full.set_variable(kTanks[side], kUnitLimit);
                full.set_variable(kChoppers[side], kUnitLimit);
                map.run(full, a.number, fcop::kOnHit);
                check(full.variable(kPoints[side]) == 100, who + ": not more than twenty");
            }
        }
        check(prices == std::map<int, int>{{1, 4}, {2, 16}, {50, 4}},
              std::string(name) + ": two in each base, two per side at four outposts, two big ones per side");
    }
}

RE_TEST_DATA(precinct_outposts_cost_30_points) {
    for (const char* name : kMaps) {
        Map map(game_dir, name);
        int outposts = 0;
        for (const fcop::Actor& a : map.list.actors) {
            if (a.kind != 14) continue;
            fcop::ScriptMachine vm = map.machine();
            vm.set_variable(kPoints[0], 30);
            map.run(vm, a.number, fcop::kOnHit, kRedWalker);
            const auto on = std::find_if(map.asked.begin(), map.asked.end(),
                                         [](const Asked& q) { return q.op == 0x38 && q.message == 122; });
            if (on == map.asked.end()) continue;
            ++outposts;
            const int generator = on->to;
            map.run(vm, static_cast<std::uint32_t>(generator), fcop::kOnUse);
            check(vm.variable(kPoints[0]) == 0, std::string(name) + ": the generator it switches on takes the 30");
            fcop::ScriptMachine poor = map.machine();
            poor.set_variable(kPoints[0], 29);
            map.run(poor, a.number, fcop::kOnHit, kRedWalker);
            check(map.asked.empty(), std::string(name) + ": not for 29");
        }
        check(outposts == 4, std::string(name) + ": four outposts");
    }
}

// No script gives the opponent points but those that run when something is removed: it has no income and can stall. The
// one timer that sets them is for two players.
RE_TEST_DATA(precinct_the_opponent_earns_only_by_what_the_player_loses) {
    for (const char* const name : kMaps) {
        Map map(game_dir, name);
        const std::string at = std::string(", ") + name;
        const auto earned = [&](const fcop::Code& code, std::uint32_t start, int actor) {
            int most = 0;
            for (const int fill : {0, 1, 60}) {
                fcop::ScriptMachine vm = map.machine();
                for (int i = 0; i < fcop::ScriptMachine::kVariables; ++i) vm.set_variable(i, fill);
                for (int i = 0; i < fcop::ScriptMachine::kFlags; ++i) vm.set_flag(i, fill);
                vm.set_variable(kPlayers, 1);
                vm.run(code, start, actor);
                most = std::max(most, vm.variable(kPoints[1]) - fill);
            }
            return most;
        };
        for (const fcop::ScriptTimer& t : map.scripts.timers)
            check(earned(map.scripts.timer_code, t.action, 0) == 0, "no timer pays it" + at);
        for (const auto& [actor, of] : map.scripts.actors)
            for (const fcop::Slot slot : {fcop::kOnHit, fcop::kOnUse})
                check(earned(map.scripts.code, of.slot[slot], static_cast<int>(actor)) == 0,
                      "nothing for a hit or a use, actor " + std::to_string(actor) + at);
    }
}

RE_TEST_DATA(precinct_one_opponent_per_level) {
    for (const char* name : kMaps) {
        Map map(game_dir, name);
        for (int level = 0; level < 10; ++level) {
            int alone = 0, versus = 0;
            for (const fcop::Actor& a : map.list.actors) {
                if (a.kind != 37) continue;
                alone += map.loads(a.number, 1, level);
                versus += map.loads(a.number, 2, level);
            }
            check(alone == 1 && versus == 0, std::string(name) + " level " + std::to_string(level));
        }
    }
}

RE_TEST_DATA(precinct_ends_when_a_base_is_reached) {
    for (const char* name : kMaps) {
        Map map(game_dir, name);
        int won = 0, lost = 0;
        for (const fcop::ScriptTimer& t : map.scripts.timers) {
            fcop::ScriptMachine vm = map.machine();
            vm.set_variable(kGoal, 1);
            vm.run(map.scripts.timer_code, t.action);
            if (vm.pointed(kEndCountdown) == 0) continue;
            check(vm.pointed(kEndCountdown) == 1750, std::string(name) + ": the end comes after 1750 ticks");
            (vm.variable(kReached) == 1 ? won : lost) += 1;
        }
        check(won == 1 && lost == 1, std::string(name) + ": one way to win and one to lose");
    }
}

// The ground of a base hurts whoever plays the other side: surface 14 around the blue base, 15 around the red one.
RE_TEST_DATA(precinct_the_floor_of_a_base_hurts_the_other_side) {
    const std::wstring root = fcop::test::wide(game_dir) + L"\\FCopLAPD";
    fcop::TileShapes shapes;
    if (!fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes)) return check(false, "face shapes");
    for (const char* name : kMaps) {
        const fcop::Terrain ground =
            fcop::build_terrain(fcop::load_mission(root + L"\\missions\\" + fcop::test::wide(name)), shapes);
        int blue = 0, red = 0;
        for (const fcop::GroundFace& f : ground.ground) {
            blue += (f.surface & 63) == 14;
            red += (f.surface & 63) == 15;
        }
        const bool none = std::string(name) == "HK";
        check(none ? !blue && !red : blue > 50 && red > 50, std::string(name) + ": the floor of both bases hurts");
    }
}

// La Cantina is the map only the PC and the Mac have: what docs/spielablauf.md says about its layout.
RE_TEST_DATA(precinct_la_cantina_layout) {
    const std::wstring root = fcop::test::wide(game_dir) + L"\\FCopLAPD";
    fcop::TileShapes shapes;
    if (!fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes)) return check(false, "face shapes");
    const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\Mp");
    const fcop::Terrain ground = fcop::build_terrain(mission, shapes);
    check(ground.width - 2 * ground.border == 64 && ground.depth - 2 * ground.border == 96, "64 by 96 cells to play");
    int wet = 0;
    for (const fcop::GroundFace& f : ground.ground)
        wet += f.plane == 0 && ((f.surface & 63) == 1 || (f.surface & 63) == 2);
    check(wet == 0, "no water and no deadly ground");

    std::map<unsigned, int> items;  // what it gives to the ticks until the next one comes
    std::map<int, int> turrets;     // team to the base turrets that are there from the start
    int neutral = 0;
    for (const fcop::Actor& a : fcop::load_actors(mission).actors) {
        fcop::ItemDef item;
        if (fcop::item_def(a, item)) items[item.effects & 0xFFFFFF] = a.spawn_every;
        if (a.kind == 36) ++neutral;
        if (a.kind == 8 && !a.disabled) ++turrets[fcop::vitals(a).team];
        if (a.kind == 1) check((a.south > 112) == (fcop::vitals(a).team == 1), "red starts in the south, blue north");
    }
    check(items == std::map<unsigned, int>{{fcop::kRefillGun, 15000},
                                           {fcop::kRefillGun << 1, 15000},
                                           {fcop::kRefillGun << 2, 15000},
                                           {fcop::kArmour, 15000},
                                           {fcop::kPowerGun, 30000},
                                           {fcop::kPowerGun << 1, 30000},
                                           {fcop::kPowerGun << 2, 30000},
                                           {0x40000, 30000}},
          "ammunition and armour every 50 s, the three boosts and stealth every 100 s");
    check(neutral == 32, "32 neutral turrets");
    check(turrets == std::map<int, int>{{1, 8}, {2, 8}}, "eight turrets in each base");
}

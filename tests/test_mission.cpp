// The mission as the program runs it (app/mission.h): what a death takes back. In an invisible window.
#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "flow/save.h"
#include "mission.h"
#include "re/test.h"
#include "stages.h"
#include "support.h"
#include "way_book.h"

using re::test::check;

namespace {

std::vector<std::string> said;

// Takes Sky Captain out of a map of Precinct Assault, for the cases about everything else.
[[maybe_unused]] void without_opponent(Level& level) {
    auto& actors = level.scene.actors;
    actors.erase(std::remove_if(actors.begin(), actors.end(), [](const fcop::Actor& a) { return a.kind == 37; }),
                 actors.end());
}

void say(const std::string& line) {
    said.push_back(line);
}

bool heard(const char* line) {
    for (const std::string& s : said)
        if (s == line) return true;
    return false;
}

// A route, read when the test runs, without its comments and empty lines; numbers takes the line of each in the file.
std::vector<std::string> route(const char* name, std::vector<int>* numbers = nullptr) {
    std::ifstream in(std::string(FUTURECOP_ROUTES "/") + name);
    std::vector<std::string> lines;
    int number = 0;
    for (std::string line; std::getline(in, line);) {
        ++number;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        lines.push_back(line);
        if (numbers) numbers->push_back(number);
    }
    return lines;
}

constexpr const char* kRoute1 = "01_griffith_park.route";
constexpr const char* kRoute2 = "02_zuma_beach.route";
constexpr const char* kRoute3 = "03_la_brea_tar_pits.route";
constexpr const char* kRoute4 = "04_venice_beach.route";
constexpr const char* kRoute5 = "05_hells_gate_prison.route";
constexpr const char* kRoute6 = "06_studio_city.route";
constexpr const char* kRoute7 = "07_lax_spaceport_1.route";
constexpr const char* kRoute7b = "07_lax_spaceport_2.route";
constexpr const char* kRoute8 = "08_long_beach.route";

// A route only does what a player can do (no place, die or radio), except "tough".
void only_a_players_commands(const char* name) {
    const std::set<std::string> kVerbs = {"hold",  "goto",   "drive", "kill",  "blast",
                                          "clear", "thrift", "save",  "tough", "won"};
    const std::vector<std::string> lines = route(name);
    check(!lines.empty() && lines.back() == "won",
          std::string("the route is there and ends with the victory: ") + name);
    for (const std::string& line : lines) {
        const std::string verb = line.substr(0, line.find(' '));
        check(kVerbs.count(verb) == 1, "a player's command: " + line);
    }
}

// A route with a detour: `more` comes after the line `after`, the first of that text.
std::vector<std::string> detour(std::vector<std::string> lines, const char* after,
                                const std::vector<std::string>& more) {
    const auto at = std::find(lines.begin(), lines.end(), after);
    check(at != lines.end(), std::string("the route still has the line ") + after);
    if (at != lines.end()) lines.insert(at + 1, more.begin(), more.end());
    return lines;
}

#ifndef _DEBUG
// The commands one after the other, false and a message at the first that does not come to its end.
bool follows(Mission& mission, const std::vector<std::string>& lines) {
    for (const std::string& line : lines)
        if (!mission.command(line)) {
            check(false, "failed: " + line + " " + mission.where());
            return false;
        }
    return true;
}

// Where a run ended, the same in every run of the same build: tools/test.py shows it, so two runs can be compared.
void report(const Mission& mission) {
    std::string lines;
    for (const std::string& line : said) lines += line + '\n';
    const std::hash<std::string> hash;
    std::printf("     end: %d ticks, state %08x, %zu lines said %08x\n", mission.ticks(),
                static_cast<unsigned>(hash(mission.state())), said.size(), static_cast<unsigned>(hash(lines)));
}

// FUTURECOP_PART=<start of a route's name>:<from>[-<to>] tests a part of a mission, in lines of the route file: up to
// `from` the ways come from the run before (a mission then takes a tenth of the time), from there on they are searched,
// and after `to` it ends. tools/test.py never passes it on: a part is not the case.
struct Part {
    bool wanted = true;  // false: the variable names another route
    int from = 0, to = INT_MAX;
};
Part part_of(const char* route_name) {
    Part part;
    const char* text = std::getenv("FUTURECOP_PART");
    if (!text) return part;
    const std::string_view asked(text);
    const std::size_t colon = asked.find(':');
    part.wanted =
        colon != std::string_view::npos && std::string_view(route_name).substr(0, colon) == asked.substr(0, colon);
    if (part.wanted && std::sscanf(text + colon + 1, "%d-%d", &part.from, &part.to) < 1) part.wanted = false;
    return part;
}

// The map, route, weapons and difficulty of a stage are those the video records (app/stages.h). false when only a part
// of the route was asked for and its end was not reached: then there is nothing to say about the whole mission.
bool plays_to_the_victory(const std::string& game_dir, const fcop::Stage& stage) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const Part part = part_of(stage.route);
    if (!part.wanted) return false;
    Level level;
    if (!load_level(game, stage.map, level).empty()) {
        check(false, "the mission loads");
        return false;
    }
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say, fcop::loadout(stage.weapons), 0, stage.difficulty);
    // Every run notes its ways next to the program, a part run takes those of the run before.
    const std::wstring notes = fcop::test::exe_folder() + L"\\" + fcop::test::wide(stage.route) + L".ways";
    fcop::test::WayBook book;
    if (part.from) book.load(notes);
    mission.search_with([&](const fcop::World& world, const fcop::Player& from, float x, float z, float reach) {
        return book.way(world, from, x, z, reach);
    });
    std::vector<int> numbers;
    const std::vector<std::string> lines = route(stage.route, &numbers);
    bool to_the_end = true, followed = true;
    for (std::size_t i = 0; i < lines.size() && followed; ++i) {
        if (numbers[i] > part.to) {
            to_the_end = false;
            break;
        }
        book.taking = numbers[i] < part.from;
        followed = follows(mission, {lines[i]});
    }
    check(book.save(notes), "the ways are noted");
    if (part.from)
        std::printf("     part: %d ways taken from the run before, %s\n", book.taken, mission.where().c_str());
    report(mission);
    if (!followed || !to_the_end) return false;
    check(mission.won() && !heard("mission restarted"), "won without dying once: " + mission.where());
    return true;
}

void nothing_unknown() {
    for (const std::string& line : said)
        if (line.find("unhandled") != std::string::npos || line.find("unknown") != std::string::npos)
            check(false, "nothing the engine does not know: " + line);
}
#endif

#ifndef _DEBUG
// ConFt, the first map of Precinct Assault. Without `opponent` Sky Captain is taken out of the map. Variables: 25 the
// points of red, 27/28 its tanks and choppers, 33 its outposts. Flag 12: blue tanks that wait to come out.
constexpr int kRedPoints = 25, kRedTanks = 27, kRedChoppers = 28, kRedOutposts = 33, kBlueTanksWaiting = 12;
constexpr int kOpponentLevel = 19;

std::unique_ptr<Mission> precinct(const std::string& game_dir, fcop::Window& window, const wchar_t* map,
                                  bool opponent = false, int level_of_opponent = 0, bool turrets = true) {
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, map, level).empty()) return nullptr;
    if (!opponent) without_opponent(level);
    auto& actors = level.scene.actors;
    if (!turrets)
        actors.erase(std::remove_if(actors.begin(), actors.end(), [](const fcop::Actor& a) { return a.kind == 8; }),
                     actors.end());
    said.clear();
    auto mission =
        std::make_unique<Mission>(window, std::move(level), false, say, fcop::kStartLoadout, level_of_opponent);
    if (!opponent) mission->memory().set_variable(17, 1);  // the goal, set by the load script of the opponent
    return mission;
}
#endif

}  // namespace

#ifndef _DEBUG
RE_TEST_DATA(precinct_bought_units_and_an_outpost_win_confluence) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    const auto mission = precinct(game_dir, window, L"ConFt");
    if (!mission) return check(false, "the map loads");
    const auto value = [&](int i) { return mission->memory().variable(i); };
    const auto press = [&] {
        mission->hold(fcop::kAction, 1);
        mission->hold(0, 1);
    };
    const auto at = [&](float x, float z) {
        check(mission->walk_to(x, z), "at " + std::to_string(x) + " " + std::to_string(z) + ": " + mission->where());
    };
    mission->hold(0, 100);
    check(value(kRedPoints) == 10, "ten points at the start");
    // The generators of the base: in and the action key.
    at(106.4f, -68.7f);
    press();
    check(value(kRedChoppers) == 1 && value(kRedPoints) == 9, "a chopper for one point");
    at(109.5f, -69.6f);
    for (int i = 0; i < 8; ++i) press();
    check(value(kRedTanks) == 8 && value(kRedPoints) == 1, "tanks for one point each");
    // The outpost costs 30, more than an opponent who does nothing lets one earn quickly: the test hands them over.
    mission->memory().set_variable(kRedPoints, 30);
    at(75, -75);
    at(70.25f, -85.06f);
    press();
    mission->hold(0, 30);
    check(value(kRedOutposts) == 1 && value(kRedPoints) < 30, "the outpost is claimed");
    // The turrets before the blue base take the big ones: a dreadnought and a fortress for 50 points each, switched on
    // by a timer once that much is there, and tanks behind them.
    for (int wave = 0; wave < 4 && !mission->won(); ++wave) {
        mission->memory().set_variable(kRedPoints, 130);
        mission->hold(0, 200);
        mission->walk_to(109.5f, -72.6f);
        press();
        mission->walk_to(104.6f, -68.8f);
        press();
        mission->walk_to(109.5f, -69.6f);
        for (int i = 0; i < 20 && value(kRedPoints) > 0; ++i) press();
        mission->walk_to(90, -71);  // vehicles wait while the walker stands in their way
        for (int i = 0; i < 2500 && !mission->won(); i += 100) mission->hold(0, 100);
    }
    check(mission->won() && !heard("mission restarted"), "the blue base is reached");
    report(*mission);
    nothing_unknown();
}

RE_TEST_DATA(precinct_blue_tanks_in_the_red_base_lose_confluence) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    // Without the turrets: those of the red base stop every tank in the gap before it.
    const auto mission = precinct(game_dir, window, L"ConFt", false, 0, false);
    if (!mission) return check(false, "the map loads");
    mission->hold(0, 100);
    for (int i = 0; i < 12000 && !mission->result(); i += 100) {
        mission->memory().set_flag(kBlueTanksWaiting, 20);
        mission->hold(0, 100);
    }
    check(mission->result() && !mission->won(), "the red base is reached: lost");
    nothing_unknown();
}

// Every message the scripts of the six maps can send: each script is run with everything empty and with everything
// full, and what it asks of the world goes to the mission. What may stay without effect is what
// docs/precinct-assault.md names as open.
RE_TEST_DATA(precinct_no_script_message_of_the_six_maps_stays_unknown) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    for (const wchar_t* map : {L"ConFt", L"HK", L"JOKE", L"Mp", L"OVMP", L"Slim"}) {
        fcop::GameData game;
        game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
        Level level;
        if (!load_level(game, map, level).empty()) return check(false, "the map loads");
        const fcop::MissionScripts scripts = level.scripts;
        std::set<std::tuple<int, int, int, int>> sent;
        for (const int fill : {0, 100}) {
            fcop::ScriptMachine vm(
                [&](int op, int to, int what, int value) {
                    if (op >= 0x38 && op <= 0x3E) sent.insert({op, to, what, value});
                    return 1;
                },
                1);
            const auto full = [&] {
                for (int i = 0; i < fcop::ScriptMachine::kVariables; ++i) vm.set_variable(i, fill);
                for (int i = 0; i < fcop::ScriptMachine::kFlags; ++i) vm.set_flag(i, fill ? 1 : 0);
            };
            for (const auto& [actor, of] : scripts.actors) {
                for (const std::size_t at : of.slot) {
                    full();
                    vm.run(scripts.code, at, static_cast<int>(actor), 0, 12);
                }
                for (const fcop::Code* code : {&of.condition, &of.action}) {
                    full();
                    if (!code->empty()) vm.run(*code, 0, static_cast<int>(actor), 0, 12);
                }
            }
            for (const fcop::ScriptTimer& t : scripts.timers) {
                full();
                vm.run(scripts.timer_code, t.action);
            }
        }
        said.clear();
        Mission mission(window, std::move(level), false, say);
        mission.hold(0, 1);
        for (const auto& [op, to, what, value] : sent) mission.post(op, to, what, value);
        mission.hold(0, 1);
        check(sent.size() > 100, "the scripts send messages");
        nothing_unknown();
    }
}
#endif

RE_TEST_DATA(a_run_that_dies_begins_mission_1_again_as_it_was) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M2C", level).empty()) return check(false, "mission 1 loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say);
    const std::string first = mission.state();
    // Before the observatory, where the boss wakes up.
    mission.place(131.53f, -94.77f);
    mission.hold(0, 100);
    check(mission.state() != first, "the scripts, towers and enemies have moved on");
    mission.die();
    for (int i = 0; i < 200 && !heard("mission restarted"); ++i) mission.hold(0, 1);
    check(heard("mission restarted"), "it begins again");
    check(mission.state() == first, "with scripts, gates and enemies as at first");
}

// Program (UpdateWalkerAim 0x4470d0): locked on vehicle 71 below, the walker leans its cockpit down to it, and its
// rocket starts lower. Where the rocket appears in the running original (tools/oracle, walker at this spot).
RE_TEST_DATA(the_walker_leans_its_arm_guns_to_the_locked_target) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M2C", level).empty()) return check(false, "mission 1 loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say);
    mission.place(103.154f, -87.841f, 3072);
    mission.hold(0, 40);
    check(mission.command("hold heavy 1"), "a rocket is fired");
    check(mission.combat().target() && mission.combat().target()->actor == 71, "locked on vehicle 71");
    check(mission.combat().lean().pitch > 0, "the cockpit leans down");
    float off = 99;
    for (const fcop::Shot& shot : mission.combat().shots()) {
        const fcop::Vec3 d{shot.start.x - 102.910f, shot.start.y - 1.6835f, shot.start.z + 87.561f};
        off = std::min(off, std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z));
    }
    check(off < 0.005f, "it starts where the original's does, " + std::to_string(off) + " off");
    // It clears the raised floor on the way and bursts on the vehicle in the same step as the original's, 13 after it
    // appears: the last place it flies on from is the one recorded there.
    const auto hit_points = [&] { return mission.combat().body(71)->vitals.hit_points; };
    const auto before = hit_points();
    fcop::Vec3 last{};
    int steps = 0;
    for (; steps < 40 && hit_points() == before; ++steps) {
        for (const fcop::Shot& shot : mission.combat().shots())
            if (shot.owner == 0) last = shot.at;
        mission.hold(0, 1);
    }
    check(steps == 13, "vehicle 71 is hit after " + std::to_string(steps) + " steps");
    const fcop::Vec3 d{last.x - 103.260f, last.y - 0.3613f, last.z + 83.910f};
    const float away = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    check(away < 0.01f, "it flies the original's way to the end, " + std::to_string(away) + " off");
}

// Program (UpdateTurretActor 0x41c3e0): turret 217 of mission 1 pitches down to the walker, gun and muzzle together.
// Where its two rockets appear in the running original (tools/oracle, walker at this spot): a new shot has not moved
// yet in its first step.
RE_TEST_DATA(a_tilting_turret_shoots_from_its_pitched_gun) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M2C", level).empty()) return check(false, "mission 1 loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say);
    mission.hold(0, 20);
    mission.place(121.841f, -129.341f, 2048);
    const fcop::Vec3 want[2] = {{119.007f, 0.028f, -128.731f}, {119.473f, 0.028f, -127.675f}};
    float off[2] = {99, 99};
    // Down to the middle of the walker, 189/512 above its floor at -1.5: in the original 0.368.
    const float ahead = 1 / 32.0f, x = 121.841f - ahead, z = -129.341f;
    float high = 0;
    for (int i = 0; i < 200; ++i) {
        mission.hold(0, 1);
        for (const fcop::Shot& shot : mission.combat().shots()) {
            if (shot.owner != 217) continue;
            for (int gun = 0; gun < 2; ++gun) {
                const fcop::Vec3 d{shot.start.x - want[gun].x, shot.start.y - want[gun].y, shot.start.z - want[gun].z};
                off[gun] = std::min(off[gun], std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z));
            }
            const float away = std::hypot(x - shot.start.x, z - shot.start.z);
            high = shot.start.y + shot.way.y * away / std::hypot(shot.way.x, shot.way.z) + 1.5f;
        }
    }
    check(off[0] < 0.01f && off[1] < 0.01f,
          "both guns start where the original's do: " + std::to_string(off[0]) + " " + std::to_string(off[1]));
    check(std::abs(high - 189 / 512.0f) < 0.02f, "and aim at the walker's middle: " + std::to_string(high));
}

RE_TEST_DATA(steps_hover_vehicles_and_the_supply_station_name_their_sounds) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M2C", level).empty()) return check(false, "mission 1 loads");
    check(level.effects.defs[1][200].sound == 33, "effect 200, made on whoever a station serves, sounds code 33");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say);

    mission.hold(fcop::kForward, 40);
    check(heard("sound 34 wave 1 loop") && heard("sound 56 wave 8"), "walking: its loop and the steps on it");
    mission.hold(0, 20);
    check(heard("sound 34 off") && heard("sound 50 wave 13"), "stopping ends the loop with a step of its own");

    mission.hold(fcop::kTransform, 1);
    mission.hold(0, 60);
    check(heard("sound 40 wave 19 loop"), "the hover idles");
    mission.hold(fcop::kForward, 10);
    check(heard("sound 41 wave 20 loop"), "the hover moves");
    mission.hold(fcop::kJump, 5);
    check(heard("sound 42 wave 21 loop"), "the hover brakes");
    said.clear();
    mission.hold(fcop::kTransform, 1);
    mission.hold(0, 60);
    check(heard("sound 40 off"), "the walker stands again and the hover is quiet");

    // Next to station 478, with three of the vehicles of the street within earshot.
    mission.place(94.4f, -136.5f);
    mission.hold(0, 90);
    check(heard("sound 82 wave 144 loop"), "a vehicle's own sound");
    said.clear();
    mission.hold(fcop::kAction, 2);
    check(heard("sound 33 wave 36"), "the station recharges");
}

// Mission 5: two stations stand there only on easy, and its load scripts give the three gunships of the boss (box 85
// brings them) 1500, 1000 and 800 hit points on hard, normal and easy.
RE_TEST_DATA(mission_5_follows_the_difficulty) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    for (const auto& [difficulty, points] : {std::pair{0, 1500}, {1, 1000}, {2, 800}}) {
        Level level;
        if (!load_level(game, L"M1A1", level).empty()) return check(false, "mission 5 loads");
        said.clear();
        Mission mission(window, std::move(level), false, say, fcop::kStartLoadout, 0, difficulty);
        const std::string on = " on " + std::to_string(difficulty);
        check((mission.combat().body(104) != nullptr) == (difficulty == 2) &&
                  (mission.combat().body(293) != nullptr) == (difficulty == 2),
              "the stations 104 and 293" + on);
        mission.place(124, -144);
        check(mission.command("tough") && mission.command("hold none 20"), "the box is reached" + on);
        for (const int gunship : {82, 25, 168}) {
            const fcop::Body* body = mission.combat().body(0x10000 + gunship);  // the spawner's copy
            check(body && body->full == points,
                  "gunship " + std::to_string(gunship) + " has " + std::to_string(body ? body->full : -1) + on);
        }
    }
}

// The roofs of the boss of mission 5: a step over their edge is the death of the walker, and the mission begins again.
RE_TEST_DATA(a_fall_from_the_roof_of_mission_5_kills) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M1A1", level).empty()) return check(false, "mission 5 loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say);
    mission.place(124, -144, 1024);
    check(mission.where().find("health 100") != std::string::npos, "on the roof: " + mission.where());
    mission.hold(fcop::kForward, 100);
    check(mission.where().find("health 0 ") != std::string::npos, "dead below: " + mission.where());
    mission.hold(0, 300);
    check(heard("mission restarted"), "the mission begins again");
}

// Zuma Beach begins on the hover, with the weapons picked in the menu: the flamethrower and the concussion beam.
RE_TEST_DATA(mission_2_begins_as_a_hover_with_the_picked_weapons) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M3A", level).empty()) return check(false, "mission 2 loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    const int menu[3] = {1, 1, 0};
    Mission mission(window, std::move(level), false, say, fcop::loadout(menu));
    const auto shows = [&](const char* what) { return mission.where().find(what) != std::string::npos; };
    check(shows(" hover ") && shows("weapons 2 18 32"), "at the start: " + mission.where());
    const std::string before = mission.where();
    check(mission.command("hold gun 20") && mission.command("hold heavy 20"), "both fire");
    const auto ammo = [](const std::string& s) { return s.substr(s.find("ammo"), s.find("camera") - s.find("ammo")); };
    check(ammo(before) != ammo(mission.where()), ammo(before) + "then " + ammo(mission.where()));
    check(mission.command("hold transform 2") && mission.command("hold none 60") && shows(" walker "), "then it walks");
}

// Urban Jungle with inputs only: across the map to the neutral turret 46, which stands within reach of the turrets of
// the blue base.
RE_TEST_DATA(the_player_takes_a_neutral_turret_that_shoots_at_blue) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"ConFt", level).empty()) return check(false, "Urban Jungle loads");
    without_opponent(level);
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say);
    // Variables 25 and 26 hold the points of red and blue, 31 what red has earned. The scripts give red ten to begin.
    const auto score = [&](int red, int blue, int earned) {
        const fcop::ScriptMachine& s = mission.scripts();
        return s.variable(25) == red && s.variable(26) == blue && s.variable(31) == earned;
    };
    check(mission.command("goto 116.8 -153.6") && !heard("turret 65582 taken by 12"), "there, and nothing taken yet");
    check(score(10, 0, 0), "the points of the start");
    check(mission.command("hold action 1") && heard("turret 65582 taken by 12"), "the key takes it");
    check(score(11, 0, 1), "a point for red");
    mission.hold(0, 60);
    bool hurt = false;
    for (int i = 0; i < 40 && !hurt; ++i) {
        mission.hold(0, 10);
        const fcop::Body* blue = mission.combat().body(65572);  // turret 36 of the blue base
        hurt = blue && blue->struck_by == 65582 && blue->vitals.hit_points < blue->full;
    }
    check(hurt, "it hurts a turret of the blue base");
}

RE_TEST(the_routes_hold_only_what_a_player_can_do) {
    only_a_players_commands(kRoute1);
    only_a_players_commands(kRoute2);
    only_a_players_commands(kRoute3);
    only_a_players_commands(kRoute4);
    only_a_players_commands(kRoute5);
    only_a_players_commands(kRoute6);
    only_a_players_commands(kRoute7);
    only_a_players_commands(kRoute7b);
    only_a_players_commands(kRoute8);
}

// Not in the leak build: there a case runs twice without optimisation and takes over five minutes. The builds with
// optimisation run them, the one with AddressSanitizer too.
#ifndef _DEBUG
// What the part runs rest on: the same commands with the ways of the run before end in the same state, tick for tick.
RE_TEST_DATA(a_run_with_the_noted_ways_is_the_same_run) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    const std::wstring notes = fcop::test::exe_folder() + L"\\test-replay.ways";
    std::vector<std::string> lines = route(kRoute1);
    lines.resize(std::min<std::size_t>(lines.size(), 8));
    const auto run = [&](fcop::test::WayBook& book) {
        Level level;
        if (!load_level(game, L"M2C", level).empty()) return std::string("mission 1 does not load");
        said.clear();
        Mission mission(window, std::move(level), false, say);
        mission.search_with([&](const fcop::World& world, const fcop::Player& from, float x, float z, float reach) {
            return book.way(world, from, x, z, reach);
        });
        check(follows(mission, lines), "the first lines of the route");
        report(mission);
        return std::to_string(mission.ticks()) + ' ' + mission.state();
    };
    fcop::test::WayBook first, again;
    const std::string searched = run(first);
    check(first.save(notes), "noted");
    again.load(notes);
    again.taking = true;
    check(run(again) == searched, "the same state");
    check(again.taken > 0, "from the notes: " + std::to_string(again.taken));
    DeleteFileW(notes.c_str());
}

// The way a player goes: the sub boss opens the gate, then the red, blue and green switch.
RE_TEST_DATA(the_autopilot_wins_mission_1) {
    if (!plays_to_the_victory(game_dir, fcop::kStages[0])) return;
    for (const char* line :
         {"destroyed actor 178", "message 46 value 1 to 435", "message 46 value 1 to 448", "message 46 value 1 to 475"})
        check(heard(line), line);
}
RE_TEST_DATA(the_autopilot_wins_mission_2) {
    if (!plays_to_the_victory(game_dir, fcop::kStages[1])) return;
    nothing_unknown();
}
// With the Fusion Torpedo as the heavy weapon, as picked in the menu.
RE_TEST_DATA(the_autopilot_wins_mission_3) {
    if (!plays_to_the_victory(game_dir, fcop::kStages[2])) return;
    nothing_unknown();
}
// With the Hypervelocity Rockets and the Plasma Flare.
RE_TEST_DATA(the_autopilot_wins_mission_4) {
    if (!plays_to_the_victory(game_dir, fcop::kStages[3])) return;
    nothing_unknown();
}
// With the Gatling Laser. The warden walks to the lift once the figures around him are shot; message 91 to him is the
// one the docs list as open.
RE_TEST_DATA(the_autopilot_wins_mission_5) {
    if (!plays_to_the_victory(game_dir, fcop::kStages[4])) return;
    for (const char* line : {"contact trigger 297 entered by 65819", "message 83 value 1 to 237"})
        check(heard(line), line);
    said.erase(std::remove(said.begin(), said.end(), "unhandled message 91 value 1 to 283"), said.end());
    nothing_unknown();
}
// Teleporters over the lava, the two golems and the giant that wades; messages 30 to the posts at the castle.
RE_TEST_DATA(the_autopilot_wins_mission_6) {
    if (!plays_to_the_victory(game_dir, fcop::kStages[5])) return;
    for (const char* line : {"teleported", "destroyed actor 65986", "destroyed actor 65997"}) check(heard(line), line);
    nothing_unknown();
}
// Both parts, each from its start: the switches and the catapult, then the lock that fills with water, the lift and
// the flying restaurant.
RE_TEST_DATA(the_autopilot_wins_mission_7) {
    if (plays_to_the_victory(game_dir, fcop::kStages[6])) {
        for (const char* line :
             {"destroyed actor 128", "spawner message 71 value 0 to 139", "trigger box 6 entered by 28"})
            check(heard(line), line);
        nothing_unknown();
    }
    if (!plays_to_the_victory(game_dir, fcop::kStages[7])) return;
    for (const char* line : {"trigger box 344 entered by 20", "destroyed actor 38", "destroyed actor 255"})
        check(heard(line), line);
    nothing_unknown();
}
// The five control centres take away the cones, the consoles of the computer are the last.
RE_TEST_DATA(the_autopilot_wins_mission_8) {
    if (!plays_to_the_victory(game_dir, fcop::kStages[8])) return;
    for (const char* line : {"destroyed actor 65935", "destroyed actor 162", "message 60 value 1 to group 5",
                             "destroyed actor 203", "destroyed actor 412", "destroyed actor 400"})
        check(heard(line), line);
    nothing_unknown();
}
// The map lists the second walker, loaded for two players only, before the first one.
RE_TEST_DATA(the_walker_of_mission_8_is_the_one_of_the_first_player) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M4A1", level).empty()) return check(false, "the mission loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    const Mission mission(window, std::move(level), false, say);
    check(mission.where().rfind("at 173.97 ", 0) == 0, "where actor 1 stands: " + mission.where());
}
// Sky Captain (class 37) in the mission.
namespace {

constexpr int kBlueTanks = 29, kBlueChoppers = 30, kBluePoints = 26, kBlueOutposts = 34, kOwner = 40;
// The five of the menu; the sixth, JOKE, is the secret one.
const char* const kOpenMaps[] = {"ConFt", "HK", "Mp", "OVMP", "Slim"};

const fcop::Body* sky_captain(const Mission& mission) {
    for (const fcop::Body& b : mission.combat().bodies())
        if (b.kind == 37 && b.part < 0) return &b;
    return nullptr;
}

}  // namespace

RE_TEST_DATA(precinct_the_opponent_starts_with_the_values_of_its_level) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    for (const char* map : kOpenMaps) {
        for (const auto& [level, hit_points, units] :
             {std::tuple<int, int, int>{0, 250, 0}, {5, 750, 10}, {9, 1250, 10}}) {
            const auto mission = precinct(game_dir, window, fcop::test::wide(map).c_str(), true, level);
            if (!mission) return check(false, "the map loads");
            const std::string at = std::string(map) + " level " + std::to_string(level);
            const fcop::ScriptMachine& vars = mission->scripts();
            const fcop::Body* lead = sky_captain(*mission);
            check(lead && lead->vitals.hit_points == hit_points, "hit points, " + at);
            check(vars.variable(kBlueTanks) + vars.variable(kBlueChoppers) == units, "units at the start, " + at);
            for (int i = 0; i < 4; ++i) check(vars.variable(kOwner + i) == 0, "no outpost is given away, " + at);
        }
    }
}

RE_TEST_DATA(precinct_an_idle_player_loses_against_the_opponent) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    // Mp: there the opponent is shot down on its way to the win.
    const auto mission = precinct(game_dir, window, L"Mp", true);
    if (!mission) return check(false, "the map loads");
    bool alive = true, died = false, came_back = false;
    int points = 0;
    // Who wins is decided by chance, the time it takes varies widely: the opponent needs up to 135000 steps.
    for (int i = 0; i < 200000 && !mission->result(); i += 25) {
        mission->hold(0, 25);
        const fcop::Body* lead = sky_captain(*mission);
        if (!lead) continue;
        const int now = mission->scripts().variable(kRedPoints);
        // Its removal script runs when it has crashed.
        const bool there = lead->alive || lead->falling;
        if (alive && !there) died = true, check(now >= points + 10, "its death gives the player ten points");
        if (!alive && there) came_back = true, check(lead->vitals.hit_points == 250, "it comes back whole");
        alive = there;
        points = now;
    }
    check(died && came_back, "it dies on the way and comes back");
    check(mission->result() && !mission->won(), "lost: " + mission->where());
    nothing_unknown();
}

RE_TEST_DATA(precinct_the_opponent_takes_turrets_and_an_outpost_on_the_open_maps) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    for (const char* map : {"ConFt", "HK", "Mp", "OVMP", "Slim", "JOKE"}) {  // JOKE: the secret one
        const auto mission = precinct(game_dir, window, fcop::test::wide(map).c_str(), true);
        if (!mission) return check(false, "the map loads");
        const std::string at = std::string(map);
        bool turret = false;
        for (int i = 0; i < 60000 && !mission->result(); i += 100) {
            mission->hold(0, 100);
            for (const fcop::Body& b : mission->combat().bodies()) turret |= b.kind == 36 && b.vitals.team == 2;
            if (mission->scripts().variable(kBlueOutposts)) break;
            // An idle player brings it few points: the test hands over the price of one outpost.
            if (turret && mission->scripts().variable(kBluePoints) < 30)
                mission->memory().set_variable(kBluePoints, 30);
        }
        check(turret, "it takes a neutral turret, " + at);
        check(mission->scripts().variable(kBlueOutposts) == 1, "it claims an outpost, " + at);
    }
}
#endif
#ifndef _DEBUG
namespace {

// One open map, with what a player needs to know of it: where the generators of tanks and of the dreadnought are.
struct OpenMap {
    const wchar_t* map;
    float tank_x, tank_z, big_x, big_z;
    // Where an opponent finds the walker when it offers itself, on a map where an idle player does not lose.
    // It drives there in a straight line from the start of its base: that line has to go through the gate.
    float lure_x = 0, lure_z = 0;
    bool lure_drives = false;  // there is no way on foot
};
constexpr OpenMap kMatches[] = {{L"ConFt", 109.5f, -69.6f, 109.5f, -72.6f},
                                {L"HK", 74.5f, -118.75f, 79.9f, -126.4f},
                                {L"Mp", 92.9f, -149.9f, 94.3f, -151.3f},
                                {L"OVMP", 134.1f, -77.2f, 133.9f, -80.1f, 133.4f, -113.0f},
                                {L"Slim", 89.4f, -71.7f, 92.4f, -77.4f, 92.0f, -106.0f, true}};

bool announced() {
    return std::any_of(said.begin(), said.end(), [](const std::string& line) { return line.rfind("radio ", 0) == 0; });
}

// The player buys at its base, a dreadnought when it can and tanks else, and shoots what comes: with inputs only,
// against the opponent at level 1. It goes as a hover, straight from one generator to the other. That does not always
// end within the autopilot's mark, the box of a generator is wider.
void win(const std::string& game_dir, fcop::Window& window, const OpenMap& m) {
    const auto mission = precinct(game_dir, window, m.map, true);
    const std::string name = fcop::utf8(m.map) + ": ";
    if (!mission) return check(false, name + "the map loads");
    const auto value = [&](int i) { return mission->scripts().variable(i); };
    const auto press = [&] {
        mission->hold(fcop::kAction, 1);
        mission->hold(0, 1);
    };
    const auto buy_tanks = [&] {
        while (value(kRedPoints) > 0 && value(kRedTanks) < 20 && !mission->over()) {
            const int before = value(kRedPoints);
            mission->drive_to(m.tank_x, m.tank_z);
            press();
            if (value(kRedPoints) >= before) break;
        }
    };
    for (int round = 0; round < 400 && !mission->over(); ++round) {
        if (value(kRedPoints) >= 50) {
            mission->drive_to(m.big_x, m.big_z);
            press();
        }
        buy_tanks();
        mission->clear(100);
        mission->hold(0, 50);
    }
    const fcop::hud::Result* result = mission->result();
    if (!result) return check(false, name + "the match ends: " + mission->where());
    check(mission->won() && result->won && result->level == 1, name + "won");
    check(result->values[0][1] > 0 && result->values[0][14] > 0, name + "the result counts tanks and points");
    check(announced(), name + "the announcer speaks");
    check(mission->take_win() == 0 && mission->take_win() == -1, name + "the win is handed over once");
    // The map key goes on to the next level, the camera key leaves.
    mission->hold(fcop::kMapKey, 1);
    check(!mission->result() && value(kOpponentLevel) == 1, name + "the next level begins");
    report(*mission);
}

// The player does nothing, or where that is not enough goes up to the opponent again and again.
void offer(Mission& mission, const OpenMap& m) {
    if (m.lure_x == 0) return;
    // The gate of the base opens on the action key.
    mission.hold(fcop::kAction, 1);
    mission.hold(0, 60);
    if (m.lure_drives)
        mission.drive_to(m.lure_x, m.lure_z);
    else
        mission.walk_to(m.lure_x, m.lure_z);
}

void lose(const std::string& game_dir, fcop::Window& window, const OpenMap& m) {
    const auto mission = precinct(game_dir, window, m.map, true);
    const std::string name = fcop::utf8(m.map) + ": ";
    if (!mission) return check(false, name + "the map loads");
    for (int round = 0; round < 400 && !mission->over(); ++round) {
        offer(*mission, m);
        mission->hold(0, 600);
    }
    const fcop::hud::Result* result = mission->result();
    if (!result) return check(false, name + "the match ends: " + mission->where());
    check(!mission->won() && !result->won && mission->take_win() == -1, name + "lost");
    mission->hold(0, 1);
    mission->hold(fcop::kMapKey, 1);
    check(!mission->result() && mission->scripts().variable(kOpponentLevel) == 0, name + "the same level again");
    for (int round = 0; round < 400 && !mission->over(); ++round) {
        offer(*mission, m);
        mission->hold(0, 600);
    }
    mission->hold(0, 1);
    mission->hold(fcop::kView, 1);
    check(mission->leaving(), name + "the camera key leaves");
    report(*mission);
}

}  // namespace

RE_TEST_DATA(precinct_the_player_wins_against_the_opponent_on_every_open_map) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    for (const OpenMap& m : kMatches) win(game_dir, window, m);
}

RE_TEST_DATA(precinct_the_player_loses_against_the_opponent_on_every_open_map) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    for (const OpenMap& m : kMatches) lose(game_dir, window, m);
}
#endif

// The cheats of the PC version: F10 held, the code on F1 to F4, F5.
RE_TEST(cheat_codes_are_typed_with_f10_held) {
    const auto type = [](fcop::CheatKeys& keys, std::string_view code, bool f10) {
        for (const char c : code) {
            keys.step(1u << (c - '1'), f10);
            keys.step(0, f10);
        }
        const fcop::Cheat applied = keys.step(1u << 4, f10);
        keys.step(0, f10);
        return applied;
    };
    fcop::CheatKeys keys;
    for (const fcop::CheatCode& c : fcop::kCheats) {
        keys.step(1u << 5, true);  // F6 forgets what was typed before
        keys.step(0, true);
        check(type(keys, c.keys, true) == c.cheat, "code " + std::string(c.keys));
    }
    check(type(keys, "", true) == fcop::Cheat::Black, "F5 applies the last code again");
    check(type(keys, "1234", true) == fcop::Cheat::None, "a wrong code");
    check(type(keys, "2143", false) == fcop::Cheat::None, "nothing without F10");
    check(type(keys, "2143", true) == fcop::Cheat::Armour, "and then it works");
}

#ifndef _DEBUG
RE_TEST_DATA(cheats_of_the_pc_version_work_in_a_mission) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M2C", level).empty()) return check(false, "mission 1 loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say);
    const auto slot = [&](int i) { return mission.combat().weapon(i); };
    const int full = slot(0).ammo;
    check(mission.command("hold gun 20") && slot(0).ammo < full, "the gun uses its rounds");
    check(mission.command("cheat 24131342") && slot(0).ammo == full, "refilled");
    check(mission.command("cheat 44433341") && slot(0).power > 0, "the gun is powered up");
    check(mission.command("cheat 2224343") && slot(1).power > 0, "the heavy weapon too");
    check(mission.command("cheat 2421324") && slot(2).power > 0, "and the special one");
    const int points = mission.scripts().variable(25);
    check(mission.command("cheat 4243123") && mission.scripts().variable(25) == points + 200, "200 points");

    const auto height = [&] {
        mission.hold(fcop::kJump, 2);
        float top = -1e9f, start = 1e9f;
        for (int i = 0; i < 80; ++i) {
            mission.hold(0, 1);
            float x, y, z;
            std::sscanf(mission.where().c_str(), "at %f %f %f", &x, &y, &z);
            top = std::max(top, y);
            start = std::min(start, y);
        }
        return top - start;
    };
    const float jump = height();
    check(mission.command("cheat 44442312314"), "super jump");
    const float higher = height();
    check(higher > jump * 1.3f, "it jumps higher: " + std::to_string(jump) + " then " + std::to_string(higher));

    check(mission.command("cheat 44114132"), "invulnerable");
    const int ammo = slot(0).ammo, powered = slot(0).power;
    check(mission.command("hold gun 20") && slot(0).ammo == ammo && slot(0).power == powered, "no round used up");
    mission.hold(0, 1);
    check(mission.command("cheat 24243131") && (mission.hold(0, 5), mission.won()), "the mission is won");
}

// The three secret weapons, each by a player's way; what was found goes to the menu and into the saved game, and there
// the fifth weapon of every slot can be picked.
RE_TEST_DATA(the_secret_weapons_are_found_and_the_saved_game_keeps_them) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    fcop::Choice choice;
    const auto run = [&](const wchar_t* map, const fcop::Loadout& weapons, const auto& play) {
        Level level;
        if (!load_level(game, map, level).empty()) return check(false, "the mission loads");
        said.clear();
        Mission mission(window, std::move(level), false, say, weapons);
        mission.secrets(choice.secret);
        play(mission);
        report(mission);
        for (int i = 0; i < 3; ++i) choice.secret[i] = mission.found(i);  // as app/main.cpp on leaving
    };

    // The detours are not fought out: the walker is invulnerable by the PC cheat, and a "place x z" line puts it where
    // no way leads from the route.
    static constexpr const char* kInvulnerable = "cheat 44114132";
    const auto go = [](Mission& mission, const std::vector<std::string>& lines) {
        for (const std::string& line : lines) {
            float x = 0, z = 0;
            if (std::sscanf(line.c_str(), "place %f %f", &x, &z) == 2)
                mission.place(x, z);
            else if (!follows(mission, {line}))
                return false;
        }
        return true;
    };

    // Zuma Beach: the two flamingos with the mortar, then the far one of the six turrets under the grating; a supply
    // station takes its place, down there, reached once the grating has given way late in the mission.
    run(L"M3A", fcop::kStartLoadout, [&](Mission& mission) {
        auto lines =
            detour(route(kRoute2), "goto 88 -117",
                   {"goto 87.5 -117",  "goto 87.5 -120.5",  "hold left 37",       "hold special 30", "hold none 60",
                    "hold special 30", "hold none 60",      "hold special 30",    "hold none 60",    "goto 87.5 -117",
                    "goto 117 -117",   "goto 117.5 -120.5", "goto 115.56 -120.5", "hold special 30", "hold none 60",
                    "hold special 30", "hold none 60",      "hold special 30",    "hold none 60",    "goto 117 -117",
                    "goto 88 -117"});
        // Hunters walk into the line of fire and take the first shells, so each flamingo gets one more than it needs.
        // Flamingo 159 is shot from the north: only stray fire on the way there used to hit it.
        lines = detour(lines, "goto 70.5 -113.5",
                       {"goto 70.6 -112", "goto 70.6 -113.5", "hold special 30", "hold none 90"});
        // After that shot the straight way to the armour station is taken when the walker gets there.
        lines = detour(lines, "goto 86 -96", {"goto 88 -93"});
        lines = detour(lines, "goto 124.1 -81.8",
                       {"place 119 -68.75", "goto 121 -68.75", "hold special 250", "hold none 90", "hold special 30",
                        "hold none 90", "hold special 30", "hold none 90", "place 124.1 -81.8", kInvulnerable});
        lines = detour(
            lines, "kill 65",
            {"hold none 60", "goto 125 -72", "goto 127 -68.75", "hold none 60", "hold action 8", "hold none 90"});
        lines.insert(lines.begin(), kInvulnerable);
        if (go(mission, lines)) check(mission.won(), "the mission is still won: " + mission.where());
    });
    check(!choice.secret[0] && !choice.secret[1] && choice.secret[2], "the Grenade Launcher");

    // Venice Beach: a supply station out in the canal behind the fog, reached as a hover.
    const int rockets[] = {0, 2, 2};
    run(L"OV", fcop::loadout(rockets), [&](Mission& mission) {
        auto lines = route(kRoute4);
        const auto at = std::find(lines.begin(), lines.end(), "drive 200.2 -156");
        check(at != lines.end(), "the route still passes the canal");
        lines.erase(at, lines.end());
        for (const char* line : {"drive 200.2 -156", "drive 200.2 -158", "drive 223 -158", "drive 223 -207",
                                 "hold none 90", "hold action 8", "hold none 60"})
            lines.push_back(line);
        lines.insert(lines.begin(), kInvulnerable);
        go(mission, lines);
    });
    check(!choice.secret[0] && choice.secret[1] && choice.secret[2], "the K-9 Drone");

    // La Brea's sewers have no route yet (mission 6): the walker is set down in front of each of the three spots, the
    // rest is the player's: the switch with the action key, one of the two tanks shot, the station that appears.
    run(L"Un", fcop::kStartLoadout, [&](Mission& mission) {
        if (!follows(mission, {kInvulnerable, "goto 152.6 -67.8", "hold action 8", "hold none 60"})) return;
        mission.place(80, -133);
        if (!follows(mission, {"hold none 30", "kill 173"})) return;
        mission.place(136, -150);
        follows(mission, {"hold none 30", "goto 136 -156", "hold none 60", "hold action 8", "hold none 60"});
    });
    check(choice.secret[0] && choice.secret[1] && choice.secret[2], "the Riot Shield");

    const std::wstring path = fcop::test::exe_folder() + L"\\test-secret.sav";
    fcop::Choice loaded;
    check(fcop::save_game(path, choice) && fcop::load_game(path, loaded), "saved and loaded");
    check(loaded.secret[0] && loaded.secret[1] && loaded.secret[2], "found stays found");
}

// All fifteen weapons of the walker, five of each slot, in a mission.
RE_TEST_DATA(every_weapon_of_the_walker_fires) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    for (int index = 0; index < 5; ++index) {
        Level level;
        if (!load_level(game, L"M2C", level).empty()) return check(false, "mission 1 loads");
        const int picked[] = {index, index, index};
        said.clear();
        Mission mission(window, std::move(level), false, say, fcop::loadout(picked));
        const char* const keys[] = {"hold gun 30", "hold heavy 30", "hold special 30"};
        for (int slot = 0; slot < 3; ++slot) {
            const int before = mission.combat().weapon(slot).ammo;
            mission.command(keys[slot]);
            mission.command("hold none 30");
            // The Riot Shield uses no round at once, it is switched on.
            check(mission.combat().weapon(slot).ammo < before || (slot == 0 && mission.combat().riot_shield().on),
                  "slot " + std::to_string(slot) + " weapon " + std::to_string(index) + " " + mission.where());
        }
    }
}
#endif

#ifndef _DEBUG
// M3B: the zone on the shore at 126.5 -139 counts the walkers that pass. One is enough with one player, and 5 s later
// the shore's enemies are taken away, among them actor 138 (FUT-6116).
RE_TEST_DATA(the_shore_of_mission_3_empties_behind_one_walker) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M3B", level).empty()) return check(false, "mission 3 loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    Mission mission(window, std::move(level), false, say);
    check(mission.scripts().variable(3) == 1, "one player");
    const auto there = [&] {
        const fcop::Body* body = mission.combat().body(138);
        return body && body->alive;
    };
    mission.command("tough");
    check(there(), "actor 138 stands behind the zone");
    mission.place(126.5f, -139);
    mission.hold(0, 250);
    check(!there(), "gone behind the walker: " + mission.where());
}

// M3B: idol act346 names effect 232 (rings) in byte 4 of its damage table. It shows from the start, and nothing hangs
// on an actor whose table names none.
RE_TEST_DATA(effects_from_the_start_show_on_the_actors_whose_table_names_one) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M3B", level).empty()) return check(false, "mission 3 loads");
    std::set<std::uint32_t> named;  // kCarried and an actor
    for (const fcop::Actor& a : level.scene.actors) {
        const auto table = level.effects.damage.find(a.u8(12));
        if (!(a.i32(0) & 0x40000) && table != level.effects.damage.end() && table->second.first)
            named.insert(fcop::kCarried | a.number);
    }
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    Mission mission(window, std::move(level), false, say);
    mission.hold(0, 4);
    std::set<std::uint32_t> ringed;
    for (const fcop::Halo& h : mission.effects().halos())
        if (h.with) ringed.insert(h.with);
    check(ringed.count(fcop::kCarried | 346) == 1, "the idol stands in its rings");
    std::vector<std::uint32_t> all(ringed.begin(), ringed.end());
    for (const fcop::Disc& d : mission.effects().discs())
        if (d.with) all.push_back(d.with);
    for (const fcop::Ripple& r : mission.effects().ripples())
        if (r.with) all.push_back(r.with);
    for (const std::uint32_t with : all)
        check(named.count(with) == 1, "nothing on an actor without one: " + std::to_string(with & ~fcop::kCarried));
}
#endif

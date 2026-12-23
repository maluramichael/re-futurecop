// The mission as the program runs it (app/mission.h): what a death takes back. In an invisible window.
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "mission.h"
#include "re/test.h"
#include "support.h"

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

// The route of mission 1, read when the test runs, without its comments and empty lines.
std::vector<std::string> route(const char* name) {
    std::ifstream in(std::string(FUTURECOP_ROUTES "/") + name);
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty() && line[0] != '#') lines.push_back(line);
    }
    return lines;
}

constexpr const char* kRoute1 = "01_griffith_park.route";
constexpr const char* kRoute2 = "02_zuma_beach.route";
constexpr const char* kRoute3 = "03_la_brea_tar_pits.route";
constexpr const char* kRoute4 = "04_venice_beach.route";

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

#ifndef _DEBUG
void plays_to_the_victory(const std::string& game_dir, const wchar_t* map, const char* name,
                          const fcop::Loadout& weapons = fcop::kStartLoadout) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, map, level).empty()) return check(false, "the mission loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say, weapons);
    for (const std::string& line : route(name))
        if (!mission.command(line)) {
            check(false, "failed: " + line + " " + mission.where());
            return;
        }
    check(mission.won() && !heard("mission restarted"), "won without dying once: " + mission.where());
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
                                  bool opponent = false, int level_of_opponent = 0) {
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, map, level).empty()) return nullptr;
    if (!opponent) without_opponent(level);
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
    nothing_unknown();
}

RE_TEST_DATA(precinct_blue_tanks_in_the_red_base_lose_confluence) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    const auto mission = precinct(game_dir, window, L"ConFt");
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
}

// Not in the leak build: there a case runs twice without optimisation and takes over five minutes. The builds with
// optimisation run them, the one with AddressSanitizer too.
#ifndef _DEBUG
// The way a player goes: the sub boss opens the gate, then the red, blue and green switch.
RE_TEST_DATA(the_autopilot_wins_mission_1) {
    plays_to_the_victory(game_dir, L"M2C", kRoute1);
    for (const char* line :
         {"destroyed actor 178", "message 46 value 1 to 435", "message 46 value 1 to 448", "message 46 value 1 to 475"})
        check(heard(line), line);
}
RE_TEST_DATA(the_autopilot_wins_mission_2) {
    plays_to_the_victory(game_dir, L"M3A", kRoute2);
    nothing_unknown();
}
// With the Fusion Torpedo as the heavy weapon, as picked in the menu.
RE_TEST_DATA(the_autopilot_wins_mission_3) {
    const int picked[] = {0, 3, 0};
    plays_to_the_victory(game_dir, L"M3B", kRoute3, fcop::loadout(picked));
    nothing_unknown();
}
// With the Hypervelocity Rockets and the Plasma Flare.
RE_TEST_DATA(the_autopilot_wins_mission_4) {
    const int picked[] = {0, 2, 2};
    plays_to_the_victory(game_dir, L"OV", kRoute4, fcop::loadout(picked));
    nothing_unknown();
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

RE_TEST_DATA(precinct_an_idle_player_loses_against_the_opponent_confluence) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    const auto mission = precinct(game_dir, window, L"ConFt", true);
    if (!mission) return check(false, "the map loads");
    bool alive = true, died = false, came_back = false;
    int points = 0;
    for (int i = 0; i < 40000 && !mission->result(); i += 25) {
        mission->hold(0, 25);
        const fcop::Body* lead = sky_captain(*mission);
        if (!lead) continue;
        const int now = mission->scripts().variable(kRedPoints);
        if (alive && !lead->alive) died = true, check(now >= points + 10, "its death gives the player ten points");
        if (!alive && lead->alive) came_back = true, check(lead->vitals.hit_points == 250, "it comes back whole");
        alive = lead->alive;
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
    for (const char* map : kOpenMaps) {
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
    int batch = 1;  // the player goes shopping from this many points on
    // Where the walker waits between two visits, so that its own tanks get past it.
    float wait_x = 0, wait_z = 0;
    bool drives = false;  // the base stands on the water: the player keeps to the hover and goes straight
    // Where an opponent finds the walker when it offers itself, on a map where an idle player does not lose.
    float lure_x = 0, lure_z = 0;
};
constexpr OpenMap kMatches[] = {{L"ConFt", 109.5f, -69.6f, 109.5f, -72.6f},
                                {L"HK", 74.5f, -118.75f, 79.9f, -126.4f, 1, 0, 0, true},
                                {L"Mp", 92.9f, -149.9f, 94.3f, -151.3f},
                                {L"OVMP", 134.1f, -77.2f, 133.9f, -80.1f, 8, 128.0f, -66.9f, false, 128.0f, -144.0f},
                                {L"Slim", 89.4f, -71.7f, 92.4f, -77.4f, 20}};

bool announced() {
    return std::any_of(said.begin(), said.end(), [](const std::string& line) { return line.rfind("radio ", 0) == 0; });
}

// The player buys at its base, a dreadnought when it can and tanks else, and shoots what comes: with inputs only,
// against the opponent at level 1.
void win(const std::string& game_dir, fcop::Window& window, const OpenMap& m) {
    const auto mission = precinct(game_dir, window, m.map, true);
    const std::string name = std::string(m.map, m.map + std::wcslen(m.map)) + ": ";
    if (!mission) return check(false, name + "the map loads");
    const auto value = [&](int i) { return mission->scripts().variable(i); };
    const auto go = [&](float x, float z) {
        // The hover does not always stop within the autopilot's mark, the box of a generator is wider.
        if (m.drives) return mission->drive_to(x, z), true;
        return mission->walk_to(x, z);
    };
    const auto press = [&] {
        mission->hold(fcop::kAction, 1);
        mission->hold(0, 1);
    };
    const auto buy_tanks = [&] {
        while (value(kRedPoints) > 0 && value(kRedTanks) < 20 && !mission->over()) {
            const int before = value(kRedPoints);
            if (!go(m.tank_x, m.tank_z)) break;
            press();
            if (value(kRedPoints) >= before) break;
        }
    };
    for (int round = 0; round < 400 && !mission->over(); ++round) {
        if (value(kRedPoints) >= 50) {
            go(m.big_x, m.big_z);
            press();
            buy_tanks();
        }
        if (value(kRedPoints) >= m.batch) buy_tanks();
        if (m.wait_x != 0) go(m.wait_x, m.wait_z);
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
}

// The player does nothing, or where that is not enough walks up to the opponent again and again.
void lose(const std::string& game_dir, fcop::Window& window, const OpenMap& m) {
    const auto mission = precinct(game_dir, window, m.map, true);
    const std::string name = std::string(m.map, m.map + std::wcslen(m.map)) + ": ";
    if (!mission) return check(false, name + "the map loads");
    for (int round = 0; round < 400 && !mission->over(); ++round) {
        if (m.lure_x != 0) mission->walk_to(m.lure_x, m.lure_z);
        mission->hold(0, 600);
    }
    const fcop::hud::Result* result = mission->result();
    if (!result) return check(false, name + "the match ends: " + mission->where());
    check(!mission->won() && !result->won && mission->take_win() == -1, name + "lost");
    mission->hold(0, 1);
    mission->hold(fcop::kMapKey, 1);
    check(!mission->result() && mission->scripts().variable(kOpponentLevel) == 0, name + "the same level again");
    for (int round = 0; round < 400 && !mission->over(); ++round) {
        if (m.lure_x != 0) mission->walk_to(m.lure_x, m.lure_z);
        mission->hold(0, 600);
    }
    mission->hold(0, 1);
    mission->hold(fcop::kView, 1);
    check(mission->leaving(), name + "the camera key leaves");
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

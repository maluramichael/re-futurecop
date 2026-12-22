// The mission as the program runs it (app/mission.h): what a death takes back. In an invisible window.
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "mission.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

std::vector<std::string> said;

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

// No route can cheat: only what a player can do, no place, die or radio.
void only_a_players_commands(const char* name) {
    const std::vector<std::string> lines = route(name);
    check(!lines.empty() && lines.back() == "won",
          std::string("the route is there and ends with the victory: ") + name);
    for (const std::string& line : lines) {
        const std::string verb = line.substr(0, line.find(' '));
        check(verb == "hold" || verb == "goto" || verb == "kill" || verb == "won", "a player's command: " + line);
    }
}

#ifndef _DEBUG
void plays_to_the_victory(const std::string& game_dir, const wchar_t* map, const char* name) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, map, level).empty()) return check(false, "the mission loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say);
    for (const std::string& line : route(name))
        if (!mission.command(line)) {
            check(false, "failed: " + line + " " + mission.where());
            return;
        }
    check(mission.won() && !heard("mission restarted"), "won without dying once: " + mission.where());
}
#endif

}  // namespace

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

RE_TEST(the_routes_hold_only_what_a_player_can_do) {
    only_a_players_commands(kRoute1);
    only_a_players_commands(kRoute2);
}

// Not in the leak build: there a case runs twice without optimisation and takes over five minutes. The builds with
// optimisation run them, the one with AddressSanitizer too.
#ifndef _DEBUG
RE_TEST_DATA(the_autopilot_wins_mission_1) {
    plays_to_the_victory(game_dir, L"M2C", kRoute1);
}
RE_TEST_DATA(the_autopilot_wins_mission_2) {
    plays_to_the_victory(game_dir, L"M3A", kRoute2);
    for (const std::string& line : said)
        check(line.find("unhandled") == std::string::npos && line.find("unknown") == std::string::npos,
              "nothing the engine does not know: " + line);
}
#endif

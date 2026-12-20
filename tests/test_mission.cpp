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
std::vector<std::string> route() {
    std::ifstream in(FUTURECOP_ROUTES "/01_griffith_park.route");
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty() && line[0] != '#') lines.push_back(line);
    }
    return lines;
}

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

// No route can cheat: only what a player can do, no place, die or radio.
RE_TEST(the_route_of_mission_1_holds_only_what_a_player_can_do) {
    check(!route().empty(), "the route is there");
    for (const std::string& line : route()) {
        const std::string verb = line.substr(0, line.find(' '));
        check(verb == "hold" || verb == "goto" || verb == "kill" || verb == "won", "a player's command: " + line);
    }
}

// Not in the leak build: there the case runs twice without optimisation and takes over five minutes. The builds with
// optimisation run it, the one with AddressSanitizer too.
#ifndef _DEBUG
RE_TEST_DATA(the_autopilot_wins_mission_1) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M2C", level).empty()) return check(false, "mission 1 loads");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    said.clear();
    Mission mission(window, std::move(level), false, say);
    for (const std::string& line : route())
        if (!mission.command(line)) {
            check(false, "failed: " + line + " " + mission.where());
            return;
        }
    check(mission.won() && !heard("mission restarted"), "won without dying once: " + mission.where());
}
#endif

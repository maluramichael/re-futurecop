// What Crime War shows between the deed that decides a mission and the film or the restart (docs/menue.md).
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "data/mission_file.h"
#include "data/scripts.h"
#include "data/speech.h"
#include "mission.h"
#include "re/test.h"
#include "sim/player.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kEndCountdown = 2;                                // a pointed variable
constexpr int kDestroy = 60, kToActor = 0x38;                   // a message and the operation that sends it
constexpr std::uint32_t kTowers[] = {110, 345}, kCannon = 358;  // of mission 1

// What the mission said. Mission::Say is a plain function pointer, so the lines cannot belong to a Run.
std::vector<std::string>& said() {
    static std::vector<std::string> lines;
    return lines;
}

bool heard(const std::string& line) {
    return std::find(said().begin(), said().end(), line) != said().end();
}

// Mission 1 in an invisible window.
struct Run {
    explicit Run(const std::string& game_dir) {
        _putenv_s("FUTURECOP_BACKGROUND", "1");
        said().clear();
        fcop::GameData game;
        game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
        Level level;
        const bool loaded = load_level(game, L"M2C", level).empty();
        check(loaded, "mission 1 loads");
        if (!loaded) return;
        const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
        window = std::make_unique<fcop::Window>(L"test", 640, 480, black);
        mission = std::make_unique<Mission>(*window, std::move(level), false,
                                            [](const std::string& line) { said().push_back(line); });
    }
    std::unique_ptr<fcop::Window> window;
    std::unique_ptr<Mission> mission;
};

struct Ending {
    int countdown = 0;
    std::vector<int> radio;  // the messages of the script, in its order
};

// The script when it sets the countdown of the end, else a countdown of 0.
Ending ending_of(const fcop::Code& code, std::size_t at) {
    Ending e;
    const std::vector<fcop::Instruction> ops = fcop::disassemble(code, at).ops;
    for (std::size_t i = 0; i < ops.size(); ++i) {
        const char* op = fcop::op_name(ops[i].op);
        const std::string name = op ? op : "";
        if (i >= 1 && name.rfind("radio", 0) == 0) e.radio.push_back(ops[i - 1].value);
        if (i >= 2 && name == "set pointed variable" && ops[i - 1].value == kEndCountdown)
            e.countdown = ops[i - 2].value;
    }
    return e;
}

std::vector<Ending> endings_of(const fcop::MissionScripts& s) {
    std::vector<Ending> out;
    const auto look = [&](const fcop::Code& code, std::size_t at) {
        if (at >= code.size()) return;
        if (Ending e = ending_of(code, at); e.countdown > 0) out.push_back(std::move(e));
    };
    for (const auto& [number, actor] : s.actors)
        for (const std::uint32_t at : actor.slot) look(s.code, at);
    for (const fcop::ScriptTimer& t : s.timers) look(s.timer_code, t.action);
    return out;
}

// The messages of an ending that come with a picture.
std::vector<const fcop::SpeechClip*> pictures_of(const Ending& e, const fcop::MissionScripts& scripts,
                                                 const std::vector<fcop::SpeechClip>& clips) {
    std::vector<const fcop::SpeechClip*> out;
    for (const int message : e.radio)
        for (const fcop::SpeechClip& c : clips)
            if (c.frames && c.name == scripts.radio.at(static_cast<std::size_t>(message))) out.push_back(&c);
    return out;
}

}  // namespace

// The running original (tools/oracle, scenarios/mission_end.txt): the death of the cannon queues message 12, 225 steps
// later the mission is won. Nothing but the picture of that message is shown.
RE_TEST_DATA(mission_end_of_a_win_shows_the_picture_of_its_radio_message) {
    const Run run(game_dir);
    if (!run.mission) return;
    Mission& mission = *run.mission;
    mission.place(131.53f, -94.77f);  // before the observatory, where the towers wake up
    mission.hold(0, 10);
    for (const std::uint32_t tower : kTowers) {
        mission.post(kToActor, static_cast<int>(tower), kDestroy, 1);
        mission.hold(0, 5);
    }
    mission.place(129, -105.5f);
    for (int quiet = 0; quiet < 40;) {  // the messages of the towers go first
        mission.hold(0, 1);
        quiet = mission.where().find(" radio ") == std::string::npos ? quiet + 1 : 0;
        if (mission.ticks() > 400000) return check(false, "the radio comes to rest");
    }
    check(!mission.hud_state().video, "no picture before the end");
    mission.post(kToActor, static_cast<int>(kCannon), kDestroy, 1);
    int steps = 0, shown = 0;
    for (; steps < 400 && !mission.won(); ++steps) {
        mission.hold(0, 1);
        shown += mission.hud_state().video != nullptr;
    }
    check(heard("radio 1_01_26"), "message 12 is on the air");
    check(shown >= 112 && shown <= 114, "its picture stays three seconds, steps: " + std::to_string(shown));
    check(steps >= 225 && steps <= 227, "won after six seconds, steps: " + std::to_string(steps));
    check(!mission.result(), "no result screen");
}

// Every script that ends a mission of Crime War sends a message with one and the same picture, and the countdown leaves
// it time. Only the first part of mission 7 goes on without.
RE_TEST_DATA(mission_end_of_every_map_has_the_same_picture) {
    std::vector<std::uint32_t> first;
    for (const char* name : {"M2C", "M3A", "M3B", "OV", "M1A1", "M4A1", "LAX1", "LAX2"}) {
        const std::string map = name;
        const fcop::MissionFile file =
            fcop::load_mission(fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\" + fcop::test::wide(name));
        const fcop::MissionScripts scripts = fcop::load_scripts(file);
        const std::vector<fcop::SpeechClip> clips = fcop::load_speech(file);
        const std::vector<Ending> endings = endings_of(scripts);
        check(!endings.empty(), map + ": a script ends it");
        for (const Ending& e : endings) {
            const std::vector<const fcop::SpeechClip*> shown = pictures_of(e, scripts, clips);
            check(shown.size() == (map == "LAX1" ? 0u : 1u), map + ": pictures " + std::to_string(shown.size()));
            if (shown.empty()) continue;
            if (first.empty()) first = shown[0]->picture;
            check(shown[0]->picture == first, map + ": the picture of mission 1");
            check(shown[0]->frames * fcop::kVideoTicks == 900 && e.countdown > 900,
                  map + ": three seconds, countdown " + std::to_string(e.countdown));
        }
    }
}

// The running original (tools/oracle, scenarios/mission_end.txt): 113 steps after the death the mission loads again,
// and until then the picture of the mission stays with its displays.
RE_TEST_DATA(mission_end_of_a_death_is_the_restart_after_three_seconds) {
    const Run run(game_dir);
    if (!run.mission) return;
    Mission& mission = *run.mission;
    mission.hold(0, 400);
    said().clear();
    mission.die();
    int steps = 0;
    for (; steps < 300 && !heard("mission restarted"); ++steps) mission.hold(0, 1);
    check(steps == 114, "it begins again after 113 steps, in the step: " + std::to_string(steps));
    const bool sound = std::any_of(said().begin(), said().end(),
                                   [](const std::string& line) { return line.rfind("sound 24 ", 0) == 0; });
    check(sound, "the sound of a lost walker");
    check(!mission.won() && !mission.result(), "neither won nor a result screen");
}

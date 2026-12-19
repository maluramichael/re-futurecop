#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "data/scripts.h"
#include "sim/combat.h"
#include "sim/enemies.h"
#include "sim/player.h"
#include "sim/radio.h"
#include "sim/script.h"

// The mission logic at work: it decides when a script runs and carries out what the script asks of radio and
// spawners. The rules are read from the original program; docs/formate.md lists them and what is left out.
namespace fcop {

// Flags of a trigger box.
constexpr int kBoxTakes = 0x01;  // takes out who steps in, unless it is the player
constexpr int kBoxStays = 0x02;  // fires every step while somebody is in, else only once
constexpr int kBoxOff = 0x10;    // until a script switches it on

// A message the engine has no use for yet: doors, lifts, path nodes, marks on the map.
struct Message {
    int op = 0, to = 0, message = 0, value = 0;
};

class Triggers {
public:
    // seed for the random numbers of a new game.
    Triggers(const MissionScripts& scripts, unsigned seed);
    Triggers(const Triggers&) = delete;
    Triggers& operator=(const Triggers&) = delete;

    // As the mission begins, before anything is built from the scene: the actors whose load condition fails leave it.
    void load(Scene& scene);
    // Once the sim stands: the load actions of the actors that stayed. All four have to outlive the triggers.
    void start(Scene& scene, Combat& combat, Enemies& enemies, Radio& radio);
    // For Enemies::step: the spawn condition and what follows a spawn.
    SpawnScript spawns();
    // One step, after the combat's: timers, timed events, trigger boxes and what happened to actors in this step.
    // true when a box took an actor out of the scene.
    bool step(const Player& player, World& world, const std::vector<Hit>& hits,
              const std::vector<std::uint32_t>& destroyed, const std::vector<std::uint32_t>& fired,
              const std::vector<std::uint32_t>& served);

    const ScriptMachine& machine() const { return machine_; }
    // Every unhandled message once, in the order of their first appearance.
    const std::vector<Message>& unhandled() const { return unhandled_; }
    // What happened since the last call, for the developer log.
    std::vector<std::string> take_log();

private:
    struct Box {
        TriggerBox at;
        bool on = true, used = false, inside = false;
    };
    int act(int op, int a, int b, int c);
    int radio(int op, std::size_t message);
    void message(int op, int to, int what, int value);
    void run(std::uint32_t actor, Slot slot, int argument, int other);
    void report(const std::string& text);  // once
    int flags_of(std::uint32_t actor) const;
    void removed(std::uint32_t actor, int argument);
    bool boxes(const Player& player, World& world);
    void timers();

    const MissionScripts& scripts_;
    ScriptMachine machine_;
    Scene* scene_ = nullptr;
    Combat* combat_ = nullptr;
    Enemies* enemies_ = nullptr;
    Radio* radio_ = nullptr;
    std::vector<Box> boxes_;
    std::vector<ScriptTimer> timers_;
    std::vector<int> countdown_;
    std::vector<Message> unhandled_;
    std::set<std::tuple<int, int, int, int>> seen_;
    std::set<std::string> reported_;
    std::vector<std::string> log_;
    int player_ = -1;  // its actor number
};

}  // namespace fcop

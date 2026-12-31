#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "data/scripts.h"
#include "sim/combat.h"
#include "sim/enemies.h"
#include "sim/force_field.h"
#include "sim/movers.h"
#include "sim/player.h"
#include "sim/radio.h"
#include "sim/script.h"

// The mission logic at work: it decides when a script runs and carries out what the script asks of radio,
// spawners and actors (sim/messages.cpp). The rules are read from the original program; docs/formate.md lists them and
// what is left out.
namespace fcop {

// Flags of a trigger box.
constexpr int kBoxTakes = 0x01;   // takes out who steps in, unless it is the player
constexpr int kBoxAction = 0x04;  // only in the step the action key goes down
constexpr int kBoxCamera = 0x40;  // the zone cameras hold while the player stands in it
// Only a contact trigger: runs its use script when a message switches it on.
constexpr int kContactRunsOnSwitch = 0x20;

// A message of a script, and in unhandled() one that had no effect.
struct Message {
    int op = 0, to = 0, message = 0, value = 0;
};

// How the mission stands: the scripts end it with a countdown, won when variable 16 has reached variable 17.
enum class Outcome { Running, Won, Lost };

// What the result screen of Precinct Assault counts for one side, as the program does. counts, by twos: tanks, jet
// choppers, dreadnoughts and flying fortresses lost and made (which is which is field 9 of the spawner), then
// neutral turrets broken and taken, then walkers killed and lost. Times are ticks of 1/300 s, 0 never.
struct Tally {
    int counts[12] = {};
    int first_death = 0, first_outpost = 0;
};
enum TallyCount { kLostUnits = 0, kMadeUnits = 1, kBrokeTurrets = 8, kTookTurrets, kWalkerKills, kWalkerDeaths };

class Triggers {
public:
    // seed for the random numbers of a new game.
    Triggers(const MissionScripts& scripts, unsigned seed);
    Triggers(const Triggers&) = delete;
    Triggers& operator=(const Triggers&) = delete;

    // difficulty: 0 hard, 1 normal, 2 easy, as the menu counts; script variable 2.
    // As the mission begins, before anything is built from the scene: the actors whose load condition fails leave it.
    // weapons: the player's, the conditions of the weapon definitions ask for them.
    void load(Scene& scene, const Loadout& weapons = kStartLoadout, int difficulty = kNormal);
    // Once the sim stands: the load actions of the actors that stayed. All six have to outlive the triggers.
    void start(Scene& scene, Combat& combat, Enemies& enemies, Movers& movers, ForceFields& fields, Radio& radio);
    // For Enemies::step: the spawn condition and what follows a spawn.
    SpawnScript spawns();
    // One step, after the combat's: timers, timed events, self-running use scripts, trigger boxes, what happened to
    // actors in this step and the messages sent since the last one. action: the key went down in this step. true when
    // the scene changed: an actor left it, or a mark on the map did.
    bool step(const Player& player, World& world, const std::vector<Hit>& hits,
              const std::vector<std::uint32_t>& destroyed, const std::vector<std::uint32_t>& fired,
              const std::vector<std::uint32_t>& served, bool action = false);

    Outcome outcome() const { return outcome_; }
    // The cheat of the PC version: the mission ends as won, a match of Precinct Assault for the player.
    void win();
    // As a script would send it; arrives with the next step. For tests.
    void post(int op, int to, int what, int value) { act(op, to, what, value); }
    // The walker comes back in Precinct Assault: its removal script runs then, it moves ten points to the other side.
    void walker_back() { removed(static_cast<std::uint32_t>(player_), 0); }
    // The walker has just died in Precinct Assault. by: who hurt it last, 0 nobody.
    void walker_died(std::uint32_t by);
    // 0 red, 1 blue.
    const Tally& tally(int side) const { return tally_[side]; }
    // The loop sounds the scripts gave to actors since the last call, 0 for silence.
    std::map<std::uint32_t, int> take_sounds() { return std::exchange(sounds_, {}); }
    // A camera box that is still there holds the player, switched on or not. Height does not count.
    bool camera_zone(const Player& player) const;
    // Where a teleporter has sent the player since the last call, false nowhere.
    bool take_sent(Vec3& to) {
        to = sent_to_;
        return std::exchange(sent_, false);
    }
    // The sound a script wants played once, 0 none: pointed variable 3 (program: PlayPendingSound).
    int take_cue() {
        const int code = machine_.pointed(3);
        machine_.set_pointed(3, 0);
        return code;
    }
    // The camera view a script has asked for since the last call, -1 none.
    int take_view() { return std::exchange(view_, -1); }
    // The effects that hang on actors, as actor and effect.
    const std::set<std::pair<std::uint32_t, int>>& attached() const { return attached_; }
    // One an actor has from the start, message 101 takes it down as well.
    void attach(std::uint32_t actor, int effect) { attached_.insert({actor, effect}); }
    const ScriptMachine& machine() const { return machine_; }
    ScriptMachine& machine() { return machine_; }
    // Every message without effect once, in the order of their first appearance.
    const std::vector<Message>& unhandled() const { return unhandled_; }
    // What happened since the last call, for the developer log.
    std::vector<std::string> take_log();

private:
    struct Box {
        TriggerBox at;
        bool on = true, used = false, inside = false;
    };
    int act(int op, int a, int b, int c);
    int hit_points(int actor, int property);
    void to_spawner(bool group, int a, int b, int c);
    bool at_once(int a, int b, int c);
    void set_node(int net, int blocked, int node);
    int radio(int op, std::size_t message);
    void message(int op, int to, int what, int value);
    bool scenery(std::uint32_t number, int what, int value);
    // A lift or a station that waits for its spawner: they are built with the mission and step in here.
    bool arrive(std::uint32_t spawner, bool on);
    void run(std::uint32_t actor, Slot slot, int argument, int other);
    void report(const std::string& text);  // once
    int flags_of(std::uint32_t actor) const;
    // Class and flags as the file has them; 0 and 0 for a number without an actor.
    std::pair<int, int> about(std::uint32_t actor) const;
    void removed(std::uint32_t actor, int argument);
    // Precinct Assault: a point for a side, 0 red and 1 blue; a neutral turret taken, and a taken one gone.
    void point(int side);
    void taken(const Taken& turret);
    void lost(std::uint32_t turret);
    bool boxes(const Player& player, World& world, bool action);
    int toucher_of(const TriggerBox& box, const Transform& place, const Player& player) const;
    bool touched(std::size_t n, int toucher, bool entered, World& world, bool action);
    // Where the box of class 38 is now, with the actor it rides on. false when that one is gone.
    bool ride(TriggerBox& box, Transform& place, World& world);
    void timers();
    void self_use(const Player& player);
    // sim/messages.cpp
    bool deliver(World& world);
    std::vector<std::uint32_t> targets(const Message& m) const;
    bool apply(std::uint32_t target, int message, int value, World& world, bool& changed);
    bool contact(std::uint32_t target, int message, int value);
    // true when it took scenery out of the scene.
    bool damage(std::uint32_t target, int value, Body* body, World& world);
    void gone(std::uint32_t actor, int argument, World& world);

    const MissionScripts& scripts_;
    ScriptMachine machine_;
    Scene* scene_ = nullptr;
    Combat* combat_ = nullptr;
    Enemies* enemies_ = nullptr;
    Movers* movers_ = nullptr;
    ForceFields* fields_ = nullptr;
    Radio* radio_ = nullptr;
    Vec3 sent_to_;
    bool sent_ = false;
    std::vector<Box> boxes_;
    std::vector<ScriptTimer> timers_;
    std::vector<int> countdown_;
    std::vector<Message> queue_, unhandled_;
    std::map<std::uint32_t, int> ridden_;                 // the frame of the actors that carry a box
    std::set<std::uint32_t> gone_;                        // taken out by a message
    std::map<std::uint32_t, std::pair<int, int>> units_;  // spawner to side and kind of unit, Precinct Assault only
    Tally tally_[2];
    int ticks_ = 0;
    std::map<std::uint32_t, std::pair<int, int>> about_;  // number to class and flags
    std::set<std::pair<std::uint32_t, int>> attached_;
    std::map<std::uint32_t, int> sounds_;
    bool changed_ = false;  // a script changed the scenery in this step
    Outcome outcome_ = Outcome::Running;
    std::set<std::tuple<int, int, int, int>> seen_;
    std::set<std::string> reported_;
    std::vector<std::string> log_;
    int player_ = -1;  // its actor number
    int view_ = -1;
    int self_use_ = 0;        // ticks until the next actor runs its use script on its own
    std::uint32_t self_ = 0;  // the one that did last
};

}  // namespace fcop

#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "data/scene.h"
#include "sim/combat.h"
#include "sim/enemy.h"
#include "sim/player.h"
#include "sim/script.h"
#include "sim/supplies.h"
#include "sim/world.h"

// The other actors that act: who shoots, drives and walks on the paths, comes out of spawners and changes hands. The
// rules are read from the original program, docs/kampf.md says which parts are the engine's own. Only what runs without
// the mission script.
namespace fcop {

// A neutral turret that somebody took in this step.
struct Taken {
    std::uint32_t turret = 0, by = 0;  // by 0: the player
    int side = 0;
};

// What the mission script has to say to a spawn: whether it happens, and what follows it.
struct SpawnScript {
    std::function<bool(std::uint32_t spawner)> allowed;
    std::function<void(std::uint32_t spawner, std::uint32_t made)> made;
};

class Enemies {
public:
    // Marks the instances that move and takes the spawners' models out of the scene, so build this before Combat.
    explicit Enemies(Scene& scene);
    // One step, after the player's and before the combat's. The boxes of those on a path go along in the world.
    void step(Scene& scene, Combat& combat, Player& player, World& world, const SpawnScript& script = {});
    // Sky Captain, after the load actions of the scripts have run: its level from variable 19, the orders cleared.
    void muster(Combat& combat, const Player& player, ScriptMachine& variables);
    // One step of Sky Captain before step(): it decides, buys through the variables, goes home, dies and comes back.
    void command(Scene& scene, Combat& combat, const Player& player, ScriptMachine& variables, Supplies& supplies);
    // Something happened that the program tells it about: it thinks again at once.
    void replan();
    // The messages of a script to the spawner of this actor number, or with group to all spawners of that group
    // (field 9): switch it on or off, or have it make one now. Returns how many spawners heard it.
    int enable(std::uint32_t who, bool group, bool on);
    int spawn_now(std::uint32_t who, bool group);
    // A script's message to one living actor: 7 go to node value, 19 stop (0) or go, 22 its speed, 30 weapons off (0)
    // or on, 31 to 35 whom they shoot at, 38 another weapon, 45 stop (0) turning or go on, 85 a pop-up hides (0) or
    // comes out, 86 the speed of its resting animations. false when the message means nothing to it.
    bool order(std::uint32_t actor, int message, int value);
    // Neutral turrets go to who is near: to the player on the action key, to a tank or an opponent at once.
    std::vector<Taken> take_over(Scene& scene, Combat& combat, const Player& player, bool action);
    // Who came to the end of its way since the last call and goes from the mission there.
    std::vector<std::uint32_t> take_left() { return std::exchange(left_, {}); }
    // Writes where the movers are into their instances.
    void pose(Scene& scene) const;

    const std::vector<Enemy>& all() const { return enemies_; }
    const Enemy* find(std::uint32_t actor) const;

private:
    struct Spawner {
        Actor actor;
        std::vector<Instance> parts;
        Bounds box = kNothing;
        int wait = 0, made = 0;
        bool off = false;  // waits for a script
        int asked = 0;     // spawns a script asked for
        int alive = 0;     // of its copies
    };
    template <class Fn>
    int each_spawner(std::uint32_t who, bool group, Fn fn);
    int first_wait(const Actor& spawner);  // ticks until its first actor
    void drop_lost_parts(Scene& scene, Combat& combat, World& world);
    void run_spawners(Scene& scene, Combat& combat, World& world, const SpawnScript& script);
    void spawn(std::size_t n, Scene& scene, Combat& combat, World& world, const SpawnScript& script);
    Enemy make(const Scene& scene, const Actor& actor, const std::vector<Instance>& parts);
    // The guns of an actor, one from the gun block at that field.
    void arm(Enemy& enemy, const Actor& actor) const;
    void add_gun(Enemy& enemy, const Actor& actor, std::size_t offset, int part = -1) const;
    void move(Enemy& enemy, const Combat& combat, const Player& player, const World& world);
    void advance(Enemy& enemy, const Combat& combat, const Player& player, const World& world);
    // Whoever could be in the way of a vehicle, and the braking of all that drive.
    struct Obstacle;
    std::vector<Obstacle> obstacles(const Combat& combat, const Player& player) const;
    void brake(const Combat& combat, const Player& player);
    void brake_for(Enemy& enemy, const Obstacle& ahead);
    // Where each actor is aimed at (Body::middle).
    void set_middles(const Scene& scene, Combat& combat) const;
    // Stands the World's bodies where the parts are shown.
    void place_solids(const Scene& scene, World& world) const;
    // How the parts of an actor move, as Instance::moves.
    static Transform place_of(const Enemy& e, const Instance& part);  // one of its parts, where it is now
    static bool turret(const Enemy& e);
    // The middle of the model that fires, as it stands: a turret turns and tilts by the line from there.
    static Vec3 gun_middle(const Enemy& e, const EnemyWeapon& w, const Combat& combat);
    static int moves(const Enemy& enemy, const Actor& actor, const Instance& part);
    // Where a gun shoots from, the way to its target from there and whether nothing is between.
    struct Sight {
        Vec3 muzzle;
        float away = 0, bearing = 0, rise = 0;  // rise: cells the target is over the muzzle
        float tilt = 0;                         // of the line from the actor's middle, radians
        bool clear = false;
        Vec3 stray{};  // what the gun's flags add to the unit way there
    };
    // Hands a part of the actor to the guns that shoot from it.
    static void mount_guns(Enemy& enemy, const Scene& scene, const Instance& part, std::uint32_t last);
    Vec3 muzzle(const Enemy& enemy, const EnemyWeapon& weapon, const Combat& combat) const;
    // target 0: the player.
    Sight sight(const Enemy& enemy, const EnemyWeapon& weapon, std::uint32_t target, const Combat& combat,
                const Player& player, const World& world) const;
    // Whether the gun block is meant for the player, or for somebody else.
    bool wants_player(const Enemy& enemy, const GunBlock& block, const Combat& combat) const;
    static bool wants(const GunBlock& block, const Body& body);
    // Looks for the target of a gun. false when there is none.
    bool look(const Enemy& enemy, EnemyWeapon& weapon, const Combat& combat, const Player& player,
              const World& world) const;
    // Runs reload and delay of a gun by one step: true when it is loaded. aimed: whether the loaded shot may go.
    // ready does both.
    static bool load(EnemyWeapon& weapon);
    static bool aimed(const Enemy& enemy, const EnemyWeapon& weapon, const Sight& sight);
    bool ready(const Enemy& enemy, EnemyWeapon& weapon, Sight& sight);
    void scatter(const EnemyWeapon& weapon, Sight& sight);               // draws where the next shot strays to
    static bool dropped(const Enemy& enemy, const EnemyWeapon& weapon);  // type 8 on the move
    void hold_back(EnemyWeapon& weapon);                                 // a loaded shot that was blocked
    static void fire(const Enemy& enemy, EnemyWeapon& weapon, const Sight& sight, Combat& combat, Player& player,
                     World& world);
    void shoot(Enemy& enemy, Combat& combat, Player& player, World& world);
    // The parts of shoot(): who each gun sees and the first bearing, the turn of the guns, the shots.
    struct Watch {
        bool looks = false;  // one of its guns sees a target
        float bearing = 0;   // to the target of the first such gun
    };
    Watch watch(Enemy& enemy, Combat& combat, Player& player, World& world);
    static void turn_guns(Enemy& enemy, bool up, const Watch& seen, const Combat& combat);
    void fire_guns(Enemy& enemy, Combat& combat, Player& player, World& world);
    void peek(Enemy& enemy, Scene& scene, Combat& combat, Player& player, World& world);
    // The parts of peek() (sim/enemies_popup.cpp).
    int hide_wait(const PopUp& popup, int ticks);
    bool asked(Enemy& enemy, const Combat& combat, const Player& player, const World& world);
    void next_hide(Enemy& enemy, const Combat& combat, const Player& player, const World& world);
    void play_hide(Enemy& enemy, Combat& combat, Player& player, World& world);
    void fire_shots(Enemy& enemy, Combat& combat, Player& player, World& world);
    // Its weapons that shoot at another actor.
    void flare(Enemy& enemy, Combat& combat, Player& player, World& world);
    void fall(Enemy& enemy, bool shocked, Scene& scene);
    std::optional<Vec3> sought(const Enemy& e, const Combat& combat, const Player& player);
    int way_on(const Enemy& enemy, const Combat& combat, const Player& player);
    void look_ahead(Enemy& e, const Combat& combat, const Player& player);
    static void change_speed(Enemy& e);
    static void slow_for_turn(Enemy& e);
    // What an aircraft starts with, and its step (sim/aircraft.cpp).
    void take_off(Enemy& enemy, const Actor& actor);
    void roam(Enemy& enemy);
    void fly(Enemy& enemy, const Combat& combat, const Player& player, const World& world);
    static void place_aircraft(Enemy& enemy, const World& world);
    void follow_mind(Enemy& enemy, const Combat& combat, const Player& player, const World& world);
    // Shot down: it falls from where it flies. One step of that, true once it has hit the ground.
    void start_crash(Enemy& enemy);
    bool crash(Enemy& enemy, Combat& combat, const World& world);
    // Its way towards the goal for one step, and its height over the ground.
    void steer(Enemy& enemy, const Vec3& goal, const World& world);
    // false while it goes home to be repaired: it decides nothing then.
    bool retreat(Enemy& enemy, Combat& combat, ScriptMachine& variables, const Supplies& supplies);
    void repair(Enemy& enemy, Combat& combat, ScriptMachine& variables);
    void come_back(Enemy& enemy, Scene& scene, Combat& combat, ScriptMachine& variables);
    std::vector<Seen> sightings(const Enemy& enemy, const Combat& combat, const Player& player) const;
    unsigned random() { return rng_ = rng_ * 1103515245u + 12345u; }

    std::vector<Enemy> enemies_;
    std::vector<Spawner> spawners_;
    std::vector<std::uint32_t> left_;
    std::map<std::uint32_t, WeaponStats> weapons_;
    int team_ = 0, player_ = -1;              // the player's team and actor number
    int player_group_ = 0, player_rank_ = 0;  // and its fields 9 and 11
    bool player_blocks_ = false;              // vehicles brake for the player
    Extent player_extent_;
    std::map<std::uint32_t, Extent> others_;  // of the actors that are an obstacle and do not act
    unsigned rng_ = 1;
    unsigned falls_ = 1;    // its own chance, so that a death does not send the others another way
    unsigned crashes_ = 1;  // the same for the drift of a crash
    unsigned sparks_ = 1;
    unsigned blocks_ = 1;  // of the waits after blocked shots
    unsigned strays_ = 1;  // of the guns that spread their aim
    unsigned phases_ = 5;  // of the first waits of the spawners, the routes in tests/playthrough are tuned to it
    int ticks_ = 0;        // of the mission, for when an animation started
};

}  // namespace fcop

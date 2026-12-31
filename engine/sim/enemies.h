#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "data/scene.h"
#include "sim/combat.h"
#include "sim/opponent.h"
#include "sim/player.h"
#include "sim/script.h"
#include "sim/supplies.h"
#include "sim/world.h"

// The other actors that act: who shoots, drives and walks on the paths, comes out of spawners and changes hands. The
// rules are read from the original program, docs/kampf.md says which parts are the engine's own. Only what runs without
// the mission script.
namespace fcop {

struct EnemyWeapon {
    GunBlock block;
    WeaponStats stats;
    int burst = 0;             // shots left until the reload
    int timer = 0;             // ticks of 1/300 s towards the next shot
    int search = 0;            // ticks until it looks for a target again
    bool seen = false;         // it has one:
    std::uint32_t target = 0;  // that actor, 0 the player
    bool off = false;          // until a script turns it on
    int part = -1;             // of a carrier: gone when that one is shot off
    int at_actor = -1;         // a flamethrower that burns towards another actor, not at the player
    bool ahead = false;        // a gun that never looks for a target: it fires straight ahead
    bool other = false;        // of a gun with flag 0x20: the next shot leaves the other point
    float arc = -1;            // of Sky Captain: it fires this far off its nose, below 0 as the flags say
    bool tilts = false;        // the gun follows its target up and down,
    float pitch = 0;           // now this far over the body, radians
    Instance gun{};            // the part it shoots from, as it started
    const Model* model = nullptr;
};

// Class 27 waits out of sight, comes out when it would see the player, fires with its animation and hides again. It
// comes out by an animation of its model, by moving to an offset from where it hides, or both.
enum class Hide { Down, Rising, Up, Ducking };

struct PopUp {
    bool on = false;
    Hide state = Hide::Down;
    int flags = 0;              // field 32
    int track[4] = {};          // the animation of each state, in the order of Hide
    int fire = 0;               // the animation of a shot
    int timer = 0;              // ticks of 1/300 s left in this state
    int down = 0, up = 0;       // the two waits
    int rate = 0;               // units of 1/8192 cell a tick it moves, 0: the animation brings it out
    int travel = 0, moved = 0;  // ticks of the whole way out and of the part it is out
    int pace = 0;               // a script's speed of the resting animations in sixteenths, 0 as they are
    int sound = 0;              // heard when it starts to move
    bool sounds = false;        // it has just started
    int playing = 0;            // the animation that runs, for this long (ticks at its own speed)
    int elapsed = 0;
    bool fresh = false;  // its first frame has not told its marker yet
    const std::vector<Track>* tracks = nullptr;
    Vec3 hidden, offset, lift;  // where it hides, the way out from there, hidden minus where the actor is placed
    // Changes the state and starts its animation.
    void enter(Hide next, int ticks);
};

// A turret of class 36 belongs to nobody until somebody takes it. Its sides are 0 and 1, -1 nobody.
struct Neutral {
    bool on = false;
    int owner = -1;
    int team[2] = {}, radar[2] = {};
    int shift_u = 0, shift_v = 0;  // of its texture, once for side 0 and twice for side 1
    float reach = 0;               // cells, besides the radius of who takes it
};

// Class 9: it flies around where it came from and goes for what it sees. The fields are those of
// its record, the rules the program's, simplified.
struct Flight {
    bool on = false;
    bool placed = false;  // at its height over the ground, known from the first step on
    int state = 1;        // 0 after its target, 1 to a point, 4 taking off
    int timer = 0;        // ticks left in that state
    int flags = 0;        // field 37: 1 starts somewhere around, 2 comes from above, 4 takes off, 8 starts at 60/62
    EnemyWeapon eyes;     // whom it goes for: fields 32 to 34 as the kind of target of a gun, field 38 the range
    float speed = 0, turn = 0, keep = 0;  // cells per second, radians per second, cells
    float low = 0, height = 0, high = 0;  // cells over the ground, where it wants to be
    float roam_east = 0, roam_south = 0;  // cells, how far from home its points lie
    int chase = 0, away = 0;              // ticks it goes for a target and flies elsewhere
    float climb = 0;                      // part of its speed, upwards
    Vec3 home, point;                     // around where it roams, and where to now
};

// Class 37, Sky Captain: what it decides is in sim/opponent.h, here is what it takes to fly, die and come back.
struct Lead {
    bool on = false;
    Opponent mind;
    int decide = 0;             // ticks until the next decision
    int full = 0;               // hit points of its level
    int retreat_below = 0;      // hit points
    int hit_points = 0;         // of the last step
    int dead = 0;               // ticks until it is back, 0 while it lives
    float speed = 0, turn = 0;  // as its level flies, the retreat adds to both
    Bounds box = kNothing;      // at home
    std::vector<Instance> parts;
};

struct Enemy {
    std::uint32_t actor = 0;
    int kind = 0;
    int spawner = -1;
    Vec3 at, start;                   // feet
    float heading = 0, heading0 = 0;  // of the body, radians from north to east
    float aim = 0, aim0 = 0;          // of the guns
    float turn = 0;                   // radians per second the guns turn
    float nose = 0;                   // of the body over the level, radians: it goes with the path
    bool level = false;               // unless its path flags keep it level
    bool sharp = false;               // turns on the spot at a node
    bool leaves = false;              // goes from the mission where its way ends
    bool deck = false;                // the player can stand on it (World::is_deck)
    Instance hull;                    // of a deck: the part whose boxes are the floor
    bool gun_locked = false;          // aimed at by the middle of its gun, not of its hull
    bool limited = false;             // the guns stay near where they started
    std::vector<EnemyWeapon> weapons;
    const std::vector<PathNode>* path = nullptr;
    int before = -1, from = -1, to = -1;  // nodes: the one before the last, the last, the one ahead
    float along = 0, height = 0;          // cells, cells over the path
    float speed = 0, cruise = 0;          // cells per second: now, and what it drives when nothing is ahead
    float gain = 0, loss = 0;             // how much of it a step adds and takes
    float wanted = 0;                     // while it brakes: down to this speed
    int braking = 0;                      // ticks left of that
    int next = -1;                        // the node after to, once it has chosen
    float bend = 0;  // so far along its piece reaches the turn at from, before that it does not choose
    // What the path record or a script says about the way at a junction, see Enemies::way_on.
    struct Seek {
        int mode = 0, chance = 0, value = 0;
        float range = 0;
    } seek;
    bool starting = false;  // on its path, the first way not yet chosen
    bool never_brakes = false;
    Extent extent;
    bool follow_ground = false, may_return = false;
    bool stopped = false;  // until a script lets it go
    PopUp popup;
    Flight flight;
    Lead lead;
    Neutral neutral;
    Fall fall;            // once it is dying
    int fallen = 0;       // ticks since then
    bool spins = false;   // turns around all the time while its weapon is off: the water wheel
    bool halted = false;  // a script has stopped its turning
    bool sees() const;    // anybody
    bool stands_to_shoot(int hit_points) const;
    int soldier_bits = 0;  // field 59 of a foot soldier: 1 always at full pace, 2 stands to shoot however badly hurt
    Vec3 mounts[2];        // of a post of an electric fence, from its feet: where the beams leave
    bool sees_player() const;
};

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
    void spawn(std::size_t n, Scene& scene, Combat& combat, World& world, const SpawnScript& script);
    Enemy make(const Scene& scene, const Actor& actor, const std::vector<Instance>& parts);
    void move(Enemy& enemy, const Combat& combat, const Player& player, const World& world);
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
    void peek(Enemy& enemy, Scene& scene, Combat& combat, Player& player, World& world);
    // Its weapons that shoot at another actor.
    void flare(Enemy& enemy, Combat& combat, Player& player, World& world);
    void fall(Enemy& enemy, bool shocked, Scene& scene);
    std::optional<Vec3> sought(const Enemy& e, const Combat& combat, const Player& player);
    int way_on(const Enemy& enemy, const Combat& combat, const Player& player);
    void look_ahead(Enemy& e, const Combat& combat, const Player& player);
    // What an aircraft starts with, and its step (sim/aircraft.cpp).
    void take_off(Enemy& enemy, const Actor& actor);
    void roam(Enemy& enemy);
    void fly(Enemy& enemy, const Combat& combat, const Player& player, const World& world);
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
    unsigned falls_ = 1;  // its own chance, so that a death does not send the others another way
    unsigned sparks_ = 1;
    unsigned blocks_ = 1;  // of the waits after blocked shots
    unsigned strays_ = 1;  // of the guns that spread their aim
    int ticks_ = 0;        // of the mission, for when an animation started
};

}  // namespace fcop

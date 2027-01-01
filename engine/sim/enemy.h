#pragma once
#include <cstdint>
#include <vector>

#include "data/scene.h"
#include "sim/combat.h"
#include "sim/opponent.h"

// One of the actors that act (sim/enemies.h) and what its kinds need: guns, pop-up, neutral turret, aircraft, path.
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
    bool crashes = false;                 // shot down, on its way to the ground
    Vec3 way, drift;                      // then: cells per second, and what pulls at that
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
    bool tilts_to_ground = false;
    Vec3 up{0, 1, 0};                 // the smoothed ground normal when tilts_to_ground is set
    bool sharp = false;               // turns on the spot at a node
    bool turns_back_at_once = false;  // without a turn, where it goes back the way it came
    bool keeps_heading = false;       // its body never turns: a turn counts from where it faced at the start
    float first_heading = 0;
    bool leaves = false;      // goes from the mission where its way ends
    bool deck = false;        // the player can stand on it (World::is_deck)
    Instance hull;            // of a deck: the part whose boxes are the floor
    bool gun_locked = false;  // aimed at by the middle of its gun, not of its hull
    bool limited = false;     // the guns stay near where they started
    std::vector<EnemyWeapon> weapons;
    const std::vector<PathNode>* path = nullptr;
    int before = -1, from = -1, to = -1;  // nodes: the one before the last, the last, the one ahead
    float along = 0, height = 0;          // cells, cells over the path
    float speed = 0, cruise = 0;          // cells per second: now, and what it drives when nothing is ahead
    float gain = 0, loss = 0;             // how much of it a step adds and takes
    float wanted = 0;                     // the speed it heads for: a turn, the brake or a script sets it
    int braking = 0;                      // ticks left in which it only gets slower
    float in_turns = 1;                   // the part of its speed it keeps in a turn of 90 degrees and more
    bool crawls_in_turns = false;         // a quarter of its speed in every turn instead
    bool turning = false;                 // it knows the way on and has not left the turn there
    int angle = 0;                        // of that turn, 4096ths of a full one
    bool slowed = false;                  // for that turn
    bool at_quarter = false;              // a foot soldier that walks on slowly
    float pace() const { return at_quarter ? cruise / 4 : cruise; }
    int next = -1;   // the node after to, once it has chosen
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

}  // namespace fcop

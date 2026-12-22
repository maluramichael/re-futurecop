#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <vector>

#include "data/scene.h"
#include "sim/combat.h"
#include "sim/player.h"
#include "sim/world.h"

// The other side: who shoots at the player, drives and walks on the paths and comes out of spawners. The rules are
// read from the original program, docs/kampf.md says which parts are the engine's own. Only what runs without the
// mission script.
namespace fcop {

struct EnemyWeapon {
    GunBlock block;
    WeaponStats stats;
    int burst = 0;   // shots left until the reload
    int timer = 0;   // ticks of 1/300 s towards the next shot
    int search = 0;  // ticks until it looks for the player again
    int pause = 0;   // at least this long between two bursts
    bool seen = false;
    bool off = false;  // until a script turns it on
};

// Class 27 waits out of sight, comes out when it would see the player, fires and hides again. It comes out by an
// animation of its model, by moving to an offset from where it hides, or both.
enum class Hide { Down, Rising, Up, Ducking };

struct PopUp {
    bool on = false;
    Hide state = Hide::Down;
    int flags = 0;              // field 32
    int track[4] = {};          // the animation of each state, in the order of Hide
    int timer = 0;              // ticks of 1/300 s left in this state
    int down = 0, up = 0;       // the two waits
    int travel = 0;             // ticks to come out or to hide
    Vec3 hidden, offset, lift;  // where it hides, the way out from there, hidden minus where the actor is placed
};

struct Enemy {
    std::uint32_t actor = 0;
    int kind = 0;
    int spawner = -1;
    Vec3 at, start;                   // feet
    float heading = 0, heading0 = 0;  // of the body, radians from north to east
    float aim = 0, aim0 = 0;          // of the guns
    float turn = 0;                   // radians per second the guns turn
    bool limited = false;             // the guns stay near where they started
    std::vector<EnemyWeapon> weapons;
    const std::vector<PathNode>* path = nullptr;
    int from = -1, to = -1;
    float speed = 0, along = 0, height = 0;  // cells per second, cells, cells over the path
    bool follow_ground = false, may_return = false;
    bool stopped = false;  // until a script lets it go
    int goal = -1;         // the node a script sends it to
    PopUp popup;
    Fall fall;       // once it is dying
    int fallen = 0;  // ticks since then
    bool sees_player() const;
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
    // The messages of a script to the spawner of this actor number, or with group to all spawners of that group
    // (field 9): switch it on or off, or have it make one now. Returns how many spawners heard it.
    int enable(std::uint32_t who, bool group, bool on);
    int spawn_now(std::uint32_t who, bool group);
    // A script's message to one living actor: 7 go to node value, 19 stop (0) or go, 30 weapons off (0) or on.
    // false when the message means nothing to it.
    bool order(std::uint32_t actor, int message, int value);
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
    };
    template <class Fn>
    int each_spawner(std::uint32_t who, bool group, Fn fn);
    void spawn(std::size_t n, Scene& scene, Combat& combat, World& world, const SpawnScript& script);
    Enemy make(const Scene& scene, const Actor& actor, const std::vector<Instance>& parts) const;
    void move(Enemy& enemy, const World& world);
    void shoot(Enemy& enemy, Combat& combat, Player& player, const World& world);
    void peek(Enemy& enemy, Scene& scene);
    void fall(Enemy& enemy, bool shocked, Scene& scene);
    int next_node(const Enemy& enemy);
    unsigned random() { return rng_ = rng_ * 1103515245u + 12345u; }

    std::vector<Enemy> enemies_;
    std::vector<Spawner> spawners_;
    std::map<std::uint32_t, WeaponStats> weapons_;
    int team_ = 0;
    unsigned rng_ = 1;
    unsigned falls_ = 1;  // its own chance, so that a death does not send the others another way
    int ticks_ = 0;       // of the mission, for when an animation started
};

}  // namespace fcop

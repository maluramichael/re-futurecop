#pragma once
#include <cstdint>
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
    bool sees_player() const;
};

class Enemies {
public:
    // Marks the instances that move and takes the spawners' models out of the scene, so build this before Combat.
    explicit Enemies(Scene& scene);
    // One step, after the player's and before the combat's.
    void step(Scene& scene, Combat& combat, Player& player, const World& world);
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
    };
    Enemy make(const Scene& scene, const Actor& actor, const std::vector<Instance>& parts) const;
    void move(Enemy& enemy, const World& world);
    void shoot(Enemy& enemy, Combat& combat, Player& player, const World& world);
    int next_node(const Enemy& enemy);
    unsigned random() { return rng_ = rng_ * 1103515245u + 12345u; }

    std::vector<Enemy> enemies_;
    std::vector<Spawner> spawners_;
    std::map<std::uint32_t, WeaponStats> weapons_;
    int team_ = 0;
    unsigned rng_ = 1;
};

}  // namespace fcop

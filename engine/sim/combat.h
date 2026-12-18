#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "data/scene.h"
#include "sim/player.h"
#include "sim/world.h"

// The player's three weapons, the target they lock on, their shots and what those destroy. The rules are read from
// the original program, docs/kampf.md says which parts are the engine's own.
namespace fcop {

constexpr int kWeapons = 3;  // gun, heavy, special

struct Weapon {
    WeaponStats stats;
    int ammo = 0;
    int wait = 0;   // ticks of 1/300 s until it fires again
    int burst = 0;  // shots left until the reload
};

// An actor that stops shots.
struct Body {
    std::uint32_t actor = 0;
    Bounds box = kNothing;
    Vitals vitals;
    bool alive = true;
    Vec3 centre() const;
};

struct Shot {
    int weapon = 0;
    Vec3 at;
    Vec3 way;  // unit direction of a straight shot, velocity of a lobbed one
    float speed = 0, flown = 0;
    int ticks = 0;
    int target = -1;  // of bodies(), for a shot that follows it
};

// Where a shot ended, shown for a moment.
struct Mark {
    Vec3 at;
    int ticks = 0;
};

class Combat {
public:
    // Weapons and hit points at the normal difficulty.
    explicit Combat(const Scene& scene);
    // One step, after the player's. Destroyed actors leave the world.
    void step(unsigned buttons, Player& player, World& world);

    const Weapon& weapon(int slot) const { return weapons_[slot]; }
    const Body* target() const { return target_ < 0 ? nullptr : &bodies_[target_]; }
    const Body* body(std::uint32_t actor) const;
    const std::vector<Body>& bodies() const { return bodies_; }
    const std::vector<Shot>& shots() const { return shots_; }
    const std::vector<Mark>& marks() const { return marks_; }
    // The actors destroyed since the last call.
    std::vector<std::uint32_t> take_destroyed();

private:
    void aim(unsigned pressed, const Player& player);
    void fire(int slot, Player& player, World& world);
    bool fly(Shot& shot, Player& player, World& world);
    void burst(const Vec3& at, const WeaponStats& stats, Player& player, World& world);
    void hurt(Body& body, int damage, World& world);

    std::array<Weapon, kWeapons> weapons_;
    std::vector<Body> bodies_;
    std::vector<Shot> shots_;
    std::vector<Mark> marks_;
    std::vector<std::uint32_t> destroyed_;
    int target_ = -1;
    int team_ = 0;
    float player_points_ = 1;
    unsigned last_ = 0;
};

}  // namespace fcop

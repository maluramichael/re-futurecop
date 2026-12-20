#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "data/scene.h"
#include "sim/effects.h"
#include "sim/player.h"
#include "sim/world.h"

// The player's three weapons, the target they lock on, everybody's shots, what those destroy and what touching
// costs. The rules are read from the original program, docs/kampf.md says which parts are the engine's own.
namespace fcop {

constexpr int kWeapons = 3;  // gun, heavy, special

struct Weapon {
    WeaponStats stats, powered;
    int ammo = 0;
    int power = 0;  // boosted shots left; they do not use the ammunition
    int wait = 0;   // ticks of 1/300 s until it fires again
    int burst = 0;  // shots left until the reload
    const WeaponStats& used() const { return power > 0 ? powered : stats; }
};

// An actor that stops shots.
constexpr std::uint32_t kNoDirectDamage = 0x80;
// Bits of an actor's flags that keep the player's lock off it.
constexpr std::uint32_t kNoTarget = 0x20005;

struct Body {
    std::uint32_t actor = 0;
    Bounds box = kNothing;
    Vitals vitals;
    int contact = 0;        // hit points it takes from whoever it touches
    bool touches = false;   // of a class that hurts and is hurt by touching
    bool touching = false;  // the player, since the last step
    bool alive = true;
    bool open = false;  // an opened shell: shots pass through
    int full = 0;       // hit points at the start
    int column = 0;     // of its damage table, how badly it is hurt
    Vec3 centre() const;
};

struct Shot {
    WeaponStats stats;
    std::uint32_t owner = 0;  // 0 the player, else the enemy that fired: it hits the player only
    Vec3 at;
    Vec3 way;  // unit direction of a straight shot, velocity of a lobbed one
    float speed = 0, flown = 0;
    int ticks = 0;
    int target = -1;  // of bodies(), for a shot that follows it; kAtPlayer for the player
};

constexpr int kAtPlayer = -2;

// Where the player's shots start.
Vec3 gun_point(const Player& player);

// An actor that took damage in this step.
struct Hit {
    std::uint32_t actor = 0;
    bool destroyed = false;
};

class Combat {
public:
    // Weapons and hit points at the normal difficulty.
    explicit Combat(const Scene& scene);
    // One step, after the player's. Destroyed actors leave the world.
    void step(unsigned buttons, Player& player, World& world);
    // What a station or an item gives (bits of Effect). amount < 0 fills up, else adds that much.
    void give(unsigned effects, int amount, Player& player);
    // An enemy's shot from from at the player.
    void shoot(std::uint32_t owner, const WeaponStats& stats, const Vec3& from, Player& player, const World& world);
    // An actor that came into the world later, and one that moved.
    void add(const Actor& actor, const Bounds& box);
    // A hidden actor takes no direct hit and is no target (flags 0x81), and loses both when it shows itself.
    void shield(std::uint32_t actor, bool on);
    // Takes a living actor out without wreck or effects. false when it has no living body.
    bool take_out(std::uint32_t actor, World& world);
    void move(std::uint32_t actor, const Vec3& by);
    // For the mission script: the living body to change, and damage as a hit does it.
    Body* edit(std::uint32_t actor);
    void damage(std::uint32_t actor, int points, World& world);

    const Weapon& weapon(int slot) const { return weapons_[slot]; }
    const Body* target() const { return target_ < 0 ? nullptr : &bodies_[target_]; }
    const Body* body(std::uint32_t actor) const;
    const std::vector<Body>& bodies() const { return bodies_; }
    const std::vector<Shot>& shots() const { return shots_; }
    // What fired, hit and got hurt since the last call.
    std::vector<EffectEvent> take_events();
    // The actors destroyed since the last call.
    std::vector<std::uint32_t> take_destroyed();
    // Who got hurt and which enemies fired since the last call.
    std::vector<Hit> take_hits();
    std::vector<std::uint32_t> take_fired();

private:
    void aim(unsigned pressed, const Player& player);
    void fire(const WeaponStats& stats, Player& player, World& world);
    bool fly(Shot& shot, Player& player, World& world);
    void touch(Player& player, World& world);
    void burst(const Vec3& at, const WeaponStats& stats, std::uint32_t owner, Player& player, World& world);
    void wound(Player& player, int points) const;
    void hurt(Body& body, int damage, World& world);

    std::array<Weapon, kWeapons> weapons_;
    std::vector<Body> bodies_;
    std::vector<Shot> shots_;
    std::vector<EffectEvent> events_;
    std::vector<std::uint32_t> destroyed_;
    std::vector<Hit> hits_;
    std::vector<std::uint32_t> fired_;
    int target_ = -1;
    int team_ = 0;
    float player_points_ = 1;
    int player_contact_ = 0;
    unsigned last_ = 0;
};

}  // namespace fcop

#pragma once
#include <cstdint>
#include <vector>

#include "data/scene.h"
#include "sim/combat.h"
#include "sim/player.h"
#include "sim/world.h"

// The floors and props that move: lifts (class 10) and sliding doors and hatches (class 25). The rules are read from
// the original program, docs/formate.md lists them and what is the engine's own.
namespace fcop {

struct Lift {
    std::uint32_t actor = 0;
    int count = 0;             // stops, up to three
    int at = 0;                // the stop it left last
    int target = 0;            // the stop it goes to
    bool up = true;            // which way the targets count
    int flags = 0;             // 1 or 4: waits for the player, 2: stopped by a script
    int timer = 0;             // ticks of 1/300 s until it starts, negative on the way
    bool rearm = false;        // the player has to leave it before it takes them again
    float height = 0;          // cells over the floor it stands on
    float stop[3] = {};        // cells over that floor
    int wait[3] = {};          // ticks
    float rise = 0, fall = 0;  // cells per step
};

struct Slider {
    std::uint32_t actor = 0;
    Vec3 way;              // unit direction from its first place to the second
    float length = 0;      // cells between the two
    float gone = 0;        // cells from the first place
    float speed = 0;       // cells per step
    bool forward = false;  // on the way to, or at, the second place
    int flags = 0;         // 2: turns round at either end
};

class Movers {
public:
    // Puts lifts and sliders where they start. Build it after World and Combat; scene, world and combat go along.
    Movers(Scene& scene, World& world, Combat& combat);
    // One step, before the player's.
    void step(Scene& scene, World& world, Combat& combat, const Player& player);
    // A script's message to one actor: 82 to a lift, 80 to a slider. false when it means nothing to it.
    bool order(Scene& scene, World& world, Combat& combat, std::uint32_t actor, int message, int value);

    const std::vector<Lift>& lifts() const { return lifts_; }
    const std::vector<Slider>& sliders() const { return sliders_; }

private:
    void move(Scene& scene, World& world, Combat& combat, std::uint32_t actor, const Vec3& by);
    void raise(Scene& scene, World& world, Combat& combat, Lift& lift, float height);

    std::vector<Lift> lifts_;
    std::vector<Slider> sliders_;
};

}  // namespace fcop

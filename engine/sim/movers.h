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
    int flags = 0;             // 1: waits for the player's action button, 4: only a script starts it, 2: stopped
    int timer = 0;             // ticks of 1/300 s until it starts, negative on the way
    float height = 0;          // cells over the floor it stands on
    float stop[3] = {};        // cells over that floor
    int wait[3] = {};          // ticks
    float rise = 0, fall = 0;  // cells per step
    bool waits = false;        // its spawner has not set it down yet
};

struct Slider {
    std::uint32_t actor = 0;
    Vec3 way;              // unit direction from its first place to the second
    float length = 0;      // cells between the two
    float gone = 0;        // cells from the first place
    float speed = 0;       // cells per step
    bool forward = false;  // on the way to, or at, the second place
    int flags = 0;         // 2: turns round at either end, 4: one can stand on it
    // A door that swings instead: length, gone and speed are radians, this is the way and around what.
    int swings = 0;  // 1 from north to east, -1 the other way
    Vec3 hinge;
    int leans = 0;   // one that tips over instead: 4 around its own first axis, 5 around its third
    Transform home;  // of those, upright
};

class Movers {
public:
    // Puts lifts and sliders where they start. Build it after World and Combat; scene, world and combat go along.
    Movers(Scene& scene, World& world, Combat& combat);
    // One step, before the player's. action: the button went down in this step.
    void step(Scene& scene, World& world, Combat& combat, const Player& player, bool action);
    // A script's message to one actor: 82 and 83 to a lift, 80 to a slider. false when it means nothing to it.
    bool order(Scene& scene, World& world, Combat& combat, std::uint32_t actor, int message, int value);

    const std::vector<Lift>& lifts() const { return lifts_; }
    const std::vector<Slider>& sliders() const { return sliders_; }

private:
    void move(Scene& scene, World& world, Combat& combat, std::uint32_t actor, const Vec3& by);
    void swing(Scene& scene, World& world, Combat& combat, const Slider& slider, float by);
    void lay(const Scene& scene, World& world, const Combat& combat, const Slider& slider);
    void arrive(Scene& scene, World& world, Combat& combat, Lift& lift);
    void raise(Scene& scene, World& world, Combat& combat, Lift& lift, float height);

    std::vector<Lift> lifts_;
    std::vector<Slider> sliders_;
};

}  // namespace fcop

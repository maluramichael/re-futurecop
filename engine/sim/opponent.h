#pragma once
#include <cstdint>
#include <vector>

#include "data/scene.h"
#include "sim/script.h"

// Class 37, Sky Captain, the opponent of Precinct Assault: an aircraft with three weapons and a plan. The rules are
// read from the original program (docs/precinct-assault.md), this is only what it decides: what flies and shoots is
// sim/enemies.h.
namespace fcop {

constexpr std::uint32_t kNobody = ~0u;  // of a target: 0 is the player
constexpr int kPlanFree = 0, kPlanAttack = 1, kPlanDefence = 2;

// Somebody it knows of: everybody who lives.
struct Seen {
    std::uint32_t actor = 0;  // 0 the player
    int kind = 0;             // the class: 1 player, 5 tank, 8 turret, 9 aircraft, 28 dreadnought, 36 neutral turret
    int team = 0;
    int rank = 0;  // field 11: an aircraft of 10 or more is a flying fortress
    Vec3 at;
    bool weak = false;    // of the player: below a quarter of the armour
    bool hidden = false;  // of the player: under stealth or shield
};

struct Opponent {
    int level = 0;  // 0 to 9
    int team = 2, against = 1;
    int plan = kPlanDefence;
    bool coin = false;              // which pair of outposts comes first
    Vec3 base, their_base;          // where it started, where the player did
    float range = 0;                // cells, of its first gun
    std::uint32_t chase = kNobody;  // what it flies after, kept while it flies elsewhere
};

// What a decision changes. kNobody and false: nothing.
struct Orders {
    std::uint32_t chase = kNobody;  // fly after it
    std::uint32_t gun = kNobody;    // all guns shoot at it
    bool to_point = false;          // fly to the point of the plan
};

// The start of a map: level from variable 19, the variables cleared, the units it has from the start, the coin.
void open_game(Opponent& o, ScriptMachine& variables, unsigned& seed);
// One decision: the plan, the target, what it buys (variables 26, 29, 30, 40 to 43 and 44 to 55). self is where it is,
// gun what its first gun is on.
Orders decide(Opponent& o, const std::vector<Seen>& seen, const Vec3& self, std::uint32_t gun, ScriptMachine& variables,
              unsigned& seed);
// The point a plan flies to when there is nothing to fly after.
Vec3 plan_point(const Opponent& o);

// What the level (0 to 9) changes.
int opponent_hit_points(int level, int of_the_data);
float opponent_speed(int level, float of_the_data);  // cells per second
// How far off its nose gun 0 to 2 still shoots, radians.
float opponent_arc(int level, int gun);
int opponent_decides_every(int level, int plan, unsigned chance);  // ticks of 1/300 s
int opponent_units_at_start(int level);                            // 0 or 10
// Below this it flies home.
int opponent_retreats_below(int hit_points, unsigned chance);

}  // namespace fcop

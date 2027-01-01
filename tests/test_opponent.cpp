// Sky Captain's decisions (engine/sim/opponent.h): a scene in, the script variables out.
#include <cmath>
#include <vector>

#include "re/test.h"
#include "sim/opponent.h"

using re::test::check;

namespace {

constexpr int kPlayerClass = 1, kTank = 5, kTurret = 8, kDreadnought = 28, kNeutral = 36;
constexpr int kPoints = 26, kOutpostsTaken = 34, kPlan = 39, kOwner = 40, kComment = 56;
constexpr int kBaseTanks = 44, kBaseChoppers = 45, kBuyDreadnought = 46, kOutpostTanks = 48;

struct Scene {
    fcop::ScriptMachine vars{[](int, int, int, int) { return 1; }, 1};
    fcop::Opponent o;
    std::vector<fcop::Seen> seen;
    unsigned seed = 7;
    std::uint32_t next = 100;

    Scene() {
        o.team = 2;
        o.against = 1;
        o.plan = fcop::kPlanFree;
        o.base = {0, 0, 0};
        o.their_base = {200, 0, 0};
        o.range = 16;
        for (int i = 0; i < fcop::ScriptMachine::kVariables; ++i) vars.set_variable(i, 0);
    }
    std::uint32_t add(int kind, int team, float x, bool weak = false) {
        const std::uint32_t actor = kind == kPlayerClass ? 0 : next++;
        seen.push_back({actor, kind, team, 0, {x, 0, 0}, weak, false});
        return actor;
    }
    // Five turrets are ten actors of the program: enough not to fear for the base.
    void turrets(int n = 5) {
        for (int i = 0; i < n; ++i) add(kTurret, 2, 3);
    }
    fcop::Orders decide(float x = 0) { return fcop::decide(o, seen, {x, 0, 0}, fcop::kNobody, vars, seed); }
    int var(int i) const { return vars.variable(i); }
};

}  // namespace

RE_TEST(opponent_defends_against_the_nearer_threat) {
    Scene s;
    s.turrets();
    s.add(kTank, 1, 60);
    const std::uint32_t big = s.add(kDreadnought, 1, 50);
    const fcop::Orders orders = s.decide();
    check(s.o.plan == fcop::kPlanDefence && s.var(kPlan) == 2, "defence");
    check(orders.chase == big, "the dreadnought, it is nearer");
}

RE_TEST(opponent_hunts_the_player_while_it_has_under_ten_turret_actors) {
    Scene few;
    few.turrets(4);
    few.add(kPlayerClass, 1, 150);
    check(few.decide().chase == 0 && few.o.plan == fcop::kPlanDefence, "eight: defence, it flies at the player");
    Scene enough;
    enough.turrets();
    enough.add(kPlayerClass, 1, 150);
    enough.decide();
    check(enough.o.plan == fcop::kPlanFree, "ten: free");
}

RE_TEST(opponent_attacks_with_two_tanks_or_the_dreadnought) {
    Scene tanks;
    tanks.turrets();
    const std::uint32_t first = tanks.add(kTank, 2, 170);
    tanks.add(kTank, 2, 160);
    check(tanks.decide().chase == first && tanks.var(kPlan) == 1, "it flies with the tank nearest the other base");
    check(tanks.var(kComment) == 1, "and says so");
    Scene big;
    big.turrets();
    const std::uint32_t ship = big.add(kDreadnought, 2, 150);
    check(big.decide().chase == ship && big.o.plan == fcop::kPlanAttack, "the dreadnought alone is enough");
}

RE_TEST(opponent_free_takes_the_first_thing_in_its_order) {
    Scene s;
    s.turrets();
    const std::uint32_t turret = s.add(kNeutral, 0, 30);
    s.add(kPlayerClass, 1, 35);
    check(s.decide().chase == turret, "a healthy player is left alone, the neutral turret comes first");
    s.seen.back().weak = true;
    s.o.chase = fcop::kNobody;
    check(s.decide().chase == 0 && s.var(kComment) == 3, "a weak one is hunted");
    Scene nothing;
    nothing.turrets();
    check(nothing.decide().to_point, "nothing to do: to the point of the plan");
    check(fcop::plan_point(nothing.o).x == 100, "which is half way");
}

RE_TEST(opponent_claims_an_outpost_at_thirty_points) {
    Scene s;
    s.turrets();
    s.vars.set_variable(kPoints, 29);
    s.decide();
    check(s.var(kOwner + 3) == 0, "not for 29");
    s.vars.set_variable(kPoints, 30);
    s.decide();
    check(s.var(kOwner + 3) == 2 && s.var(kPoints) == 0, "the fourth with this coin");
    Scene other;
    other.turrets();
    other.o.coin = true;
    other.vars.set_variable(kPoints, 30);
    other.decide();
    check(other.var(kOwner + 1) == 2, "the second with the other");
    Scene threatened;
    threatened.turrets();
    threatened.add(kTank, 1, 10);
    threatened.vars.set_variable(kPoints, 30);
    threatened.decide();
    for (int i = 0; i < 4; ++i) check(threatened.var(kOwner + i) == 0, "never in defence");
}

RE_TEST(opponent_orders_by_its_plan) {
    Scene free;
    free.turrets();
    for (int i = 0; i < 4; ++i) free.vars.set_variable(kOwner + i, 2);
    free.vars.set_variable(kPoints, 50);
    free.decide();
    check(free.var(kBuyDreadnought) == 1, "free with 50 points: the dreadnought");
    Scene tanks;
    tanks.turrets();
    tanks.vars.set_variable(kPoints, 9);
    tanks.decide();
    check(tanks.var(kBaseTanks) >= 6 && tanks.var(kPoints) == 9 - tanks.var(kBaseTanks) - tanks.var(kBaseChoppers),
          "free: tanks from the base, a chopper of what is left");
    Scene defence;
    defence.add(kTank, 1, 10);
    defence.vars.set_variable(kPoints, 20);
    // The number is drawn, none is one of the four.
    for (int i = 0; i < 20 && !defence.var(kBaseChoppers); ++i) defence.decide();
    check(defence.var(kBaseChoppers) > 0 && defence.var(kPoints) == 20 - defence.var(kBaseChoppers),
          "defence: choppers");
    Scene attack;
    attack.turrets();
    attack.add(kDreadnought, 2, 150);
    for (int i = 0; i < 4; ++i) attack.vars.set_variable(kOwner + i, 2);
    attack.vars.set_variable(kPoints, 40);
    attack.decide();
    check(attack.var(kOutpostTanks) > 6, "attack: tanks from the first outpost");
}

// Once it has claimed an outpost the base makes tanks only when the player holds the first two (program 0x4228a9).
RE_TEST(opponent_orders_base_tanks_while_the_player_holds_the_first_outposts) {
    const auto base_tanks = [](int first, int second, int taken) {
        Scene s;
        s.turrets();
        s.vars.set_variable(kOwner, first);
        s.vars.set_variable(kOwner + 1, second);
        for (const int k : {2, 3}) s.vars.set_variable(kOwner + k, 2);
        s.vars.set_variable(kOutpostsTaken, taken);
        s.vars.set_variable(kPoints, 11);  // too few for a group at an outpost
        s.decide();
        return s.var(kBaseTanks);
    };
    check(base_tanks(1, 1, 2) >= 6, "both are the player's");
    check(base_tanks(2, 2, 4) == 0, "both are its own");
    check(base_tanks(2, 1, 3) == 0, "one of each");
    check(base_tanks(2, 2, 0) >= 6, "at a low level always before its first outpost");
}

// From level 6 (8 with the other coin) it buys tanks only with a dreadnought of its own and no outpost left that it
// cannot pay (program 0x4227b7).
RE_TEST(opponent_of_a_high_level_orders_tanks_beside_its_dreadnought) {
    const auto outpost_tanks = [](bool dreadnought, int last_owner) {
        Scene s;
        s.turrets();
        s.o.level = 6;
        if (dreadnought) s.add(kDreadnought, 2, 20);  // far from the other base: no attack
        for (int k = 0; k < 4; ++k) s.vars.set_variable(kOwner + k, k < 3 ? 2 : last_owner);
        s.vars.set_variable(kOutpostsTaken, 3);
        s.vars.set_variable(kPoints, 29);
        for (int i = 0; i < 20 && !s.var(kOutpostTanks); ++i) s.decide();
        return s.var(kOutpostTanks);
    };
    check(outpost_tanks(true, 1) >= 12, "with a dreadnought");
    check(outpost_tanks(false, 1) == 0, "without one");
    check(outpost_tanks(true, 0) == 0, "while it saves for an outpost");
}

RE_TEST(opponent_values_of_levels_0_5_and_9) {
    const struct {
        int level, hit_points, decides, units;
        float speed, first_gun, second_gun;
    } levels[] = {{0, 250, 848, 0, 2.72f, 22.5f, 22.5f},
                  {5, 750, 448, 10, 3.90f, 157.5f, 157.5f},
                  {9, 1250, 128, 10, 4.51f, 157.5f, 157.5f}};
    for (const auto& l : levels) {
        const std::string at = " at level " + std::to_string(l.level);
        check(fcop::opponent_hit_points(l.level, 1000) == l.hit_points, "hit points" + at);
        check(fcop::opponent_decides_every(l.level, fcop::kPlanFree, 0) == l.decides, "time between decisions" + at);
        check(fcop::opponent_units_at_start(l.level) == l.units, "units" + at);
        check(std::abs(fcop::opponent_speed(l.level, 3.6f) - l.speed) < 0.01f, "speed" + at);
        const float degrees = 180 / 3.14159265f;
        check(std::abs(fcop::opponent_arc(l.level, 0) * degrees - l.first_gun) < 0.1f, "aim of the first gun" + at);
        check(std::abs(fcop::opponent_arc(l.level, 1) * degrees - l.second_gun) < 0.1f, "aim of the second" + at);
    }
}

#include "sim/opponent.h"

#include <algorithm>
#include <cmath>

#include "sim/combat_math.h"

namespace fcop {
namespace {

constexpr int kPlayerClass = 1, kTankClass = 5, kTurretClass = 8, kAircraftClass = 9, kDreadnoughtClass = 28,
              kNeutralClass = 36;
constexpr int kFortressRank = 10;

// Script variables. Of a pair the first is the player's, the second the opponent's.
constexpr int kLevel = 19, kPoints = 26, kTanks = 29, kChoppers = 30, kRedOutposts = 33, kOutpostsTaken = 34,
              kPlan = 39, kOwner = 40, kBaseTanks = 44, kBaseChoppers = 45, kDreadnought = 46, kFortress = 47,
              kOutpostTanks = 48, kOutpostChoppers = 49, kComment = 56;
constexpr int kUnits = 20, kOutpostPrice = 30, kBigPrice = 50;
constexpr int kAttacks = 2, kChasesPlayer = 3, kPlanTaken = 1;  // of the comments

// The outposts in the order the coin picks (program, table at 0x48b7a0).
constexpr int kOrder[2][4] = {{3, 2, 1, 0}, {1, 0, 3, 2}};

int roll(unsigned& seed) {
    return static_cast<int>((seed = seed * 1103515245u + 12345u) >> 16);
}

void add(ScriptMachine& v, int i, int n) {
    v.set_variable(i, v.variable(i) + n);
}

// The nearest one so far.
struct Nearest {
    const Seen* who = nullptr;
    float away = 0;
    void consider(const Seen& s, float d, float within = 1e9f) {
        if (d <= within && (!who || d < away)) {
            who = &s;
            away = d;
        }
    }
    bool within(float cells) const { return who && away < cells; }
};

}  // namespace

int opponent_hit_points(int level, int hit_points) {
    if (level < 6) hit_points -= hit_points / 4 * ((7 - level) / 2);
    if (level > 7) hit_points += (level - 7) * (hit_points / 8);
    return hit_points;
}

float opponent_speed(int level, float speed) {
    // In units of a cell per 8192 and a tick of 1/300 s times 256.
    const int step = level < 3 ? 0x800 : 0x420;
    return speed + (level - 3) * step * 300 / (256 * 8192.0f);
}

float opponent_arc(int level, int gun) {
    constexpr float kRadians = 3.14159265f / 180;
    constexpr float kAhead = 22.5f * kRadians, kNotBehind = 157.5f * kRadians;
    return (gun == 0 && level < 1) || (gun == 1 && level < 3) ? kAhead : kNotBehind;
}

int opponent_decides_every(int level, int plan, unsigned chance) {
    const int base = 0x350 - 0x50 * level;
    return plan == kPlanDefence ? base - static_cast<int>(chance & 31) : base + static_cast<int>(chance & 255);
}

int opponent_units_at_start(int level) {
    return level < 1 ? 0 : 10;
}

int opponent_retreats_below(int hit_points, unsigned chance) {
    return hit_points / 2 - static_cast<int>(chance & 63);
}

Vec3 plan_point(const Opponent& o) {
    if (o.plan == kPlanAttack) return o.their_base;
    if (o.plan == kPlanDefence) return o.base;
    return {(o.their_base.x + o.base.x) / 2, (o.their_base.y + o.base.y) / 2, (o.their_base.z + o.base.z) / 2};
}

void open_game(Opponent& o, ScriptMachine& v, unsigned& seed) {
    o.level = std::clamp(v.variable(kLevel), 0, 9);
    v.set_variable(kLevel, o.level);
    v.set_variable(kComment, 0);
    // The load action of the opponent has given two outposts away, the program takes them back.
    for (int i = kOwner; i < kComment; ++i) v.set_variable(i, 0);
    v.set_variable(kPoints, 0);
    int tanks = 0, choppers = 0;
    if (opponent_units_at_start(o.level)) {
        tanks = std::min(10, (roll(seed) & 3) - o.level + 9);
        choppers = 10 - tanks;
    }
    for (const int i : {kBaseTanks, kTanks}) v.set_variable(i, tanks);
    for (const int i : {kBaseChoppers, kChoppers}) v.set_variable(i, choppers);
    o.coin = (roll(seed) & 1) != 0;
    o.plan = kPlanDefence;
    v.set_variable(kPlan, o.plan);
    o.chase = kNobody;
}

Orders decide(Opponent& o, const std::vector<Seen>& seen, const Vec3& self, std::uint32_t gun, ScriptMachine& v,
              unsigned& seed) {
    Orders out;
    // What threatens its base, what of its own is near the player's, and what is nearest to itself.
    Nearest threat_tank, threat_dreadnought;
    Nearest player, dreadnought, tank, chopper, fortress, taken;
    Nearest neutral;
    const Seen* own_dreadnought = nullptr;
    float own_dreadnought_away = 0;
    const Seen* own_tank = nullptr;
    float own_tank_away = 0;
    int own_tanks = 0, turrets = 0;
    bool own_fortress = false;

    const float farther = (9 - o.level) * 0.5f;  // at a low level everything seems farther away
    for (const Seen& s : seen) {
        const bool enemy = s.team == o.against;
        if (enemy || (s.kind == kNeutralClass && s.team != o.team) || s.kind == kTurretClass) {
            const float from_base = combat_math::around(s.at, o.base);
            if (s.kind == kTankClass) threat_tank.consider(s, from_base, 64);
            if (s.kind == kDreadnoughtClass) threat_dreadnought.consider(s, from_base, 72);
            // In the program a turret is two actors of class 8, its body and its gun part, both are counted.
            if (s.kind == kTurretClass && s.team == o.team && from_base < 256) turrets += 2;
            const float away = combat_math::around(s.at, self) + farther;
            if (s.kind == kPlayerClass && !s.hidden) player.consider(s, away);
            if (s.kind == kTankClass) tank.consider(s, away);
            if (s.kind == kDreadnoughtClass) dreadnought.consider(s, away);
            if (s.kind == kAircraftClass) (s.rank < kFortressRank ? chopper : fortress).consider(s, away);
            if (s.kind == kNeutralClass) {
                if (enemy) {
                    taken.consider(s, away);
                } else {
                    // Program: the best so far grows by a chance with every one it looks at.
                    neutral.away += (roll(seed) & 0x3fff) / 8192.0f;
                    if (!neutral.who || away < neutral.away) neutral = {&s, away};
                }
            }
        } else if (s.team == o.team) {
            const float from_theirs = combat_math::around(s.at, o.their_base);
            if (s.kind == kTankClass && from_theirs <= 52) {
                ++own_tanks;
                if (!own_tank || from_theirs < own_tank_away) own_tank = &s, own_tank_away = from_theirs;
            }
            if (s.kind == kAircraftClass && s.rank >= kFortressRank) own_fortress = true;
            if (s.kind == kDreadnoughtClass && from_theirs <= 60 &&
                (!own_dreadnought || from_theirs < own_dreadnought_away))
                own_dreadnought = &s, own_dreadnought_away = from_theirs;
        }
    }

    const int before = o.plan;
    const auto change = [&](int plan) {
        o.plan = plan;
        v.set_variable(kPlan, plan);
    };
    // Flies after one of them and, when that one is in reach, its guns take it.
    const auto go = [&](std::uint32_t who) {
        if (o.chase != who) out.chase = o.chase = who;
    };
    const auto attack = [&](const Seen& s) {
        if (o.chase == s.actor && gun == s.actor) return;
        if (gun != s.actor && std::hypot(s.at.x - self.x, s.at.z - self.z) < o.range) out.gun = gun = s.actor;
        go(s.actor);
    };

    // Defence
    if (o.plan != kPlanDefence &&
        (threat_dreadnought.who || threat_tank.who || (turrets < 10 && o.plan != kPlanAttack)))
        change(kPlanDefence);
    if (o.plan == kPlanDefence) {
        if (threat_dreadnought.who && (!threat_tank.who || threat_dreadnought.away <= threat_tank.away))
            attack(*threat_dreadnought.who);
        else if (threat_tank.who)
            attack(*threat_tank.who);
        else if (turrets < 10)
            go(0);
        else
            change(kPlanFree);
    }

    // Attack: two tanks or the dreadnought near the player's base
    if (o.plan != kPlanDefence) {
        if (o.plan != kPlanAttack && (own_tanks > 1 || own_dreadnought)) change(kPlanAttack);
        if (o.plan == kPlanAttack) {
            if (own_dreadnought) {
                if (o.chase != own_dreadnought->actor) {
                    const bool near_turret = gun == kNobody && neutral.within(8);
                    go(near_turret ? neutral.who->actor : own_dreadnought->actor);
                }
            } else if (own_tank) {
                go(own_tank->actor);
            } else {
                change(kPlanFree);
            }
        }
    }

    // Free: the first that applies
    if (o.plan == kPlanFree) {
        if (player.within(40) && player.who->weak) {
            const bool fresh = o.chase != player.who->actor;
            attack(*player.who);
            if (fresh) v.set_variable(kComment, kChasesPlayer);
        } else if (dreadnought.within(40)) {
            attack(*dreadnought.who);
        } else if (tank.within(32)) {
            attack(*tank.who);
        } else if (neutral.within(48)) {
            go(neutral.who->actor);
        } else if (chopper.within(24)) {
            attack(*chopper.who);
        } else if (taken.within(40)) {
            go(taken.who->actor);
        } else if (fortress.within(24)) {
            attack(*fortress.who);
        } else if (neutral.who) {
            go(neutral.who->actor);
        } else if (taken.who) {
            go(taken.who->actor);
        } else {
            out.to_point = true;
        }
        // The guns take the player along when he is in reach.
        if (player.who && gun != player.who->actor &&
            (gun == kNobody ||
             (!(dreadnought.who && gun == dreadnought.who->actor) && !(tank.who && gun == tank.who->actor))) &&
            std::hypot(player.who->at.x - self.x, player.who->at.z - self.z) < o.range) {
            out.gun = player.who->actor;
            v.set_variable(kComment, kAttacks);
        }
    }
    if (before != o.plan && o.plan == kPlanAttack) v.set_variable(kComment, kPlanTaken);

    // What it buys. It takes the points and raises the orders, timers in the scripts make the units.
    const auto pay = [&](int order, int units, int price, int count) {
        add(v, order, units);
        add(v, kPoints, -price);
        if (count >= 0) add(v, count, units);
    };
    const auto room = [&](int count) { return kUnits - v.variable(count); };
    const auto own = [&](int outpost) { return v.variable(kOwner + outpost) == o.team; };

    int unaffordable = 0;
    if (o.plan != kPlanDefence) {
        for (const int k : kOrder[o.coin]) {
            if (v.variable(kOwner + k)) continue;
            if (v.variable(kPoints) < kOutpostPrice) {
                ++unaffordable;
                continue;
            }
            v.set_variable(kOwner + k, o.team);
            add(v, kPoints, -kOutpostPrice);
            if (v.variable(kPoints) < kOutpostPrice) break;
        }
    } else {
        if (o.level > 8 && (threat_dreadnought.within(18) || threat_tank.within(16)) && v.variable(kTanks) < kUnits &&
            v.variable(kPoints) > 0)
            pay(kBaseTanks, 1, 1, kTanks);
        const float home = combat_math::around(self, o.base) - o.level * 8;
        if (v.variable(kChoppers) < (o.level >> 2) + 4) {
            if (home < 64) {
                int n = (roll(seed) & 3) + 4 + (o.level >> 2);
                n = std::min({n, room(kChoppers), v.variable(kPoints)}) - 4 + (o.level >> 2) * 2;
                if (n > 0) pay(kBaseChoppers, n, n, kChoppers);
            }
            if (home < 64 || v.variable(kChoppers) <= 9) {
                for (const int k : {2, 3}) {
                    if (!own(k)) continue;
                    int n = std::min(roll(seed) & 3, room(kChoppers));
                    const int left = v.variable(kPoints) - 5;
                    if (left < n * 2) n = left / 2;
                    if (n > 0) pay(kOutpostChoppers + 2 * k, n, 2 * n, kChoppers);
                }
            }
        }
        if (home < 64 && !own_fortress && v.variable(kPoints) > (roll(seed) & 7) + 0x41)
            pay(kFortress, 1, kBigPrice, -1);
    }

    if (o.plan == kPlanAttack) {
        const auto group = [&](int first_order, int count, int at_least, int spread, int extra) {
            for (const int k : {0, 1}) {
                if (!own(k)) continue;
                const int n = std::min((roll(seed) & spread) + extra + (o.level >> 2), room(count));
                if (n > at_least && n * 2 <= v.variable(kPoints)) pay(first_order + 2 * k, n, 2 * n, count);
            }
        };
        group(kOutpostTanks, kTanks, 6, 7, 5);
        if (v.variable(kTanks) > 11) group(kOutpostChoppers, kChoppers, 3, 3, 2);
    }

    if (o.plan == kPlanFree) {
        if (!own_dreadnought && v.variable(kPoints) >= kBigPrice) pay(kDreadnought, 1, kBigPrice, -1);
        const int least = o.level + 6;
        if (o.level < (o.coin ? 8 : 6) && least <= room(kTanks)) {
            for (const int k : {0, 1}) {
                if (!own(k)) continue;
                const int n = std::min((roll(seed) & 7) + o.level + 4 + (o.level >> 2), room(kTanks));
                if (least <= n && n * 2 <= v.variable(kPoints)) pay(kOutpostTanks + 2 * k, n, 2 * n, kTanks);
            }
            if (((v.variable(kOutpostsTaken) == 0 && o.level < 5) || (own(0) && own(1))) && v.variable(kTanks) < 2) {
                int n = (roll(seed) & 3) + 6 + o.level;
                if (v.variable(kRedOutposts) == 4) n += 6;
                n = std::min(n, room(kTanks));
                if (least <= n && n <= v.variable(kPoints)) pay(kBaseTanks, n, n, kTanks);
            }
        }
        if (!o.coin && v.variable(kChoppers) < 1) {
            const int n = std::min({(roll(seed) & 1) + 1, room(kChoppers), v.variable(kPoints)});
            if (n > 0) pay(kBaseChoppers, n, n, kChoppers);
        }
    }
    return out;
}

}  // namespace fcop

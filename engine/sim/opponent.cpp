#include "sim/opponent.h"

#include <algorithm>
#include <cmath>

#include "core/sim_math.h"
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

// What threatens its base, what of its own is near the player's, and what is nearest to itself.
struct Survey {
    Nearest threat_tank, threat_dreadnought;
    Nearest player, dreadnought, tank, chopper, fortress, taken;
    Nearest neutral;
    Nearest own_dreadnought, own_tank;  // nearest to the player's base
    int own_tanks = 0, turrets = 0;
    bool own_fortress = false, own_ship = false;  // ship: a dreadnought, wherever it is
    float home = 0;                               // how far it is from its own base
};

// Who looks around: the opponent, where it stands and the numbers it draws its chances from.
struct Lookout {
    const Opponent& o;
    const Vec3& self;
    unsigned& seed;
};

// The other side, the neutral turrets it has not taken and every turret.
void survey_others(Survey& u, const Lookout& l, const Seen& s) {
    const Opponent& o = l.o;
    const bool enemy = s.team == o.against;
    const float from_base = combat_math::around(s.at, o.base);
    if (s.kind == kTankClass) u.threat_tank.consider(s, from_base, 64);
    if (s.kind == kDreadnoughtClass) u.threat_dreadnought.consider(s, from_base, 72);
    // In the program a turret is two actors of class 8, its body and its gun part, both are counted.
    if (s.kind == kTurretClass && s.team == o.team && from_base < 256) u.turrets += 2;
    const float farther = (9 - o.level) * 0.5f;  // at a low level everything seems farther away
    const float away = combat_math::around(s.at, l.self) + farther;
    if (s.kind == kPlayerClass && !s.hidden) u.player.consider(s, away);
    if (s.kind == kTankClass) u.tank.consider(s, away);
    if (s.kind == kDreadnoughtClass) u.dreadnought.consider(s, away);
    if (s.kind == kAircraftClass) (s.rank < kFortressRank ? u.chopper : u.fortress).consider(s, away);
    if (s.kind != kNeutralClass) return;
    if (enemy) {
        u.taken.consider(s, away);
        return;
    }
    // Program: the best so far grows by a chance with every one it looks at.
    u.neutral.away += (roll(l.seed) & 0x3fff) / 8192.0f;
    if (!u.neutral.who || away < u.neutral.away) u.neutral = {&s, away};
}

void survey_own(Survey& u, const Opponent& o, const Seen& s) {
    const float from_theirs = combat_math::around(s.at, o.their_base);
    if (s.kind == kTankClass && from_theirs <= 52) {
        ++u.own_tanks;
        u.own_tank.consider(s, from_theirs);
    }
    if (s.kind == kAircraftClass && s.rank >= kFortressRank) u.own_fortress = true;
    if (s.kind == kDreadnoughtClass) {
        u.own_ship = true;
        u.own_dreadnought.consider(s, from_theirs, 60);
    }
}

Survey survey(const Opponent& o, const std::vector<Seen>& seen, const Vec3& self, unsigned& seed) {
    Survey u;
    u.home = combat_math::around(self, o.base);
    const Lookout lookout{o, self, seed};
    for (const Seen& s : seen) {
        if (s.team == o.against || (s.kind == kNeutralClass && s.team != o.team) || s.kind == kTurretClass)
            survey_others(u, lookout, s);
        else if (s.team == o.team)
            survey_own(u, o, s);
    }
    return u;
}

// The plan and what it flies after and shoots at.
struct Steering {
    Opponent& o;
    ScriptMachine& v;
    const Vec3& self;
    std::uint32_t& gun;
    Orders& out;

    void change(int plan) {
        o.plan = plan;
        v.set_variable(kPlan, plan);
    }
    // Flies after one of them and, when that one is in reach, its guns take it.
    void go(std::uint32_t who) {
        if (o.chase != who) out.chase = o.chase = who;
    }
    void attack(const Seen& s) {
        if (o.chase == s.actor && gun == s.actor) return;
        if (gun != s.actor && sim_math::hypot(s.at.x - self.x, s.at.z - self.z) < o.range) out.gun = gun = s.actor;
        go(s.actor);
    }
};

void defend(Steering& d, const Survey& u) {
    const Opponent& o = d.o;
    if (o.plan != kPlanDefence &&
        (u.threat_dreadnought.who || u.threat_tank.who || (u.turrets < 10 && o.plan != kPlanAttack)))
        d.change(kPlanDefence);
    if (o.plan != kPlanDefence) return;
    if (u.threat_dreadnought.who && (!u.threat_tank.who || u.threat_dreadnought.away <= u.threat_tank.away))
        d.attack(*u.threat_dreadnought.who);
    else if (u.threat_tank.who)
        d.attack(*u.threat_tank.who);
    else if (u.turrets < 10)
        d.go(0);
    else
        d.change(kPlanFree);
}

// Two tanks or the dreadnought near the player's base.
void lead_attack(Steering& d, const Survey& u) {
    const Opponent& o = d.o;
    if (o.plan == kPlanDefence) return;
    if (o.plan != kPlanAttack && (u.own_tanks > 1 || u.own_dreadnought.who)) d.change(kPlanAttack);
    if (o.plan != kPlanAttack) return;
    if (u.own_dreadnought.who) {
        if (o.chase != u.own_dreadnought.who->actor) {
            const bool near_turret = d.gun == kNobody && u.neutral.within(8);
            d.go(near_turret ? u.neutral.who->actor : u.own_dreadnought.who->actor);
        }
    } else if (u.own_tank.who) {
        d.go(u.own_tank.who->actor);
    } else {
        d.change(kPlanFree);
    }
}

// The free plan: the first that applies.
void pick_target(Steering& d, const Survey& u) {
    if (u.player.within(40) && u.player.who->weak) {
        const bool fresh = d.o.chase != u.player.who->actor;
        d.attack(*u.player.who);
        if (fresh) d.v.set_variable(kComment, kChasesPlayer);
    } else if (u.dreadnought.within(40)) {
        d.attack(*u.dreadnought.who);
    } else if (u.tank.within(32)) {
        d.attack(*u.tank.who);
    } else if (u.neutral.within(48)) {
        d.go(u.neutral.who->actor);
    } else if (u.chopper.within(24)) {
        d.attack(*u.chopper.who);
    } else if (u.taken.within(40)) {
        d.go(u.taken.who->actor);
    } else if (u.fortress.within(24)) {
        d.attack(*u.fortress.who);
    } else if (u.neutral.who) {
        d.go(u.neutral.who->actor);
    } else if (u.taken.who) {
        d.go(u.taken.who->actor);
    } else {
        d.out.to_point = true;
    }
}

// The guns take the player along when he is in reach.
void shoot_player_in_passing(Steering& d, const Survey& u) {
    const Seen* player = u.player.who;
    if (!player || d.gun == player->actor) return;
    const bool busy = d.gun != kNobody && ((u.dreadnought.who && d.gun == u.dreadnought.who->actor) ||
                                           (u.tank.who && d.gun == u.tank.who->actor));
    if (!busy && sim_math::hypot(player->at.x - d.self.x, player->at.z - d.self.z) < d.o.range) {
        d.out.gun = player->actor;
        d.v.set_variable(kComment, kAttacks);
    }
}

// What it buys.
struct Purchase {
    int order = 0;  // the variable of the orders
    int units = 0, price = 0;
    int count = -1;  // the variable that counts the units, -1 none
};

// It takes the points and raises the orders, timers in the scripts make the units.
void pay(ScriptMachine& v, const Purchase& p) {
    add(v, p.order, p.units);
    add(v, kPoints, -p.price);
    if (p.count >= 0) add(v, p.count, p.units);
}

int room(const ScriptMachine& v, int count) {
    return kUnits - v.variable(count);
}

bool owns(const Opponent& o, const ScriptMachine& v, int outpost) {
    return v.variable(kOwner + outpost) == o.team;
}

// true when it came to a free outpost it could not pay.
bool buy_outposts(const Opponent& o, ScriptMachine& v) {
    bool saves = false;
    for (const int k : kOrder[o.coin]) {
        if (v.variable(kOwner + k)) continue;
        if (v.variable(kPoints) < kOutpostPrice) {
            saves = true;
            continue;
        }
        v.set_variable(kOwner + k, o.team);
        add(v, kPoints, -kOutpostPrice);
        if (v.variable(kPoints) < kOutpostPrice) break;
    }
    return saves;
}

void buy_defence(const Opponent& o, ScriptMachine& v, const Survey& u, unsigned& seed) {
    if (o.level > 8 && (u.threat_dreadnought.within(18) || u.threat_tank.within(16)) && v.variable(kTanks) < kUnits &&
        v.variable(kPoints) > 0)
        pay(v, {kBaseTanks, 1, 1, kTanks});
    const float home = u.home - o.level * 8;
    if (v.variable(kChoppers) < (o.level >> 2) + 4) {
        if (home < 64) {
            int n = (roll(seed) & 3) + 4 + (o.level >> 2);
            n = std::min({n, room(v, kChoppers), v.variable(kPoints)}) - 4 + (o.level >> 2) * 2;
            if (n > 0) pay(v, {kBaseChoppers, n, n, kChoppers});
        }
        if (home < 64 || v.variable(kChoppers) <= 9) {
            for (const int k : {2, 3}) {
                if (!owns(o, v, k)) continue;
                int n = std::min(roll(seed) & 3, room(v, kChoppers));
                const int left = v.variable(kPoints) - 5;
                if (left < n * 2) n = left / 2;
                if (n > 0) pay(v, {kOutpostChoppers + 2 * k, n, 2 * n, kChoppers});
            }
        }
    }
    if (home < 64 && !u.own_fortress && v.variable(kPoints) > (roll(seed) & 7) + 0x41)
        pay(v, {kFortress, 1, kBigPrice, -1});
}

void buy_attack(const Opponent& o, ScriptMachine& v, unsigned& seed) {
    const auto group = [&](int first_order, int count, int at_least, int spread, int extra) {
        for (const int k : {0, 1}) {
            if (!owns(o, v, k)) continue;
            const int n = std::min((roll(seed) & spread) + extra + (o.level >> 2), room(v, count));
            if (n > at_least && n * 2 <= v.variable(kPoints)) pay(v, {first_order + 2 * k, n, 2 * n, count});
        }
    };
    group(kOutpostTanks, kTanks, 6, 7, 5);
    if (v.variable(kTanks) > 11) group(kOutpostChoppers, kChoppers, 3, 3, 2);
}

void buy_tanks(const Opponent& o, ScriptMachine& v, bool escorts, unsigned& seed) {
    const int least = o.level + 6;
    if ((o.level >= (o.coin ? 8 : 6) && !escorts) || least > room(v, kTanks)) return;
    for (const int k : {0, 1}) {
        if (!owns(o, v, k)) continue;
        const int n = std::min((roll(seed) & 7) + o.level + 4 + (o.level >> 2), room(v, kTanks));
        if (least <= n && n * 2 <= v.variable(kPoints)) pay(v, {kOutpostTanks + 2 * k, n, 2 * n, kTanks});
    }
    const bool shut_out = v.variable(kOwner) == o.against && v.variable(kOwner + 1) == o.against;
    if (((v.variable(kOutpostsTaken) == 0 && o.level < 5) || shut_out) && v.variable(kTanks) < 2) {
        int n = (roll(seed) & 3) + 6 + o.level;
        if (v.variable(kRedOutposts) == 4) n += 6;
        n = std::min(n, room(v, kTanks));
        if (least <= n && n <= v.variable(kPoints)) pay(v, {kBaseTanks, n, n, kTanks});
    }
}

// saves: it waits for the points of an outpost.
void buy_free(const Opponent& o, ScriptMachine& v, const Survey& u, bool saves, unsigned& seed) {
    if (!u.own_dreadnought.who && v.variable(kPoints) >= kBigPrice) pay(v, {kDreadnought, 1, kBigPrice, -1});
    buy_tanks(o, v, u.own_ship && !saves, seed);
    if (!o.coin && v.variable(kChoppers) < 1) {
        const int n = std::min({(roll(seed) & 1) + 1, room(v, kChoppers), v.variable(kPoints)});
        if (n > 0) pay(v, {kBaseChoppers, n, n, kChoppers});
    }
}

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
    const Survey u = survey(o, seen, self, seed);
    const int before = o.plan;
    Steering steering{o, v, self, gun, out};
    defend(steering, u);
    lead_attack(steering, u);
    if (o.plan == kPlanFree) {
        pick_target(steering, u);
        shoot_player_in_passing(steering, u);
    }
    if (before != o.plan && o.plan == kPlanAttack) v.set_variable(kComment, kPlanTaken);

    bool saves = false;
    if (o.plan != kPlanDefence)
        saves = buy_outposts(o, v);
    else
        buy_defence(o, v, u, seed);
    if (o.plan == kPlanAttack) buy_attack(o, v, seed);
    if (o.plan == kPlanFree) buy_free(o, v, u, saves, seed);
    return out;
}

}  // namespace fcop

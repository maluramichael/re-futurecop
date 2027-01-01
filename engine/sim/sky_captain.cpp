// What Sky Captain (class 37) takes to fly, die and come back, part of sim/enemies.h. What it decides is in
// sim/opponent.cpp.
#include <algorithm>
#include <cmath>

#include "sim/combat_math.h"
#include "sim/enemies.h"

namespace fcop {
namespace {

constexpr int kPlayerClass = 1;
constexpr int kComment = 56, kHit = 5, kRepaired = 4, kReturned = 9;  // of the comment variable
constexpr float kTakes = 1.5f;                                        // cells: it takes an armour item from so far
constexpr float kAtHome = 2;                                          // cells: repaired
constexpr float kNearRefuge = 10;                                     // cells: it turns four times as fast
constexpr int kRoamsLead = 1, kChasesLead = 0;

unsigned chance(unsigned& seed) {
    return (seed = seed * 1103515245u + 12345u) >> 16;
}

bool armour(const Item& t) {
    return t.gone < 0 && (t.def.effects & kArmour);
}

}  // namespace

void Enemies::muster(Combat& combat, const Player& player, ScriptMachine& variables) {
    for (Enemy& e : enemies_) {
        Body* body = e.lead.on ? combat.edit(e.actor) : nullptr;
        if (!body) continue;
        Lead& l = e.lead;
        Opponent& o = l.mind;
        o.team = body->vitals.team;
        o.against = team_;
        open_game(o, variables, rng_);
        o.base = e.start;
        o.their_base = {player.x, player.y, player.z};
        o.range = e.weapons.empty() ? 0 : e.weapons.front().block.range;
        for (std::size_t n = 0; n < e.weapons.size(); ++n)
            e.weapons[n].arc = opponent_arc(o.level, static_cast<int>(n));
        l.box = body->box;
        l.full = opponent_hit_points(o.level, body->full);
        combat.set_hit_points(e.actor, l.full);
        l.hit_points = l.full;
        l.retreat_below = opponent_retreats_below(l.full, chance(rng_));
        l.speed = e.flight.speed = opponent_speed(o.level, e.flight.speed);
        l.turn = e.flight.turn;
        l.decide = 0;
        e.flight.point = plan_point(o);
    }
}

void Enemies::replan() {
    for (Enemy& e : enemies_) e.lead.decide = 0;
}

std::vector<Seen> Enemies::sightings(const Enemy& self, const Combat& combat, const Player& player) const {
    std::vector<Seen> seen;
    seen.reserve(combat.bodies().size() + 1);
    if (player.state != State::Dead) {
        Seen s;
        s.kind = kPlayerClass;
        s.team = team_;
        s.rank = player_rank_;
        s.at = {player.x, player.y, player.z};
        s.weak = player.health < 0.25f;
        s.hidden = player.stealth > 0 || player.shield > 0;
        seen.push_back(s);
    }
    for (const Body& b : combat.bodies())
        if (b.alive && b.part < 0 && b.actor != self.actor)
            seen.push_back({b.actor, b.kind, b.vitals.team, b.rank, b.centre()});
    return seen;
}

void Enemies::repair(Enemy& e, Combat& combat, ScriptMachine& variables) {
    Lead& l = e.lead;
    combat.set_hit_points(e.actor, l.full);
    if (Body* b = combat.edit(e.actor)) b->column = 0;
    l.hit_points = l.full;
    l.retreat_below = opponent_retreats_below(l.full, chance(rng_));
    e.flight.state = kChasesLead;
    e.flight.speed = l.speed;
    e.flight.turn = l.turn;
    e.flight.point = plan_point(l.mind);
    l.decide = 0;
    variables.set_variable(kComment, kRepaired);
}

bool Enemies::retreat(Enemy& e, Combat& combat, ScriptMachine& variables, const Supplies& supplies) {
    Lead& l = e.lead;
    Flight& f = e.flight;
    const int below = l.mind.plan == kPlanFree ? l.retreat_below : l.retreat_below / 2;
    if (combat.body(e.actor)->vitals.hit_points >= below) return true;
    const float home = combat_math::around(e.at, l.mind.base);
    if (home < kAtHome) {
        repair(e, combat, variables);
        return true;
    }
    if (f.state == kChasesLead) {
        f.point = l.mind.base;
        f.state = kRoamsLead;
        f.speed = l.speed * (1 + 1.0f / (1 << (4 - (l.mind.level >> 2))));
        for (EnemyWeapon& w : e.weapons) w.search = w.block.interval;
        return false;
    }
    // To the nearest armour item, when that is nearer than home.
    const Item* nearest = nullptr;
    float away = 0;
    for (const Item& t : supplies.items()) {
        const float d = combat_math::around(e.at, t.body.place.t);
        if (armour(t) && (!nearest || d < away)) {
            nearest = &t;
            away = d;
        }
    }
    if ((nearest ? away : home) < kNearRefuge) f.turn = l.turn * 4;
    if (!nearest) {
        f.point = l.mind.base;
        return false;
    }
    if (away >= home) return true;
    f.point = nearest->body.place.t;
    return false;
}

void Enemies::come_back(Enemy& e, Scene& scene, Combat& combat, ScriptMachine& variables) {
    Lead& l = e.lead;
    combat.revive(e.actor, l.box);
    auto& all = scene.instances;
    all.erase(std::remove_if(all.begin(), all.end(), [&](const Instance& i) { return i.actor == e.actor; }), all.end());
    all.insert(all.end(), l.parts.begin(), l.parts.end());
    e.at = e.start;
    e.flight.speed = l.speed;
    e.flight.turn = l.turn;
    e.flight.state = kRoamsLead;
    e.flight.crashes = false;
    l.dead = 0;
    l.decide = 0;
    l.hit_points = l.full;
    l.retreat_below = opponent_retreats_below(l.full, chance(rng_));
    l.mind.plan = kPlanFree;
    l.mind.chase = kNobody;
    e.flight.point = plan_point(l.mind);
    for (EnemyWeapon& w : e.weapons) {
        w.seen = false;
        w.search = 0;
    }
    variables.set_variable(kComment, kReturned);
}

void Enemies::command(Scene& scene, Combat& combat, const Player& player, ScriptMachine& variables,
                      Supplies& supplies) {
    for (Enemy& e : enemies_) {
        if (!e.lead.on) continue;
        Lead& l = e.lead;
        const Body* body = combat.body(e.actor);
        if (!body) continue;
        if (body->falling) continue;
        if (!body->alive) {
            // Program: (14 - level) * 150 ticks from where it hit the ground.
            const int left = l.dead ? l.dead - kStepTicks : (14 - l.mind.level) * 150;
            l.dead = std::max(left, 0);
            if (left <= 0) come_back(e, scene, combat, variables);
            continue;
        }
        if (body->vitals.hit_points < l.hit_points && !body->struck_by) variables.set_variable(kComment, kHit);
        l.hit_points = body->vitals.hit_points;
        for (std::size_t n = 0; n < supplies.items().size(); ++n) {
            const Item& t = supplies.items()[n];
            if (!armour(t) || combat_math::around(e.at, t.body.place.t) >= kTakes) continue;
            supplies.take(n);
            repair(e, combat, variables);
        }
        std::uint32_t& chase = l.mind.chase;
        if (chase != kNobody &&
            (chase ? !combat.body(chase) || !combat.body(chase)->alive : player.state == State::Dead))
            chase = kNobody;
        if (!retreat(e, combat, variables, supplies)) continue;
        l.decide -= kStepTicks;
        if (l.decide >= 0) continue;
        l.decide = opponent_decides_every(l.mind.level, l.mind.plan, chance(rng_));
        const int plan = l.mind.plan;
        const std::uint32_t gun = !e.weapons.empty() && e.weapons.front().seen ? e.weapons.front().target : kNobody;
        const Orders orders = decide(l.mind, sightings(e, combat, player), e.at, gun, variables, rng_);
        if (orders.chase != kNobody) e.flight.state = kChasesLead;
        if (orders.to_point) e.flight.state = kRoamsLead;
        if (orders.to_point || plan != l.mind.plan) e.flight.point = plan_point(l.mind);
        if (orders.gun != kNobody)
            for (EnemyWeapon& w : e.weapons) {
                w.target = orders.gun;
                w.seen = true;
            }
    }
}

}  // namespace fcop

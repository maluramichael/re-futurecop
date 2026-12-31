#include "sim/enemies.h"

#include <algorithm>

#include "sim/combat_math.h"
#include "sim/enemies_parts.h"

namespace fcop {

using namespace enemies_parts;

std::vector<Taken> Enemies::take_over(Scene& scene, Combat& combat, const Player& player, bool action) {
    std::vector<Taken> out;
    for (Enemy& e : enemies_) {
        Neutral& n = e.neutral;
        Body* body = n.on && n.owner < 0 ? combat.edit(e.actor) : nullptr;
        if (!body) continue;
        const Vec3 here = e.at;
        const auto side_of = [&n](int team) { return team == n.team[0] ? 0 : team == n.team[1] ? 1 : -1; };
        // The program's distance: the longer way and half the shorter one, again with the height for all but the
        // opponent.
        const auto within = [&](const Vec3& at, float radius, bool level) {
            float far_off = combat_math::around(at, here);
            const float up = std::abs(at.y - here.y);
            if (!level) far_off = std::max(far_off, up) + std::min(far_off, up) / 2;
            return far_off < radius + n.reach;
        };
        Taken taken{e.actor, 0, side_of(team_)};
        bool found = action && player.state != State::Dead && taken.side >= 0 &&
                     within({player.x, player.y, player.z}, player.radius, false);
        if (!found)
            combat.nearby(here, n.reach, [&](const Body& b) {
                if (found || b.part >= 0 || (b.kind != kTankClass && b.kind != kOpponentClass)) return;
                const int side = side_of(b.vitals.team);
                const Vec3 c = b.centre();
                // The program takes the radius of the model: half the diagonal of its box.
                const Vec3 size = combat_math::operator-(b.box.high, b.box.low);
                const float radius = combat_math::length(size) / 2;
                if (side < 0 || !within({c.x, b.box.low.y, c.z}, radius, b.kind == kOpponentClass)) return;
                found = true;
                taken.by = b.actor;
                taken.side = side;
            });
        if (!found) continue;
        n.owner = taken.side;
        body->vitals.team = n.team[n.owner];
        body->vitals.flags &= ~kNotLookedFor;
        body->radar = n.radar[n.owner];
        for (EnemyWeapon& w : e.weapons) {
            if (w.block.target_type == 4) w.block.target = n.team[1 - n.owner];
            w.seen = false;
            w.search = 0;
        }
        for (Instance& i : scene.instances)
            if (i.actor == e.actor) {
                i.shift.u += n.shift_u * (n.owner + 1);
                i.shift.v += n.shift_v * (n.owner + 1);
            }
        out.push_back(taken);
        // The program lets Sky Captain think again at once when its side takes one.
        if (taken.side != side_of(team_)) replan();
    }
    return out;
}

// RegisterSpawner (FCopLAPD.exe 0x44eff0): the spawners of a crowd do not all come at once.
int Enemies::first_wait(const Actor& spawner) {
    if (spawner.spawn_full || spawner.spawn_every <= 0) return spawner.spawn_every;
    phases_ = phases_ * 1103515245u + 12345u;
    return static_cast<int>(phases_ >> 16 & 0x7fff) % spawner.spawn_every;
}

template <class Fn>
int Enemies::each_spawner(std::uint32_t who, bool group, Fn fn) {
    int heard = 0;
    for (Spawner& s : spawners_)
        if (group ? static_cast<std::uint32_t>(s.actor.u8(9)) == who : s.actor.number == who) {
            fn(s);
            ++heard;
        }
    return heard;
}

int Enemies::enable(std::uint32_t who, bool group, bool on) {
    return each_spawner(who, group, [on](Spawner& s) {
        if (on && s.off) s.wait = 0;
        s.off = !on;
    });
}

int Enemies::spawn_now(std::uint32_t who, bool group) {
    return each_spawner(who, group, [](Spawner& s) { ++s.asked; });
}

void Enemies::run_spawners(Scene& scene, Combat& combat, World& world, const SpawnScript& script) {
    for (Spawner& s : spawners_) s.alive = 0;
    for (const Enemy& e : enemies_) {
        const Body* b = e.spawner < 0 ? nullptr : combat.body(e.actor);
        if (b && (b->alive || b->falling)) ++spawners_[e.spawner].alive;
    }
    for (std::size_t n = 0; n < spawners_.size(); ++n) {
        Spawner& s = spawners_[n];
        const auto room = [&] { return s.made < s.actor.spawn_total && s.alive < s.actor.spawn_alive; };
        for (; s.asked > 0; --s.asked)
            if (room()) spawn(n, scene, combat, world, script);
        if (s.off || !room()) continue;
        s.wait -= kStepTicks;
        if (s.wait >= 0) continue;
        s.wait += s.actor.spawn_every;
        spawn(n, scene, combat, world, script);
    }
}

void Enemies::spawn(std::size_t n, Scene& scene, Combat& combat, World& world, const SpawnScript& script) {
    Spawner& s = spawners_[n];
    if (script.allowed && !script.allowed(s.actor.number)) return;
    // A copy of the spawner's actor with a number no actor of a file has.
    Actor made = s.actor;
    made.number = s.actor.number + 0x10000u * static_cast<std::uint32_t>(++s.made);
    std::vector<Instance> parts = s.parts;
    for (Instance& i : parts) {
        i.actor = made.number;
        i.home = i.place;
    }
    Enemy e = make(scene, made, parts);
    e.spawner = static_cast<int>(n);
    const Vec3 lift = e.popup.lift;
    for (Instance& i : parts) {
        i.moves = std::max(1, moves(e, made, i));
        i.place.t = plus(i.place.t, lift);
        i.home = i.place;
        mount_guns(e, scene, i, parts.back().model);
        if (e.popup.on) show(scene, i, e.popup, ticks_);
    }
    if (World::is_deck(made)) {
        e.deck = true;
        e.hull = parts.front();
        world.deck(made.number, scene.models.at(e.hull.model), e.hull.place);
    }
    scene.instances.insert(scene.instances.end(), parts.begin(), parts.end());
    const Bounds box{plus(s.box.low, lift), plus(s.box.high, lift)};
    combat.add(made, box, !falls(scene, made).empty(), model_radius(scene, scene.instances, made.number));
    combat.add_parts(scene, made, parts);
    if (World::has_body(made.kind))
        for (const Instance& i : parts)
            world.add_solid(made, scene.models.at(i.model), i.place, i.model, i.mount, &i == parts.data());
    enemies_.push_back(std::move(e));
    ++s.alive;
    if (script.made) script.made(s.actor.number, made.number);
}

}  // namespace fcop

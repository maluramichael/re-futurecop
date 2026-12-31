#include "sim/enemies.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "core/sim_math.h"
#include "sim/combat_math.h"
#include "sim/enemies_parts.h"

namespace fcop {

using namespace enemies_parts;

namespace {

// Flags of a gun block.
constexpr int kNarrowAhead = 0x800;  // fires only almost straight ahead, the flags 1 to 4 then count nothing
constexpr int kByRank = 0x40;        // the most important target first, then the nearest
constexpr int kHitsAll = 0x200;      // its shots hit everybody on their way
constexpr int kLooksAgain = 0x4000;  // before each shot, though it has a target
constexpr int kStraysUp = 8;         // the aim is spread at random up and down,
constexpr int kStraysAside = 0x10;   // and level
constexpr int kInTurn = 0x20;        // the shots leave the two mounts of the model in turn
constexpr float kFenceSeen = 24;     // cells from the player: the beams of fences farther away are left out

// Whether a gun lets a shot go that far off its nose (program, FireEnemyWeapon 0x44d960). The flags 1, 2 and 4 of its
// block hold it back ahead, behind and to the sides; ahead and behind end at the cosine 0xec83 / 65536, about 22.5
// degrees. 0x800 asks for 62000 / 65536. The cosine c is that of the whole angle, height included.
bool lets_go(int flags, float c) {
    constexpr float kSector = 0xec83 / 65536.0f, kNarrow = 62000 / 65536.0f;
    if (flags & kNarrowAhead) return c >= kNarrow;
    return !(flags & (c >= kSector ? 1 : c <= -kSector ? 2 : 4));
}

// Cosine between the nose, raised by pitch, and the way to a target off radians beside it, away cells far and rise up.
float facing(float pitch, float off, float away, float rise) {
    const float length = sim_math::hypot(away, rise);
    if (length <= 0) return sim_math::cos(off);  // no target to measure, it shoots along its nose
    return (sim_math::cos(pitch) * away * sim_math::cos(off) + sim_math::sin(pitch) * rise) / length;
}

}  // namespace

void Enemies::mount_guns(Enemy& e, const Scene& scene, const Instance& part, std::uint32_t last) {
    // A carrier has a gun on each mount, else the gun is the last part.
    for (EnemyWeapon& w : e.weapons)
        if (w.part < 0 ? part.model == last : part.mount == w.part) {
            w.gun = part;
            w.model = &scene.models.at(part.model);
        }
}

// Program (FireEnemyWeapon 0x44d960): a shot leaves a point of the firing part's model in the frame it shows
// (GetPartPoint 0x429830), and aims and looks for walls from there. A gun with flag 0x20 takes points 1 and 0 in turn.
Vec3 Enemies::muzzle(const Enemy& e, const EnemyWeapon& w, const Combat& combat) const {
    const Vec3 middle = combat.body(e.actor)->centre();
    // Hidden, it looks from where it would come out to.
    if (e.popup.on && e.popup.state == Hide::Down) return plus(middle, e.popup.offset);
    const Model* model = w.model;
    if (!model || (model->mounts[0] < 0 && model->mount_tracks.empty())) return middle;
    const int frame = e.popup.on ? frame_at(*model, e.popup.playing, e.popup.elapsed / 300.0f)
                                 : shown_frame(w.gun, *model, ticks_ / 300.0f);
    const bool second = (w.block.flags & kInTurn) && !w.other;
    const int point = second && (model->mounts[1] >= 0 || !model->mount_tracks.empty()) ? 1 : 0;
    return apply(place_of(e, w.gun), mount(*model, point, frame));
}

Vec3 Enemies::gun_middle(const Enemy& e, const EnemyWeapon& w, const Combat& combat) {
    if (!w.model || w.model->bounds.empty()) return combat.body(e.actor)->centre();
    return apply(place_of(e, w.gun), w.model->bounds[0].centre);
}

bool Enemies::turret(const Enemy& e) {
    return e.kind == 6 || e.kind == 8 || e.kind == 30 || e.kind == kNeutralClass;
}

Enemies::Sight Enemies::sight(const Enemy& e, const EnemyWeapon& w, std::uint32_t target, const Combat& combat,
                              const Player& player, const World& world) const {
    Sight s;
    s.muzzle = muzzle(e, w, combat);
    const Body* body = target ? combat.body(target) : nullptr;
    const Vec3 mark = body ? body->middle() : player.model_middle();
    // Program (UpdateTurretActor 0x41c3e0): a gun tilts by the line from the middle of its own model, as it stands, to
    // the middle of the target's, not from the muzzle.
    const Vec3 middle = gun_middle(e, w, combat);
    s.tilt = sim_math::atan2(mark.y - middle.y, flat(middle, mark));
    s.away = flat(s.muzzle, mark);
    s.bearing = towards(s.muzzle, mark);
    s.rise = mark.y - s.muzzle.y;
    Vec3 wall;
    s.clear = !world.blocked(s.muzzle, mark, wall);
    return s;
}

bool Enemies::load(EnemyWeapon& w) {
    if (w.burst <= 0) {
        w.timer += kStepTicks;
        if (w.timer < w.stats.reload) return false;
        w.timer = std::min(w.timer - w.stats.reload, w.stats.delay);
        w.burst = w.stats.burst;
        return false;
    }
    w.timer = std::min(w.timer + kStepTicks, w.stats.delay + kStepTicks);
    return w.timer >= w.stats.delay;
}

// A blocked or not yet aimed shot waits. Program (FireEnemyWeapon 0x44d960): the types 4, 5, 6 and 20 are never
// blocked, and type 8 not while its actor moves. A wall holds back only the types 1 to 3, 7, 15, 16, 18, 19 and 21,
// the shots of the others end at it on their own.
bool Enemies::aimed(const Enemy& e, const EnemyWeapon& w, const Sight& s) {
    const int type = w.stats.type;
    if (combat_math::lobbed(type) || type == 5 || type == 6 || dropped(e, w)) return true;
    const bool past_walls = (type >= 8 && type <= 14) || type == 17;
    if (!s.clear && !past_walls) return false;
    if (w.arc >= 0) return std::abs(wrap(s.bearing - e.aim)) <= w.arc;
    const float pitch = e.nose + w.pitch;
    const Vec3 nose{sim_math::cos(pitch) * sim_math::sin(e.aim), sim_math::sin(pitch),
                    sim_math::cos(pitch) * sim_math::cos(e.aim)};
    return lets_go(w.block.flags,
                   facing(pitch, wrap(s.bearing - e.aim), s.away, s.rise) + combat_math::dot(nose, s.stray));
}

// Program (FireEnemyWeapon 0x44d960): before the sector check flag 8 adds -0x1000 to 0xfff / 65536 to the upright part
// of the unit way, 0x10 the same to both level parts, from two halves of one random number.
void Enemies::scatter(const EnemyWeapon& w, Sight& s) {
    const auto draw = [this] {
        strays_ = strays_ * 1103515245u + 12345u;
        return (static_cast<int>(strays_ >> 16 & 0x1fff) - 0x1000) / 65536.0f;
    };
    s.stray = {};
    if (w.block.flags & kStraysUp) s.stray.y = draw();
    if (w.block.flags & kStraysAside) {
        s.stray.x = draw();
        s.stray.z = draw();
    }
}

bool Enemies::dropped(const Enemy& e, const EnemyWeapon& w) {
    return w.stats.type == combat_math::kSpreadType && e.speed > 0;
}

bool Enemies::ready(const Enemy& e, EnemyWeapon& w, Sight& s) {
    if (!load(w)) return false;
    scatter(w, s);
    return aimed(e, w, s);
}

// Program (0x44d960, 0x44e5e0): a shot that is blocked when it is let go goes back into the burst, unloads the gun and
// sets its timer back 0 to 255 ticks on top. Loading it again takes the whole delay and turns to the other point:
// close by, only one of the two may be inside the fire sector.
void Enemies::hold_back(EnemyWeapon& w) {
    blocks_ = blocks_ * 1103515245u + 12345u;
    w.timer -= w.stats.delay + static_cast<int>(blocks_ >> 16 & 255);
    if (w.block.flags & kInTurn) w.other = !w.other;
}

void Enemies::fire(const Enemy& e, EnemyWeapon& w, const Sight& s, Combat& combat, Player& player, World& world) {
    w.timer -= w.stats.delay;
    --w.burst;
    if (w.block.flags & kInTurn) w.other = !w.other;
    // Program (LaunchProjectileSpread 0x44d7c0): type 8 of a moving actor is not aimed, it takes the actor's way.
    // assumption: at the actor's own speed, as the grenade of type 9 falls; no map has such a gun.
    const Vec3 way{e.speed * sim_math::cos(e.nose) * sim_math::sin(e.heading), e.speed * sim_math::sin(e.nose),
                   e.speed * sim_math::cos(e.nose) * sim_math::cos(e.heading)};
    combat.shoot(e.actor, w.stats, s.muzzle, player, world,
                 {w.target, (w.block.flags & kHitsAll) != 0, nullptr, dropped(e, w) ? &way : nullptr, s.stray});
}

bool Enemies::wants_player(const Enemy& e, const GunBlock& b, const Combat& combat) const {
    if (combat.body(e.actor)->vitals.team == team_) return false;  // never its own side
    switch (b.target_type) {
        case 0:
        case 2:
            return b.target == player_;
        case 1:
            return b.target == kPlayerClass;
        case 3:
            return b.target == player_group_;
        case 4:
            return b.target == team_;
        case 5:
            return b.target >> (team_ & 31) & 1;
        default:
            return false;
    }
}

bool Enemies::wants(const GunBlock& b, const Body& body) {
    switch (b.target_type) {
        case 1:
            return b.target == body.kind;
        case 2:
            return b.target == static_cast<int>(body.actor & 0xFFFF);
        case 3:
            return b.target == body.group;
        case 4:
            return b.target == body.vitals.team;
        case 5:
            return b.target >> (body.vitals.team & 31) & 1;
        default:
            return false;
    }
}

// The nearest one in range and in the cone, in mode 3 with a clear line. By rank the more important one is nearer.
// ponytail: mode 0 takes the first and mode 2 any one in the program, no gun of the maps looked at has them.
bool Enemies::look(const Enemy& e, EnemyWeapon& w, const Combat& combat, const Player& player,
                   const World& world) const {
    struct Choice {
        int rank;
        float away;
        std::uint32_t actor;
        bool operator<(const Choice& o) const {
            return std::tie(o.rank, away, actor) < std::tie(rank, o.away, o.actor);
        }
    };
    std::vector<Choice> found;
    Vec3 muzzle = combat.body(e.actor)->centre();
    if (e.popup.on && e.popup.state == Hide::Down) muzzle = plus(muzzle, e.popup.offset);
    const bool by_rank = (w.block.flags & kByRank) != 0;
    const auto consider = [&](std::uint32_t actor, const Vec3& at, int rank) {
        const float away = flat(muzzle, at);
        if (away < w.block.range && sim_math::cos(wrap(towards(muzzle, at) - e.aim)) >= w.block.cone - 1e-4f)
            found.push_back({by_rank ? rank : 0, away, actor});
    };
    if (player.state != State::Dead && wants_player(e, w.block, combat))
        consider(0, player.model_middle(), player_rank_);
    if (w.block.target_type != 0)
        combat.nearby(muzzle, w.block.range, [&](const Body& b) {
            if (b.part < 0 && b.actor != e.actor && !(b.vitals.flags & kNotLookedFor) && wants(w.block, b))
                consider(b.actor, b.centre(), b.rank);
        });
    std::sort(found.begin(), found.end());
    for (const Choice& c : found) {
        if (w.block.mode == 3 && !sight(e, w, c.actor, combat, player, world).clear) continue;
        w.target = c.actor;
        return true;
    }
    return false;
}

void Enemies::flare(Enemy& e, Combat& combat, Player& player, World& world) {
    for (EnemyWeapon& w : e.weapons) {
        if (w.ahead) {
            Sight s;
            s.clear = true;
            s.bearing = e.aim;
            if (w.off || !ready(e, w, s)) continue;
            w.timer -= w.stats.delay;
            --w.burst;
            const Vec3 from = muzzle(e, w, combat);
            const Vec3 to = plus(from, {w.stats.range * sim_math::sin(e.aim), 0, w.stats.range * sim_math::cos(e.aim)});
            combat.shoot(e.actor, w.stats, from, player, world, {0, false, &to, nullptr, s.stray});
        }
        if (w.at_actor < 0) continue;
        const bool fence = w.stats.type == kBolt;
        if (fence && (w.off || flat(e.at, {player.x, 0, player.z}) > kFenceSeen)) continue;
        const Body* goal = combat.body(static_cast<std::uint32_t>(w.at_actor));
        Sight s;
        s.muzzle = combat.body(e.actor)->centre();
        s.clear = true;
        s.bearing = e.aim;
        if (w.off || !goal || !goal->alive || flat(s.muzzle, goal->centre()) >= w.block.range || !ready(e, w, s))
            continue;
        w.timer -= w.stats.delay;
        --w.burst;
        s.muzzle = muzzle(e, w, combat);
        Vec3 at = goal->middle();
        if (fence) {
            s.muzzle = plus(e.at, e.mounts[w.other]);
            // Somewhere on a ball around its middle, half as wide as the post.
            const auto turn = [this] {
                sparks_ = sparks_ * 1103515245u + 12345u;
                return (sparks_ >> 16 & 4095) * 2 * kPi / 4096;
            };
            const float half = std::max(goal->box.high.x - goal->box.low.x, goal->box.high.z - goal->box.low.z) / 4;
            const float round = turn(), up = turn();
            at = plus(at, {half * sim_math::sin(round) * sim_math::cos(up),
                           half * sim_math::cos(round) * sim_math::cos(up), half * sim_math::sin(up)});
        }
        if (w.block.flags & kInTurn) w.other = !w.other;
        combat.shoot(e.actor, w.stats, s.muzzle, player, world, {goal->actor, false, &at});
    }
}

void Enemies::shoot(Enemy& e, Combat& combat, Player& player, World& world) {
    const bool up = !e.popup.on || e.popup.state == Hide::Up;
    // What it turns to: the target of its first gun that has one.
    float bearing = 0;
    const bool looks = watch(e, bearing, combat, player, world);
    turn_guns(e, up, looks, bearing, combat);
    // A pop-up with an animation shoots with it, in peek().
    if (!up || (e.popup.on && e.popup.tracks && !e.popup.tracks->empty())) return;
    fire_guns(e, combat, player, world);
}

bool Enemies::watch(Enemy& e, float& bearing, Combat& combat, Player& player, World& world) {
    const Vec3 muzzle = combat.body(e.actor)->centre();
    const auto place_of = [&](const EnemyWeapon& w) {
        return w.target ? combat.body(w.target)->middle() : player.model_middle();
    };
    bool looks = false;
    const float step = e.halted ? 0 : e.turn * kSeconds;
    for (EnemyWeapon& w : e.weapons) {
        if (w.at_actor >= 0 || w.ahead) continue;
        if (w.seen) {
            const Body* body = combat.body(w.target);
            const bool there = w.target ? body->alive && wants(w.block, *body) : player.state != State::Dead;
            const Vec3 at = place_of(w);
            w.seen = !w.off && there && flat(muzzle, at) < w.block.range &&
                     sim_math::cos(wrap(towards(muzzle, at) - e.aim)) >= w.block.keep - 1e-4f;
        }
        w.search -= kStepTicks;
        if (!w.off && w.search <= 0 && !w.seen) {
            w.search = w.block.interval;
            w.seen = look(e, w, combat, player, world);
        }
        if (w.seen && !looks) {
            // Program (UpdateTurretActor 0x41c3e0): a turret turns by the line from the middle of its gun.
            bearing = towards(turret(e) ? gun_middle(e, w, combat) : muzzle, place_of(w));
            looks = true;
        }
        if (w.tilts) {
            // Without a target it goes back level.
            const Sight s = w.seen ? sight(e, w, w.target, combat, player, world) : Sight{};
            const float goal = std::clamp(s.tilt, -kPi / 4, kPi / 4);  // program: 45 degrees
            w.pitch += std::clamp(goal - w.pitch, -step, step);
        }
    }
    return looks;
}

// The guns turn to what they see, else back to where they started. A pop-up turns only while it is out, and stays as
// it was.
void Enemies::turn_guns(Enemy& e, bool up, bool looks, float bearing, const Combat& combat) {
    const float step = e.halted ? 0 : e.turn * kSeconds;
    if (e.kind == 26) looks = looks && e.stands_to_shoot(combat.body(e.actor)->vitals.hit_points);
    float goal = looks ? bearing : e.kind == 26 || e.kind == 5 ? e.heading : e.aim0;
    if (e.popup.on && !(up && looks && (e.popup.flags & kTurnsToPlayer))) goal = e.aim;
    e.aim = wrap(e.aim + std::clamp(wrap(goal - e.aim), -step, step));
    if (e.popup.on && up && (e.popup.flags & kSpins)) e.aim = wrap(e.aim + step);
    if (e.limited) e.aim = e.aim0 + std::clamp(wrap(e.aim - e.aim0), -0.375f * kPi, 0.375f * kPi);
    if (e.kind == 6 || e.kind == 30 || e.kind == 27) e.heading = e.aim;
    if (e.kind == 26 && looks) e.heading = e.aim;
}

void Enemies::fire_guns(Enemy& e, Combat& combat, Player& player, World& world) {
    for (EnemyWeapon& w : e.weapons) {
        // Program (UpdateEnemyWeapons 0x44e5e0): a gun loads with or without a target, that of a pop-up only while
        // it is asked. A fence loads in flare().
        if (w.at_actor >= 0 || w.off || (e.popup.on && !w.seen)) continue;
        if (!load(w) || !w.seen) continue;
        Sight s = sight(e, w, w.target, combat, player, world);
        scatter(w, s);
        if (!aimed(e, w, s)) {
            hold_back(w);
            continue;
        }
        // Another one may have come nearer. The shot goes there once the gun has turned.
        if ((w.block.flags & kLooksAgain) && look(e, w, combat, player, world)) {
            s = sight(e, w, w.target, combat, player, world);
            scatter(w, s);
            if (!aimed(e, w, s)) {
                hold_back(w);
                continue;
            }
        }
        fire(e, w, s, combat, player, world);
    }
}

}  // namespace fcop

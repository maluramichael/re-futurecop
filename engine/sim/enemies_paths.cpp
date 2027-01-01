#include "sim/enemies.h"

#include <algorithm>
#include <cmath>

#include "core/sim_math.h"
#include "sim/combat_math.h"
#include "sim/enemies_parts.h"

namespace fcop {

namespace enemies_parts {

float path_speed(int field) {
    return ((field * 256 / 300) >> 4) * 300 / 8192.0f;
}
float path_change(int field) {
    return ((field * 256 / 300 * kStepTicks) >> 4) * 300 / 8192.0f;
}

}  // namespace enemies_parts

using namespace enemies_parts;

namespace {

// What drives brakes for the nearest actor with this flag (recorded in the original, docs/kampf.md): so near its body,
// within 60 degrees of its way and hardly higher or lower. It stands for what has no path within 16 degrees and with
// the middles so near, both measured with rough_length.
constexpr float kBrakesWithin = 2, kStopsWithin = 2, kSameHeight = 0x1400 / 8192.0f;
constexpr float kInTheCone = 0.5f, kStraightAhead = 0xF600 / 65536.0f;
constexpr int kBrakes = 300;       // ticks, again and again while the other one is there
constexpr int kRightAngle = 1024;  // of 4096 the full turn

// The angle between two headings, in the program's 4096ths of a full turn.
int turn_between(float in, float out) {
    return static_cast<int>(std::lround(std::abs(wrap(out - in)) * 4096 / (2 * kPi)));
}

// The program's length of two sides where it looks for who is in the way: up to 3 percent longer than the exact one
// off the axes, so what stands 10 degrees beside a way along the grid does not stop a vehicle.
float rough_length(float a, float b) {
    const float low = std::min(std::abs(a), std::abs(b)), high = std::max(std::abs(a), std::abs(b));
    return low > high / 2 ? (105 * high + 76 * low) / 128 : high + 15 * low / 64;
}

// A link weighs by the highest bit of its dot product with the way to the mark, in 32nds of a cell.
int weight(const Vec3& here, const Vec3& there, const Vec3& mark, bool away) {
    int dot = static_cast<int>(
        std::lround(((there.x - here.x) * (mark.x - here.x) + (there.z - here.z) * (mark.z - here.z)) * 1024));
    if (away) dot = -dot;
    const int bit = dot ? std::ilogb(std::abs(static_cast<double>(dot))) : 0;
    return dot < 0 ? 31 - bit : 32 + bit;
}

}  // namespace

// Where the way mode of a path follower heads. Mode 0 takes any link. 1 to 5 head for the nearest actor in range of a
// class, number, group, team or mask of teams (the value), 9 to 13 away from it, 6 and 14 for the node of that number.
// With a chance in 4096, or nobody in range, any link after all. No map has the modes 7, 8 and 15, here they take any
// link. The range counts from where the actor is, not from the node.
std::optional<Vec3> Enemies::sought(const Enemy& e, const Combat& combat, const Player& player) {
    const Enemy::Seek& s = e.seek;
    const int kind = s.mode > 8 ? s.mode - 8 : s.mode;
    if (kind == 0) return {};
    if (s.chance > 0 && static_cast<int>((random() >> 16) & 0xFFF) < s.chance) return {};
    if (kind == 6 && s.value >= 0 && s.value < static_cast<int>(e.path->size())) return (*e.path)[s.value].at;
    if (kind > 5) return {};
    std::optional<Vec3> mark;
    float nearest = s.range;
    const auto consider = [&](const Vec3& at) {
        if (flat(e.at, at) >= nearest) return;
        nearest = flat(e.at, at);
        mark = at;
    };
    GunBlock who;
    who.target_type = kind;
    who.target = s.value;
    if (player.state != State::Dead && wants_player(e, who, combat)) consider({player.x, player.y, player.z});
    combat.nearby(e.at, s.range, [&](const Body& b) {
        if (b.part < 0 && b.actor != e.actor && !(b.vitals.flags & kNotLookedFor) && wants(who, b))
            consider(b.centre());
    });
    return mark;
}

// Program (ChooseNextPathNode 0x440f70): the way on from the node ahead, at the start from the node it stands at, a tie
// is a coin toss. Unless it may turn back, the node it comes from is out, and the one before that is the last resort,
// shut or not. -1: no way on.
int Enemies::way_on(const Enemy& e, const Combat& combat, const Player& player) {
    const std::vector<PathNode>& net = *e.path;
    const int node = e.starting ? e.from : e.to;
    const std::optional<Vec3> mark = sought(e, combat, player);
    const bool away = e.seek.mode > 8 && e.seek.mode < 14;
    int best = -1, most = -2;
    for (int k = 3; k >= 0; --k) {
        const int link = net[node].link[k];
        const bool last_resort = link == e.before && !e.may_return;
        if (link < 0 || (link == e.from && !e.may_return) || (net[link].blocked && !last_resort)) continue;
        int score = last_resort ? -1 : static_cast<int>(random() >> 16);
        if (mark && !last_resort) score = weight(net[node].at, net[link].at, *mark, away);
        if (score < most || (score == most && (random() >> 16) & 1)) continue;
        most = score;
        best = link;
    }
    return best;
}

// Somebody in the way of what drives, or what drives itself.
struct Enemies::Obstacle {
    std::uint32_t actor = 0, flags = 0;
    int enemy = -1;  // of enemies_, when it follows a path
    Vec3 centre;
    float radius = 0, half = 0;
    Bounds box;
};

std::vector<Enemies::Obstacle> Enemies::obstacles(const Combat& combat, const Player& player) const {
    std::vector<Obstacle> all;
    std::map<std::uint32_t, int> drivers;
    for (int n = 0; n < static_cast<int>(enemies_.size()); ++n)
        if (enemies_[n].path) drivers.emplace(enemies_[n].actor, n);
    for (const Body& b : combat.bodies()) {
        if (!b.alive || b.part >= 0 || (b.vitals.flags & kUntouched)) continue;
        Obstacle o;
        o.actor = b.actor;
        o.flags = b.vitals.flags;
        o.box = b.box;
        if (const auto driver = drivers.find(b.actor); driver != drivers.end()) {
            const Enemy& e = enemies_[driver->second];
            o.enemy = driver->second;
            o.centre = plus(e.at, apply(stand({}, e.heading), e.extent.centre));
            o.radius = e.extent.radius;
            o.half = e.extent.half;
        } else if (b.vitals.flags & kObstacle) {
            const auto other = others_.find(b.actor);
            const Enemy* e = other == others_.end() ? find(b.actor) : nullptr;
            const Extent size = other != others_.end() ? other->second : e ? e->extent : Extent{};
            o.centre = b.centre();
            o.radius = size.radius;
            o.half = size.half;
        } else {
            continue;
        }
        all.push_back(o);
    }
    if (player_blocks_ && player.state != State::Dead) {
        Obstacle o;
        o.flags = kObstacle | kTouches;
        o.centre = plus({player.x, player.y, player.z}, {0, player_extent_.centre.y, 0});
        o.radius = player_extent_.radius;
        o.half = player_extent_.half;
        o.box = {{player.x - 0.3f, player.y, player.z - 0.3f}, {player.x + 0.3f, player.y + 1, player.z + 0.3f}};
        all.push_back(o);
    }
    return all;
}

// In the original only what is in view or has flag 0x100 is an obstacle, here everybody: the camera must not change
// where somebody drives.
void Enemies::brake(const Combat& combat, const Player& player) {
    using combat_math::operator-;
    const std::vector<Obstacle> all = obstacles(combat, player);
    for (const Obstacle& me : all) {
        if (me.enemy < 0) continue;
        Enemy& e = enemies_[me.enemy];
        if (e.stopped || e.never_brakes || e.to < 0) continue;
        const Obstacle* nearest = nullptr;
        float gap = kBrakesWithin;
        for (const Obstacle& o : all) {
            if (&o == &me || !(o.flags & kObstacle)) continue;
            const Vec3 apart = o.centre - me.centre;
            const float between =
                std::max(0.0f, rough_length(rough_length(apart.x, apart.z), apart.y) - o.radius - me.radius);
            if (between >= gap) continue;
            // Who already touches it is a matter of the contact.
            const bool touch = me.box.low.x < o.box.high.x && o.box.low.x < me.box.high.x &&
                               me.box.low.y < o.box.high.y && o.box.low.y < me.box.high.y &&
                               me.box.low.z < o.box.high.z && o.box.low.z < me.box.high.z;
            if (touch && ((me.flags | o.flags) & kTouches)) continue;
            nearest = &o;
            gap = between;
        }
        if (!nearest) continue;
        const Vec3 way = nearest->centre - me.centre;
        if (std::abs(way.y) + me.half - nearest->half > kSameHeight) continue;
        const Vec3 ahead = combat_math::unit((*e.path)[e.to].at - (*e.path)[e.from].at);
        const float away = rough_length(rough_length(way.z, way.y), way.x);  // the program's x is our -z
        const float cosine = away < 0x10 / 8192.0f ? 1 : (ahead.x * way.x + ahead.y * way.y + ahead.z * way.z) / away;
        if (cosine <= kInTheCone) continue;
        if (nearest->enemy >= 0) {
            brake_for(e, *nearest);
            continue;
        }
        e.braking = kBrakes;
        if (cosine >= kStraightAhead && away < kStopsWithin)
            e.wanted = e.kind == 26 ? e.pace() / 4 : 0;
        else
            e.wanted = e.speed / 2 + e.pace() / 4;
    }
}

// The other one is on a path too. On the same net only the one behind brakes, and only for somebody on its own way.
void Enemies::brake_for(Enemy& e, const Obstacle& ahead) {
    Enemy& other = enemies_[ahead.enemy];
    if (other.path == e.path) {
        const std::vector<PathNode>& net = *e.path;
        const auto left = [&net](const Enemy& who) {
            return who.to < 0 ? 0 : flat(net[who.from].at, net[who.to].at) - who.along;
        };
        // One with no way out of its first node stays there.
        const int goal = other.to < 0 ? other.from : other.to;
        if (goal == e.to) {
            if (left(e) <= left(other)) return;
        } else if (e.to != other.from) {
            if (e.next != goal) {
                e.braking = 1;
                return;
            }
        }
    }
    e.wanted = std::min(other.speed / 2, e.pace());
    e.braking = kBrakes;
    if (other.braking > 0) other.braking = 1;  // so that two do not wait for each other
}

void Enemies::move(Enemy& e, const Combat& combat, const Player& player, const World& world) {
    if (!e.path) return;
    advance(e, combat, player, world);
    if (e.tilts_to_ground) {
        using namespace combat_math;
        e.up = unit(e.up * 3 + world.ground_normal(e.at));
        const Vec3 ahead{sim_math::sin(e.heading), 0, sim_math::cos(e.heading)};
        const Vec3 along = cross(unit(cross(e.up, ahead)), e.up);
        e.nose = sim_math::atan2(along.y, sim_math::hypot(along.x, along.z));
        return;
    }
    if (e.to >= 0 && !e.level) {
        const Vec3 &a = (*e.path)[e.from].at, &b = (*e.path)[e.to].at;
        const float run = flat(a, b);
        if (run > 1e-3f) e.nose = sim_math::atan2(b.y - a.y, run);
    }
}

void Enemies::advance(Enemy& e, const Combat& combat, const Player& player, const World& world) {
    // Walkers stand still to shoot.
    if (e.stopped || e.to < 0 || e.stands_to_shoot(combat.body(e.actor)->vitals.hit_points)) {
        e.speed = 0;
        if (!e.stopped) e.wanted = e.pace();
        return;
    }
    change_speed(e);
    if (e.speed <= 0) return;
    const std::vector<PathNode>& net = *e.path;
    e.along += e.speed * kSeconds;
    float length = flat(net[e.from].at, net[e.to].at);
    for (int hops = 0; e.along >= length && hops < 4; ++hops) {
        if (e.next < 0) {
            e.next = way_on(e, combat, player);
            e.turning = false;
            e.bend = 0;
        }
        if (e.next < 0) {
            // Waits at the node until a script lets it go, then it looks for a way again. Program: with path flag
            // 0x8000 it goes for good (DeactivateActor 0x43b170).
            if (e.leaves) left_.push_back(e.actor);
            e.stopped = true;
            e.speed = 0;
            e.along = length;
            break;
        }
        e.along -= length;
        e.before = e.from;
        e.from = e.to;
        e.to = e.next;
        e.next = -1;
        length = flat(net[e.from].at, net[e.to].at);
    }
    const Vec3 &a = net[e.from].at, &b = net[e.to].at;
    const float t = length > 1e-3f ? std::min(1.0f, e.along / length) : 0;
    e.at = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t + e.height, a.z + (b.z - a.z) * t};
    if (e.follow_ground) {
        World::Floor f;
        if (world.floor(e.at.x, e.at.z, e.at.y + 2, f)) e.at.y = f.height;
    }
    if (length > 1e-3f) e.heading = towards(a, b);
    if (e.next < 0) {
        if (!e.turning)
            look_ahead(e, combat, player);
        else if (e.along >= e.bend)
            e.turning = false;  // the next step looks ahead again
    }
    slow_for_turn(e);
}

// Program (AdvancePathMover 0x4402a0): towards the speed it heads for. While it brakes it only gets slower, after that
// it drives as before, in a turn with the part for a right angle, however flat the turn is.
void Enemies::change_speed(Enemy& e) {
    const bool at_quarter = e.kind == 26 && e.sees() && !(e.soldier_bits & 1);
    if (at_quarter != e.at_quarter) {
        e.at_quarter = at_quarter;
        e.wanted = e.pace();
    }
    if (e.braking > 0) {
        e.braking = std::max(0, e.braking - kStepTicks);
        if (!e.braking) e.wanted = e.slowed ? e.pace() * e.in_turns : e.pace();
    }
    if (e.speed > e.wanted)
        e.speed = std::max({e.speed - e.loss, e.wanted, 0.0f});
    else if (!e.braking)
        e.speed = std::min(e.speed + e.gain, e.wanted);
}

// The rest of that step. It slows down as soon as it knows the way on, long before the turn, and drives on as before
// once the turn is behind it. A speed it heads for below an eighth of its own does not count, unless it brakes.
void Enemies::slow_for_turn(Enemy& e) {
    if (e.slowed && !e.turning) {
        e.slowed = false;
        e.wanted = e.pace();
    } else if (e.turning && !e.slowed && e.angle > 0) {
        e.slowed = true;
        if (e.crawls_in_turns)
            e.wanted = e.pace() / 4;
        else if (e.in_turns < 1)
            e.wanted = e.pace() * (1 - (1 - e.in_turns) * std::min(e.angle, kRightAngle) / kRightAngle);
    }
    if (!e.braking && e.wanted < e.pace() / 8) e.wanted = e.pace();
}

// Program (AdvancePathMover 0x4402a0): it chooses the way on from the next node as soon as the turn at the last one is
// behind it, and sticks to it even when a script shuts that node. A turn takes as much of the way after the node as
// before it, at most half of each.
void Enemies::look_ahead(Enemy& e, const Combat& combat, const Player& player) {
    e.next = way_on(e, combat, player);
    if (e.next < 0) return;
    const std::vector<PathNode>& net = *e.path;
    const Vec3 &a = net[e.from].at, &b = net[e.to].at, &c = net[e.next].at;
    const float length = flat(a, b), further = flat(b, c);
    e.angle = turn_between(e.keeps_heading ? e.first_heading : towards(a, b), towards(b, c));
    const bool tilts =
        !e.level && turn_between(sim_math::atan2(b.y - a.y, length), sim_math::atan2(c.y - b.y, further)) != 0;
    const bool on_the_spot = e.sharp || (e.turns_back_at_once && e.next == e.from);
    e.turning = !on_the_spot && (e.angle > 0 || tilts);
    e.bend = e.turning ? std::max(0.0f, std::min({length / 2, length - e.along, further / 2})) : 0;
}

}  // namespace fcop

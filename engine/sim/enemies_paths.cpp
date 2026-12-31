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
constexpr int kBrakes = 300;  // ticks, again and again while the other one is there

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
            e.wanted = e.kind == 26 ? e.cruise / 4 : 0;
        else
            e.wanted = e.speed / 2 + e.cruise / 4;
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
                e.braking = std::min(e.braking, 1);
                return;
            }
        }
    }
    e.wanted = std::min(other.speed / 2, e.cruise);
    e.braking = kBrakes;
    if (other.braking > 0) other.braking = 1;  // so that two do not wait for each other
}

void Enemies::move(Enemy& e, const Combat& combat, const Player& player, const World& world) {
    if (!e.path) return;
    // ponytail: the slope of the path's piece. The program tilts a body that follows the ground with the ground's
    // normal; take that from World::floor if a fire sector on a slope differs.
    if (e.to >= 0 && !e.level) {
        const Vec3 &a = (*e.path)[e.from].at, &b = (*e.path)[e.to].at;
        if (flat(a, b) > 1e-3f) e.nose = sim_math::atan2(b.y - a.y, flat(a, b));
    }
    // Walkers stand still to shoot.
    if (e.stopped || e.to < 0 || e.stands_to_shoot(combat.body(e.actor)->vitals.hit_points)) {
        e.speed = 0;
        return;
    }
    // While it brakes it only gets slower.
    e.braking = std::max(0, e.braking - kStepTicks);
    const bool slow = e.kind == 26 && e.sees() && !(e.soldier_bits & 1);
    const float wanted = e.braking ? e.wanted : slow ? e.cruise / 4 : e.cruise;
    if (e.speed > wanted)
        e.speed = std::max({e.speed - e.loss, wanted, 0.0f});
    else if (!e.braking)
        e.speed = std::min(e.speed + e.gain, wanted);
    if (e.speed <= 0) return;
    const std::vector<PathNode>& net = *e.path;
    e.along += e.speed * kSeconds;
    float length = flat(net[e.from].at, net[e.to].at);
    for (int hops = 0; e.along >= length && hops < 4; ++hops) {
        if (e.next < 0) {
            e.next = way_on(e, combat, player);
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
    if (e.next < 0 && e.along >= e.bend) look_ahead(e, combat, player);
}

// Program (AdvancePathMover 0x4402a0): it chooses the way on from the next node as soon as the turn at the last one is
// behind it, and sticks to it even when a script shuts that node. A turn takes as much of the way after the node as
// before it, at most half of each.
void Enemies::look_ahead(Enemy& e, const Combat& combat, const Player& player) {
    e.next = way_on(e, combat, player);
    if (e.next < 0) return;
    using combat_math::operator-;
    const std::vector<PathNode>& net = *e.path;
    const Vec3 &a = net[e.from].at, &b = net[e.to].at;
    const float length = flat(a, b);
    Vec3 in = b - a, out = net[e.next].at - b;
    if (e.level) in.y = out.y = 0;
    const Vec3 turn = combat_math::unit(out) - combat_math::unit(in);
    const bool no_turn = e.sharp || std::hypot(turn.x, turn.y, turn.z) < 2 * kPi / 4096;
    e.bend = no_turn ? 0 : std::max(0.0f, std::min({length / 2, length - e.along, flat(b, net[e.next].at) / 2}));
}

}  // namespace fcop

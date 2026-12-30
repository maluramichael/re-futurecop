#include "sim/movers.h"
#include "core/sim_math.h"

#include <algorithm>
#include <cmath>

namespace fcop {
namespace {

constexpr int kLiftClass = 10, kSliderClass = 25;
constexpr int kWaits = 0x05, kHalted = 0x02, kOnlyCalled = 0x04;                          // lift flags
constexpr int kStartsAtEnd = 0x01, kTurnsRound = 0x02, kIsFloor = 0x04, kSetsOff = 0x08;  // slider flags
constexpr float kRiding = 0.6f;  // vermutet: that close above the floor the player stands on it, hovering too

// Speeds are per second of 300 ticks, in positions per tick and whole, as the program rounds them.
float per_step(int positions_per_second_of_300) {
    const int per_tick = positions_per_second_of_300 / 300;
    return per_tick * kStepTicks / 8192.0f;
}

// A turn around one of a model's own axes, as the program builds it.
Transform lean(int kind, float angle) {
    const float s = sim_math::sin(angle), c = sim_math::cos(angle);
    Transform t;
    const float pitch[3][3] = {{1, 0, 0}, {0, c, -s}, {0, s, c}}, roll[3][3] = {{c, -s, 0}, {s, c, 0}, {0, 0, 1}};
    const auto& m = kind == 4 ? pitch : roll;
    std::copy(&m[0][0], &m[0][0] + 9, &t.m[0][0]);
    return t;
}

}  // namespace

Movers::Movers(Scene& scene, World& world, Combat& combat) {
    for (const Actor& a : scene.actors) {
        if (a.kind != kLiftClass && (a.disabled || a.kind != kSliderClass)) continue;
        if (a.kind == kLiftClass) {
            // Fields: 16 stops, 17 the start stop plus one, 18 three heights, 24 three waits, 30 up and 32 down
            // speed, 36 flags.
            Lift l;
            l.actor = a.number;
            l.count = std::min(a.u8(16), 3);
            if (l.count < 1) continue;
            for (int i = 0; i < 3; ++i) {
                l.stop[i] = a.i16(18 + 2 * i) / 512.0f;
                l.wait[i] = a.i16(24 + 2 * i) * 256 / 218;
            }
            l.rise = per_step(a.i16(30) * 16);
            l.fall = per_step(a.i16(32) * 16);
            l.flags = a.u8(36);
            l.at = std::clamp(a.u8(17) - 1, 0, l.count - 1);
            l.target = l.at + 1;
            if (l.target >= l.count) {
                l.up = false;
                l.target = std::max(l.at - 1, 0);
            }
            l.timer = (l.flags & kWaits) ? 1 : l.wait[l.at];
            l.waits = a.disabled;
            lifts_.push_back(l);
            if (l.waits) continue;
            for (Instance& i : scene.instances)
                if (i.actor == a.number) i.moves = 1;
            raise(scene, world, combat, lifts_.back(), l.stop[l.at]);
            continue;
        }
        // Fields: 16 how it moves (0 swings around its own place, 1 and 2 along its own axes, 3 up, 4 and 5 tip over),
        // 17 flags, 22 yaw, 24 how far (16.16, 8192 to a cell, of a turning one 4096 to the full turn), 28 speed.
        const int type = a.u8(16), flags = a.u8(17);
        if (type < 0 || type > 5) continue;
        const bool turns = type == 0 || type > 3;
        constexpr float kUnitTurn = 2 * 3.14159265f / 4096;
        const float yaw = a.i16(22) * kUnitTurn;
        float far = a.i32(24) / 8192.0f;
        Slider s;
        s.actor = a.number;
        if (turns) {
            // The shorter way round to the second heading. The program counts headings from east to south.
            const int turn = (((a.i32(24) >> 16) + 2048) & 4095) - 2048;
            far = turn * kUnitTurn;
            s.swings = turn < 0 ? -1 : 1;
            for (const Instance& i : scene.instances)
                if (i.actor == a.number) {
                    s.hinge = i.place.t;
                    s.home = i.place;
                }
            if (type) s.leans = type;
        }
        s.way = type == 3   ? Vec3{0, 1, 0}
                : type == 1 ? Vec3{-sim_math::sin(yaw), 0, -sim_math::cos(yaw)}
                            : Vec3{sim_math::cos(yaw), 0, -sim_math::sin(yaw)};
        if (far < 0) s.way = {-s.way.x, -s.way.y, -s.way.z};
        s.length = std::abs(far);
        const int turn = std::max(a.i32(28), 0) / 300;  // whole units per tick, as in the original
        s.speed =
            turns ? static_cast<float>(turn) * kStepTicks / 65536.0f * kUnitTurn : per_step(std::max(a.i32(28), 0));
        s.flags = flags;
        s.forward = (flags & kStartsAtEnd) != 0;
        if (s.forward) s.gone = s.length;
        if (s.length <= 0 || s.speed <= 0) continue;
        sliders_.push_back(s);
        for (Instance& i : scene.instances)
            if (i.actor == a.number) i.moves = 1;
        if (s.swings)
            swing(scene, world, combat, s, s.gone);
        else
            move(scene, world, combat, a.number, {s.way.x * s.gone, s.way.y * s.gone, s.way.z * s.gone});
        lay(scene, world, combat, s);
        if (flags & kSetsOff) sliders_.back().forward = !s.forward;
    }
}

void Movers::move(Scene& scene, World& world, Combat& combat, std::uint32_t actor, const Vec3& by) {
    if (by.x == 0 && by.y == 0 && by.z == 0) return;
    for (Instance& i : scene.instances)
        if (i.actor == actor) i.place.t = {i.place.t.x + by.x, i.place.t.y + by.y, i.place.t.z + by.z};
    world.shift(actor, by);
    combat.move(actor, by);
}

// The drawbridges: their floor goes along with them.
void Movers::lay(const Scene& scene, World& world, const Combat& combat, const Slider& s) {
    const Body* body = combat.body(s.actor);
    if (!(s.flags & kIsFloor) || (body && !body->alive)) return;
    for (const Instance& i : scene.instances)
        if (i.actor == s.actor) return world.lay(s.actor, scene.models.at(i.model), i.place);
}

void Movers::swing(Scene& scene, World& world, Combat& combat, const Slider& s, float by) {
    if (by == 0) return;
    Bounds box = kNothing;
    const float angle = s.gone * static_cast<float>(s.swings);
    const Transform turn = stand({}, by * static_cast<float>(s.swings));
    for (Instance& i : scene.instances) {
        if (i.actor != s.actor) continue;
        if (s.leans) {
            i.place = combine(s.home, lean(s.leans, angle));
            enclose(box, scene.models.at(i.model), i.place);
            world.put(s.actor, i.model, i.mount, scene.models.at(i.model), i.place);
            continue;
        }
        const Vec3 arm = apply(turn, {i.place.t.x - s.hinge.x, i.place.t.y - s.hinge.y, i.place.t.z - s.hinge.z});
        i.place = combine(turn, i.place);
        i.place.t = {s.hinge.x + arm.x, s.hinge.y + arm.y, s.hinge.z + arm.z};
        enclose(box, scene.models.at(i.model), i.place);
        world.put(s.actor, i.model, i.mount, scene.models.at(i.model), i.place);
    }
    if (box.low.x > box.high.x) return;
    combat.reshape(s.actor, box);
}

// A script has set off the spawner of a lift: it stands there from now on.
void Movers::arrive(Scene& scene, World& world, Combat& combat, Lift& l) {
    for (const Actor& a : scene.actors)
        if (a.number == l.actor && a.disabled) return;
    l.waits = false;
    for (Instance i : scene.waiting) {
        if (i.actor != l.actor) continue;
        i.moves = 1;
        world.add_platform(l.actor, scene.models.at(i.model), i.place);
        scene.instances.push_back(i);
    }
    raise(scene, world, combat, l, l.stop[l.at]);
}

void Movers::raise(Scene& scene, World& world, Combat& combat, Lift& l, float height) {
    const float by = height - l.height;
    l.height = height;
    world.raise(l.actor, by);
    move(scene, world, combat, l.actor, {0, by, 0});
}

void Movers::step(Scene& scene, World& world, Combat& combat, const Player& player, bool action) {
    World::Floor under;
    const bool standing = player.state != State::Dead && world.floor(player.x, player.z, player.y + 0.05f, under) &&
                          player.y - under.height < kRiding;
    for (Lift& l : lifts_) {
        if (l.waits) arrive(scene, world, combat, l);
        if (l.waits || (l.flags & kHalted)) continue;
        const bool waits = (l.flags & kWaits) != 0;
        if (l.timer >= 0) {
            // One that waits, or has no waiting time at this stop, starts when the player on it presses action.
            const bool takes = action && standing && under.actor == l.actor && !(l.flags & kOnlyCalled);
            if ((waits || l.timer == 0) && !takes) continue;
            if (!waits && l.timer > 0) {
                l.timer -= kStepTicks;
                if (l.timer > 0) continue;
            }
            l.timer = -1;
        }
        const int goal = l.target;
        float height = l.height;
        if (l.up) {
            height += l.rise;
            if (height >= l.stop[goal] && ++l.target >= l.count) {
                l.up = false;
                l.target = std::max(goal - 1, 0);
            }
        } else {
            height -= l.fall;
            if (height <= l.stop[goal] && --l.target < 0) {
                l.up = true;
                l.target = std::min(goal + 1, l.count - 1);
            }
        }
        if (l.target != goal) {
            height = l.stop[goal];
            l.timer = waits ? 1 : l.wait[goal];
            l.at = goal;
        }
        raise(scene, world, combat, l, height);
    }
    for (Slider& s : sliders_) {
        const float goal = s.forward ? s.length : 0;
        if (s.gone == goal) continue;
        const float gone = s.forward ? std::min(goal, s.gone + s.speed) : std::max(goal, s.gone - s.speed);
        const float by = gone - s.gone;
        s.gone = gone;
        if (gone == goal && (s.flags & kTurnsRound)) s.forward = !s.forward;
        if (s.swings)
            swing(scene, world, combat, s, by);
        else
            move(scene, world, combat, s.actor, {s.way.x * by, s.way.y * by, s.way.z * by});
        lay(scene, world, combat, s);
    }
}

bool Movers::order(Scene& scene, World& world, Combat& combat, std::uint32_t actor, int message, int value) {
    if (message == 80) {
        for (Slider& s : sliders_)
            if (s.actor == actor) {
                s.forward = value != 0;
                return true;
            }
        return false;
    }
    for (Lift& l : lifts_) {
        if (l.actor == actor && message == 83) {
            l.flags = value ? l.flags & ~kHalted : l.flags | kHalted;
            return true;
        }
        if (l.actor != actor || message != 82) continue;
        if (value == 0) {
            l.timer = -1;
        } else if (value <= 10) {
            // To this stop, unless it is on its way or there already.
            const int stop = value - 1;
            if (l.timer > 0 && l.at != stop && stop < l.count) {
                l.target = stop;
                l.up = stop >= l.at;
                l.timer = -1;
            }
        } else if (value - 11 < l.count) {
            l.target = value - 11;
            l.timer = -1;
            raise(scene, world, combat, l, l.stop[l.target]);
        }
        return true;
    }
    return false;
}

}  // namespace fcop

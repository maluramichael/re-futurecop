// The gun-slot weapons that work in their own way: the flame, the chain of the electric gun and the riot shield. The
// rules are read from the original program, docs/kampf.md says which parts are the engine's own.
#include "core/sim_math.h"
#include "sim/combat.h"
#include "sim/combat_math.h"

namespace fcop {

using namespace combat_math;

namespace {

constexpr float kUnit = 1 / 512.0f;  // of the lengths below, in cells

// The laser's bolt: length, speed and what chance adds to that, in cells and cells per second. With the power-up
// longer and twice as fast.
constexpr float kBoltLength = 1, kPoweredLength = 1.5f, kBoltSpeed = 24, kPoweredSpeed = 48, kBoltChance = 15.5f;
// The lightning jumps on to so many others, so near along each axis.
constexpr int kJumps = 2;
constexpr float kJumpReach = 4;
constexpr std::uint32_t kNoJump = 1;  // flag

constexpr float kFlameReach = 8;  // around the walker, along each axis
constexpr float kJetSeen = 16;    // from the player, farther ones make no flames
constexpr int kFlameFades = 10;   // steps a flame is still seen after it has burned somebody
constexpr std::size_t kMostFlames = 48;
constexpr int kAlwaysBurns = 25;  // class every flame burns, of whatever side (program)

// The riot shield. Its size swings into place on a spring; striking something knocks it back.
constexpr float kShieldUp = 0.5f, kKnock = 16 * kUnit, kPoweredKnock = 80 * kUnit;
constexpr float kSpring = 2, kDamping = 8, kSpringTime = kStepTicks / 256.0f;
constexpr int kShieldHold = 60, kShieldFlash = 4;
constexpr std::uint32_t kNoShield = 0x1000084;  // flags of who does not feel it
constexpr int kStoppedOneIn = 8;                // enemy shots, each step, without the power-up
// A spot of the shield moves on after 63 to 190 ticks, up to an eighth of a turn both ways. It stays within an eighth
// of a turn from level, without the power-up also in the front half. One in eight is charged then.
constexpr float kTurnAround = 2 * 3.14159265f, kSpotStep = kTurnAround / 8;
constexpr float kFront = kTurnAround / 4, kLevel = kTurnAround / 8;
constexpr int kSpotWait = 63, kSpotChance = 128, kChargedOneIn = 8;

// The arcs along the shield and its strikes at others (program: 8 and 32 pieces, half as wide as 16 and 24 / 512).
EffectDef flash_look(std::uint32_t color, int pieces, float half, float fade, float drift) {
    EffectDef d;
    d.kind = 88;
    d.from = color;
    d.size = 2 * half * kUnit;
    d.fade = fade / 4800;
    d.spread = pieces == 8 ? 0.1875f : 0.25f;
    d.beam.pieces = pieces;
    d.beam.drift = drift;
    d.beam.waits = true;
    d.count = 1;
    return d;
}
const EffectDef kArcLook = flash_look(0x303040, 8, 16, 512, 0), kStrikeLook = flash_look(0x7F7FFF, 32, 24, 682, -3);

// An angle beyond the limit is thrown back from it.
float back_from(float angle, float limit) {
    return angle > limit ? 2 * limit - angle : angle < -limit ? -2 * limit - angle : angle;
}

}  // namespace

int Combat::random() {
    seed_ = seed_ * 1103515245u + 12345u;
    return static_cast<int>((seed_ >> 16) & 0x7FFF);
}

void Combat::trace(const Vec3& from, const Vec3& to, bool powered) {
    const float speed = (powered ? kPoweredSpeed : kBoltSpeed) + random() / 32768.0f * kBoltChance;
    const float bolt = powered ? kPoweredLength : kBoltLength;
    const float left = (length(to - from) - bolt) / speed;
    if (left > 0) tracers_.push_back({from, unit(to - from) * speed, left, bolt, powered});
}

// From the struck target on to others near it.
void Combat::chain(const Vec3& at, const WeaponStats& stats, World& world) {
    const int count = static_cast<int>(bodies_.size()), first = random() % count;
    for (int i = 0, jumps = 0; i < count && jumps < kJumps; ++i) {
        const int n = (first + i) % count;
        Body& b = bodies_[n];
        if (n == target_ || !foe(b) || (b.vitals.flags & kNoJump) || !within(b.centre() - at, kJumpReach)) continue;
        bolt(bolt_look(stats), at, b.centre());
        hurt(b, stats.damage, world, kShock);
        ++jumps;
    }
}

void Combat::fade() {
    const auto chance = [this] { return random() / 32768.0f; };
    flashes_.erase(std::remove_if(flashes_.begin(), flashes_.end(), [&chance](Arc& a) { return !step_arc(a, chance); }),
                   flashes_.end());
    for (Tracer& t : tracers_) {
        t.at = t.at + t.way * kSeconds;
        t.left -= kSeconds;
    }
    tracers_.erase(std::remove_if(tracers_.begin(), tracers_.end(), [](const Tracer& t) { return t.left <= 0; }),
                   tracers_.end());
}

// What a flame burns where it is now.
void Combat::touch(Flame& f, Player& player, World& world) {
    // Program: the target of the one who burns, and whoever of another side is near it. Whether shots of actors can
    // hit them (kHitByActors) does not matter.
    const Vec3 walker{player.x, player.y, player.z};
    const Vec3 home = f.owner ? f.home : walker;
    const int team = f.owner ? f.team : team_;
    if (f.owner && player.state != State::Dead &&
        (!f.target || (team != team_ && within(walker - home, kFlameReach))) &&
        distance(f.at, player_box(player)) < f.radius) {
        wound(player, f.damage, f.owner);
        f.spent = kFlameFades;
    }
    for (Body& b : bodies_) {
        if (!b.alive || b.open) continue;
        const bool other =
            b.vitals.team != team && !(b.vitals.flags & kNoDirectDamage) && (b.actor & 0xFFFF) != (f.owner & 0xFFFF);
        const bool by = (other || b.kind == kAlwaysBurns) && within(b.centre() - home, kFlameReach);
        if ((!by && !(f.target && b.actor == f.target)) || distance(f.at, b.box) >= f.radius) continue;
        hurt(b, f.damage, world, kBurning, f.owner);
        f.spent = kFlameFades;
    }
}

// One step of all flames, newest first, the order of the program's list: each moves, burns what it touches and looks
// for a wall on the way from its gun to the newest of its stream, from that to the next older one and so on
// (FlameHitCallback 0x44b2b0). The one behind a wall, or ten steps after it has burnt somebody, goes in the next step
// and takes the older ones of its stream with it (UpdateGlows 0x449430).
void Combat::burn_along(Player& player, World& world) {
    struct Stream {
        std::uint32_t owner = 0;
        Vec3 from;             // the flame before, at first the gun
        bool ended = false;    // the rest of it goes
        bool stopped = false;  // at a wall: the older ones burn nobody any more
    };
    std::vector<Stream> streams;
    for (std::size_t i = flames_.size(); i-- > 0;) {
        Flame& f = flames_[i];
        auto stream =
            std::find_if(streams.begin(), streams.end(), [&f](const Stream& s) { return s.owner == f.owner; });
        if (stream == streams.end()) stream = streams.insert(streams.end(), Stream{f.owner, f.gun});
        if (f.spent > 0) {
            --f.spent;
            if (!f.spent) stream->ended = true;
        }
        f.at = f.at + f.way * kSeconds;
        f.age += kSeconds;
        f.radius += f.grow * kSeconds;
        if (stream->ended || f.age >= f.life) {
            flames_.erase(flames_.begin() + i);
            continue;
        }
        if (stream->stopped) continue;
        if (!f.spent) touch(f, player, world);
        Vec3 wall;
        if (world.blocked(stream->from, f.at, wall)) {
            events_.push_back({wall, f.hit, f.owner ? 0 : 1});
            f.spent = 1;
            stream->stopped = true;
        }
        stream->from = f.at;
    }
}

// The flames on their way, and a new one while the flamethrower goes on and the last one has left the gun.
void Combat::burn(Player& player, World& world) {
    // Program: an actor taken out of play loses its id (DeactivateActor 0x43b170), ClearStaleActorRefs 0x44c520 then
    // drops the shooter of its stream and FlameHitCallback 0x44b2b0 removes the stream with all its flames. One that
    // still falls over is there, and the walker's wreck stays one (KillWalker 0x447610).
    const auto gone = [this](std::uint32_t owner) {
        bool known = false, there = false;
        if (owner) each_of(owner, [&](const Body& b) { known = true, there |= b.alive || b.falling; });
        return known && !there;
    };
    flames_.erase(std::remove_if(flames_.begin(), flames_.end(), [&gone](const Flame& f) { return gone(f.owner); }),
                  flames_.end());
    jets_.erase(std::remove_if(jets_.begin(), jets_.end(), [&gone](const Jet& j) { return gone(j.owner); }),
                jets_.end());
    burn_along(player, world);
    const auto last = [this](std::uint32_t owner) {
        const auto found =
            std::find_if(flames_.rbegin(), flames_.rend(), [owner](const Flame& f) { return f.owner == owner; });
        return found == flames_.rend() ? nullptr : &*found;
    };
    for (Jet& j : jets_) {
        j.ticks -= kStepTicks;
        const EffectDef& look = j.look;
        if (look.life <= 0 || length(j.from - Vec3{player.x, player.y, player.z}) > kJetSeen) continue;
        const Flame* before = last(j.owner);
        if (before && length(j.from - before->at) < look.gap) continue;
        const Vec3 gun = before ? before->gun : j.from;
        flames_.push_back({j.from, unit(j.to - j.from) * look.speed, look.radius, look.grow, look.life, 0,
                           j.stats.damage, j.stats.hit, 0, look.from, j.owner, j.target, j.team, j.from, gun});
    }
    jets_.erase(std::remove_if(jets_.begin(), jets_.end(), [](const Jet& j) { return j.ticks <= 0; }), jets_.end());
    burning_ = std::max(0, burning_ - kStepTicks);
    const auto own = static_cast<std::size_t>(
        std::count_if(flames_.begin(), flames_.end(), [](const Flame& f) { return !f.owner; }));
    if (!burning_ || player.state == State::Dead || flame_.life <= 0 || own >= kMostFlames) return;
    // Program (0x44ae10): the emitter hangs on the right arm.
    const Vec3 from = at_arm(0, player);
    const Flame* before = last(0);
    if (before && length(from - before->at) < flame_.gap) return;
    const Vec3 gun = before ? before->gun : from;
    const Vec3 way = target() ? unit(target()->middle() - from) : forward_of(player);
    flames_.push_back({from,
                       way * flame_.speed + Vec3{player.vx, player.vy, player.vz} * kPace,
                       flame_.radius,
                       flame_.grow,
                       flame_.life,
                       0,
                       burns_.damage,
                       burns_.hit,
                       0,
                       flame_.from,
                       0,
                       0,
                       0,
                       {},
                       gun});
}

// A press switches the shield on or off, holding on leaves it as it is. Released it stays and uses up its ammunition by
// itself, the boosted shots first; it goes out with the last of either.
void Combat::hold_shield(Weapon& weapon, bool held) {
    Shield& s = shield_;
    s.held = std::max(0, s.held - kStepTicks);
    s.drain = std::max(0, s.drain - kStepTicks);
    if (held) {
        if (!s.held) s.on = !s.on;
        s.held = kShieldHold;
        if (!s.on) return;
        s.powered = weapon.power > 0;
        shield_stats_ = weapon.used();
        return;
    }
    if (!s.on || s.held || s.drain) return;
    events_.push_back({s.at, 0, 1, shield_stats_.sound, true});
    int& left = weapon.power > 0 ? weapon.power : weapon.ammo;
    left = std::max(0, left - 1);
    if (!left) s.on = false;
    s.drain = shield_stats_.delay;
}

Vec3 Shield::place(const Spot& spot) const {
    const Vec3 up{0, 1, 0};
    return at + (ahead * spot.way.x + up * spot.way.y + cross(up, ahead) * spot.way.z) * radius;
}

// The spots move on when their time has come, each with an arc from the old place to the new one.
void Combat::wander() {
    Shield& s = shield_;
    const auto chance = [this] { return random() / 32768.0f; };
    for (Shield::Spot& spot : s.spots) {
        spot.wait -= kStepTicks;
        if (spot.wait >= 0) continue;
        spot.wait = kSpotWait + random() % kSpotChance;
        const Vec3 from = s.place(spot);
        spot.yaw += (chance() * 2 - 1) * kSpotStep;
        spot.pitch = back_from(spot.pitch + (chance() * 2 - 1) * kSpotStep, kLevel);
        if (!s.powered) spot.yaw = back_from(spot.yaw, kFront);
        spot.way = {sim_math::cos(spot.pitch) * sim_math::cos(spot.yaw), -sim_math::sin(spot.pitch),
                    sim_math::cos(spot.pitch) * sim_math::sin(spot.yaw)};
        flashes_.push_back(flash(kArcLook, from, s.place(spot), chance));
        if (random() % kChargedOneIn == 0) spot.charged = true;
    }
}

const EffectDef* Combat::beam_of(int bank, int effect) const {
    if (!effects_) return nullptr;
    const auto found = effects_->defs[bank].find(effect);
    return found != effects_->defs[bank].end() && found->second.kind == 88 ? &found->second : nullptr;
}

void Combat::bolt(const EffectDef& look, const Vec3& from, const Vec3& to) {
    const auto chance = [this] {
        sparks_ = sparks_ * 1103515245u + 12345u;
        return (sparks_ >> 16 & 32767) / 32768.0f;
    };
    for (int n = 0; n < look.count; ++n) flashes_.push_back(flash(look, from, to, chance));
}

// Program: the look of the beam effect the gun names, in the bank of the weapons, else one of its own.
const EffectDef& Combat::bolt_look(const WeaponStats& stats) const {
    const EffectDef* const look = beam_of(1, stats.muzzle);
    return look ? *look : kStrikeLook;
}

void Combat::strike(const WeaponStats& stats, const Vec3& from, const Vec3& to) {
    int muzzle = stats.muzzle;
    if (const EffectDef* const look = beam_of(0, muzzle)) {
        bolt(*look, from, to);
        muzzle = look->chain;  // the beam is the effect, what it chains flashes at the muzzle
    }
    events_.push_back({from, muzzle, 0, stats.sound});
}

// The first charged spot strikes there, if it is on that side. false when none did.
bool Combat::strike(const Vec3& at) {
    Shield& s = shield_;
    // NOLINTNEXTLINE(readability-qualified-auto): a pointer in libc++, a class in the MSVC library
    const auto spot = std::find_if(s.spots.begin(), s.spots.end(), [](const Shield::Spot& p) { return p.charged; });
    if (spot == s.spots.end()) return false;
    const Vec3 from = s.place(*spot);
    if (dot(from - s.at, at - s.at) < 0) return false;
    spot->charged = false;
    flashes_.push_back(flash(kStrikeLook, from, at, [this] { return random() / 32768.0f; }));
    return true;
}

// The shield follows the walker, swings to its size and strikes everybody it touches, enemy shots too.
void Combat::push_shield(const Player& player, World& world) {
    Shield& s = shield_;
    if (player.state == State::Dead) s.on = false;
    if (!s.on) {
        s.radius = s.growth = 0;
        s.flash = 0;
        return;
    }
    s.at = {player.x, player.y + kShieldUp, player.z};
    s.ahead = forward_of(player);
    s.flash = std::max(0, s.flash - 1);
    const float size = s.radius, full = shield_stats_.radius;
    s.growth += ((full - size) * kSpring - s.growth * kDamping) * kSpringTime;
    s.radius += s.growth;
    wander();
    // The data of the plain one name no reach, then it goes by its size.
    const float reach = shield_stats_.reach < full ? full * 8 / 5 : shield_stats_.reach;
    const auto covered = [&](const Vec3& to) { return s.powered || dot(to - s.at, s.ahead) >= 0; };
    const auto struck = [&] {
        s.flash = kShieldFlash;
        s.growth = s.powered ? -kPoweredKnock : -kKnock;
    };
    bool alone = true;
    for (Body& b : bodies_) {
        const Vec3 centre = b.centre();
        if (!foe(b) || (b.vitals.flags & kNoShield) || !within(centre - s.at, reach) || !covered(centre)) continue;
        if (distance(s.at, b.box) < size) {
            struck();
            hurt(b, shield_stats_.damage, world, kShock);
        }
        // Powered it also strikes the first one in reach from every charged spot, with the same damage.
        while (s.powered && alone && b.alive && strike(centre)) {
            struck();
            hurt(b, shield_stats_.damage, world, kShock);
        }
        alone = false;
    }
    if (alone)
        for (Shield::Spot& spot : s.spots) spot.charged = false;
    for (std::size_t i = 0; i < shots_.size();) {
        const Shot& shot = shots_[i];
        if (!shot.owner || length(shot.at - s.at) >= size || !covered(shot.at)) {
            ++i;
            continue;
        }
        struck();
        if (!s.powered && random() % kStoppedOneIn) {
            ++i;
            continue;
        }
        show_hit(shot);
        shots_.erase(shots_.begin() + i);
    }
}

// Program (FireBeamSphere 0x44c1f0, UpdateBeamSphere 0x44c5e0): the ball of an actor swings to its size as the riot
// shield does, all around and never powered. It hurts whoever of another side it touches in every step, and stops one
// in eight of the walker's shots.
void Combat::push_domes(Player& player, World& world) {
    for (Dome& d : domes_) {
        d.ticks -= kStepTicks;
        const Body* owner = body(d.owner);
        if (!owner || !owner->alive) d.ticks = 0;
        if (d.ticks <= 0) continue;
        Shield& s = d.ball;
        const int team = owner->vitals.team;
        s.at = owner->centre();
        s.flash = std::max(0, s.flash - 1);
        const float size = s.radius, full = d.stats.radius;
        s.growth += ((full - size) * kSpring - s.growth * kDamping) * kSpringTime;
        s.radius += s.growth;
        const float reach = d.stats.reach < full ? full * 8 / 5 : d.stats.reach;
        const auto struck = [&] {
            s.flash = kShieldFlash;
            s.growth = -kKnock;
        };
        const Bounds walker = player_box(player);
        if (player.state != State::Dead && within((walker.low + walker.high) * 0.5f - s.at, reach) &&
            distance(s.at, walker) < size) {
            struck();
            wound(player, d.stats.damage, d.owner);
        }
        for (Body& b : bodies_) {
            if (!b.alive || b.vitals.team == team || (b.vitals.flags & kNoShield) ||
                !within(b.centre() - s.at, reach) || distance(s.at, b.box) >= size)
                continue;
            struck();
            hurt(b, d.stats.damage, world, kShock, d.owner);
        }
        for (std::size_t i = 0; i < shots_.size();) {
            if (shots_[i].owner || length(shots_[i].at - s.at) >= size) {
                ++i;
                continue;
            }
            struck();
            if (random() % kStoppedOneIn) {
                ++i;
                continue;
            }
            show_hit(shots_[i]);
            shots_.erase(shots_.begin() + i);
        }
    }
    domes_.erase(std::remove_if(domes_.begin(), domes_.end(), [](const Dome& d) { return d.ticks <= 0; }),
                 domes_.end());
}

}  // namespace fcop

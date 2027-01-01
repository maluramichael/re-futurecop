#include "sim/combat.h"

#include <algorithm>
#include <cmath>

#include "core/sim_math.h"
#include "sim/combat_math.h"

namespace fcop {

using namespace combat_math;

namespace {

constexpr int kPlayerClass = 1, kNeutralClass = 36, kWeaponClass = 99;
constexpr int kCarrier = 28;
constexpr std::size_t kPartFlags = 56;  // of a carrier, one byte a mount
constexpr int kOwnHitPoints = 1;
// Read from the program, where it turns the choice of the menu into a weapon.
constexpr int kMenuWeapons[kWeapons][kChoices] = {{0, 2, 1, 3, 5}, {16, 18, 19, 20, 21}, {32, 34, 33, 35, 36}};
constexpr int kMiniGun = 10, kLaser = 12, kElectric = 11, kShieldType = 13;
constexpr int kBurnTicks = 50;
// Program (FireWeapon 0x459179, UpdateWalkerAim 0x447329): a heavy shot starts this long a kick of the arm that shot,
// back for the first 44 ticks and slowly home for the rest.
constexpr int kKickTicks = 132, kKickHome = 88;
constexpr int kDomeTicks = 120;              // program: an actor's shield, from its last shot
constexpr int kHoming = 3;                   // the type of a homing shot
constexpr int kLeadType = 2;                 // of the shot of an actor that leads its target
constexpr int kOnce = 4;                     // flag of a weapon: once per press, and the next press sets the shot off
constexpr float kWalkerHalf = 189 / 512.0f;  // half its height, of a scene without its model
constexpr float kClimb = 0xa000 / 65536.0f;  // how much steeper the K-9 drone aims while it rises

// Bits of an actor's flags.
constexpr std::uint32_t kNoSplashDamage = 0x200080, kOnlyDirectDamage = 0x200000;

// Targeting: 12 cells ahead, within 12.5 degrees to lock on and 25 to stay locked, and the flags that end a lock.
constexpr float kLockRange = 12, kLockCone = 0xF9EE / 65536.0f, kKeepCone = 0xE804 / 65536.0f;
constexpr std::uint32_t kEndsLock = 0x20001;

// Program: ammunition and armour are the data's on hard, a quarter more on normal, half more on easy.
int scaled(int value, int difficulty) {
    return value + value * difficulty / 4;
}

constexpr float kLosesHidden = 4;  // cells

constexpr int kShotTicks = 1500;  // ponytail: the original slows a shot down after this, here it ends

// vermutet: where the shots leave the walker, and where the mortar aims without a target.
constexpr float kMuzzleUp = 0.6f, kMuzzleAhead = 0.3f, kLobAhead = 6;

// vermutet: the player's box for shots and for what can be driven through, and how close counts as touching.
constexpr float kPlayerRadius = 0.3f, kPlayerTall = 1, kTouch = 0.05f;
constexpr float kStray = 1;                   // cells: more than anybody moves in the step since sort()
constexpr std::uint32_t kStopsPlayer = 0x40;  // flag: the player runs into it instead of through it

// The classes that move or stand in the player's way; floors and lifts are left out.
bool can_touch(int kind) {
    for (const int k : {5, 6, 8, 9, 11, 20, 26, 27, 28, 30, 33, 36})
        if (k == kind) return true;
    return false;
}

// Types of an actor's shot that follow its target.
bool follows(int type) {
    return type == kHoming || type == 18 || type == 19 || type == kDroneType;
}

// Program (actor weapon type 2, the only one that leads): where the target will be, looked up in slices of 64 ticks
// until the shot has caught up or is out of range, and from there back half a slice. A shot more than 16 times as fast
// as its target looks one slice ahead only.
Vec3 lead(const Vec3& from, Vec3 at, const Vec3& velocity, const WeaponStats& stats) {
    constexpr float kSlice = 64 / 300.0f;
    const Vec3 step = velocity * kSlice;
    float reach = 0;
    int slices = stats.speed <= 16 * length(velocity) ? 0 : 8;
    do {
        at = at + step;
        reach += stats.speed * kSlice;
    } while (length(at - from) > reach && stats.range > reach && ++slices < 9);
    return at - step * 0.5f;
}

bool hits_at_once(int type) {
    return type >= kMiniGun && type < kShieldType;
}

// What a weapon shows at the gun or with its shell, or nothing.
EffectDef flame_of(const EffectData* effects, const WeaponStats& s) {
    const bool flies = lobbed(s.type) || s.type == kGrenadeType;
    if (!effects || (!flies && s.type != kFlamethrower && s.type != kBeamType && s.type != kRingType))
        return EffectDef{};
    auto found = effects->defs[1].find(s.muzzle);
    // With a shell flies the first picture of the chain, if it is one that goes along.
    for (int n = 0; flies && n < 4 && found != effects->defs[1].end() && found->second.kind != 93; ++n)
        found = effects->defs[1].find(found->second.chain);
    const bool none = found == effects->defs[1].end() || (flies && !found->second.follows);
    return none ? EffectDef{} : found->second;
}

// Half the height of the first box of a model, otherwise without one.
float half_height(const Scene& scene, int model, float otherwise) {
    const auto found = scene.models.find(static_cast<std::uint32_t>(model));
    return found == scene.models.end() || found->second.bounds.empty() ? otherwise : found->second.bounds[0].half.y;
}

}  // namespace

Vec3 combat_math::lob(const Vec3& from, const Vec3& to, float speed, float gravity) {
    const Vec3 d = to - from;
    const float far = std::max(sim_math::hypot(d.x, d.z), 0.1f);
    const float v2 = speed * speed;
    const float disc = v2 * v2 - gravity * (gravity * far * far + 2 * d.y * v2);
    const float slope = (v2 + std::sqrt(std::max(disc, 0.0f))) / (gravity * far);
    const float flat = speed / std::sqrt(1 + slope * slope);
    return {d.x / far * flat, flat * slope, d.z / far * flat};
}

Bounds combat_math::player_box(const Player& p) {
    return {{p.x - kPlayerRadius, p.y, p.z - kPlayerRadius},
            {p.x + kPlayerRadius, p.y + kPlayerTall, p.z + kPlayerRadius}};
}

float combat_math::enters(const Vec3& from, const Vec3& to, const Bounds& box) {
    float in = 0, out = 1;
    const float start[3] = {from.x, from.y, from.z}, end[3] = {to.x, to.y, to.z};
    const float low[3] = {box.low.x, box.low.y, box.low.z}, high[3] = {box.high.x, box.high.y, box.high.z};
    for (int i = 0; i < 3; ++i) {
        const float d = end[i] - start[i];
        if (std::abs(d) < 1e-7f) {
            if (start[i] < low[i] || start[i] > high[i]) return 2;
            continue;
        }
        const float a = (low[i] - start[i]) / d, b = (high[i] - start[i]) / d;
        in = std::max(in, std::min(a, b));
        out = std::min(out, std::max(a, b));
    }
    return in <= out ? in : 2;
}

Loadout loadout(const int (&choice)[kWeapons]) {
    Loadout out = kStartLoadout;
    for (int slot = 0; slot < kWeapons; ++slot)
        if (choice[slot] >= 0 && choice[slot] < kChoices) out[slot] = kMenuWeapons[slot][choice[slot]];
    return out;
}

Vec3 Body::centre() const {
    return (box.low + box.high) * 0.5f;
}

Combat::Combat(const Scene& scene, const Loadout& weapons, const EffectData* effects, int difficulty)
    : scene_(&scene), effects_(effects), difficulty_(difficulty) {
    walker_half_ = kWalkerHalf;
    for (const Actor& a : scene.actors) {
        PlayerWeapon w;
        if (a.kind == kWeaponClass && player_weapon(a, w))
            for (int slot = 0; slot < kWeapons; ++slot)
                if (w.id == weapons[slot])
                    weapons_[slot] = {w.id,
                                      w.normal,
                                      w.powered,
                                      scaled(w.normal.ammo, difficulty),
                                      0,
                                      0,
                                      w.normal.burst,
                                      flame_of(effects, w.normal),
                                      flame_of(effects, w.powered),
                                      half_height(scene, w.normal.model, 0),
                                      half_height(scene, w.powered.model, 0)};
        if (a.kind == kPlayerClass && team_ == 0) {
            const Vitals v = vitals(a);
            team_ = v.team;
            player_points_ = static_cast<float>(std::max(1, scaled(v.hit_points, difficulty)));
            player_contact_ = a.i16(6);
            if (!a.slots.empty() && a.slots[0].type == "Cobj")
                walker_half_ = half_height(scene, static_cast<int>(a.slots[0].number), kWalkerHalf);
        }
    }
    for (const Actor& a : scene.actors) {
        if (a.disabled || !World::has_body(a.kind)) continue;
        Bounds box = kNothing;
        for (const Instance& i : scene.instances)
            if (i.actor == a.number) enclose(box, scene.models.at(i.model), i.place);
        add(a, box, !falls(scene, a).empty(), model_radius(scene, scene.instances, a.number));
        if (a.kind == 6 || a.kind == 8 || a.kind == 30 || a.kind == kNeutralClass)
            for (const Instance& i : scene.instances)
                if (i.actor == a.number && !bodies_.empty() && bodies_.back().actor == a.number)
                    bodies_.back().at = i.place.t;  // the gun stands last
        add_parts(scene, a, scene.instances);
    }
    for (Body& b : bodies_) b.stood = b.at;
}

void Combat::add_parts(const Scene& scene, const Actor& a, const std::vector<Instance>& instances) {
    constexpr std::size_t kPartEffects = 60;
    if (a.kind != kCarrier) return;
    for (const Instance& i : instances) {
        if (i.actor != a.number || i.mount < 0 || !(a.u8(kPartFlags + i.mount) & kOwnHitPoints)) continue;
        Body part;
        part.actor = a.number;
        part.kind = a.kind;
        part.part = i.mount;
        enclose(part.box, scene.models.at(i.model), i.place);
        part.at = i.place.t;
        part.radius = model_radius(scene, {i}, a.number);
        part.vitals = vitals(a);
        part.vitals.flags &= ~0x20001u;  // it can be locked on, whatever the carrier says
        part.vitals.effects = a.u8(kPartEffects + i.mount);
        part.full = part.vitals.hit_points;
        first_.emplace(part.actor, static_cast<int>(bodies_.size()));
        bodies_.push_back(part);
    }
}

void Combat::add(const Actor& a, const Bounds& box, bool falls, float radius) {
    if (box.low.x > box.high.x) return;
    Body body;
    body.actor = a.number;
    body.kind = a.kind;
    body.box = box;
    body.at = {a.east, box.low.y, -a.south};
    body.radius = radius;
    body.vitals = vitals(a);
    // The gun can then be locked on, whatever the record says of the vehicle (the cannon of M2C). Bit 0 would also give
    // it hit points of its own, no record has that (test no_path_turret_has_a_gun_with_hit_points_of_its_own).
    if (locked_by_gun(a)) body.vitals.flags &= ~0x20001u;
    // Program: nobody locks on to a neutral turret until somebody has taken it.
    if (a.kind == kNeutralClass) body.vitals.flags |= kNotLookedFor;
    // Program: the gun hands a hit on to its base and the base to the gun (TurretActorHandler 0x41bc60, ItemHandler
    // 0x41ce30), a part without hit points of its own to its owner (TurretPartHandler 0x4253c0).
    body.each_part = a.kind == 8 || a.kind == 33 || a.kind == kNeutralClass || a.kind == kCarrier ||
                     (a.kind == 20 && !(a.u8(kPartFlags) & kOwnHitPoints));
    for (int mount = 0; a.kind == kCarrier && mount < 4; ++mount)
        if (a.u8(kPartFlags + mount) & kOwnHitPoints) body.apart |= 1u << mount;
    body.full = body.vitals.hit_points;
    body.contact = a.i16(6);
    body.touches = can_touch(a.kind);
    body.falls = falls;
    body.tears = falls && a.kind == 26;
    // Program (AircraftHandler 0x420240): 10 of 16 aircraft crash, Sky Captain always.
    body.crashes = a.kind == 9 ? 10 : a.kind == 37 ? 16 : 0;
    body.group = a.u8(9);
    body.rank = std::min<int>(a.u8(11), 15);
    first_.emplace(body.actor, static_cast<int>(bodies_.size()));
    bodies_.push_back(body);
}

void Combat::sort() {
    for (std::vector<int>& tile : tiles_) tile.clear();
    for (int i = 0; i < static_cast<int>(bodies_.size()); ++i)
        if (bodies_[i].alive) over(bodies_[i].box, [&](int tile) { tiles_[tile].push_back(i); });
}

void Combat::move(std::uint32_t actor, const Vec3& by) {
    each_of(actor, [&](Body& b) {
        b.box = {b.box.low + by, b.box.high + by};
        b.at = b.at + by;
        b.way = by * (1 / kSeconds);
    });
}

void Combat::set_middle(std::uint32_t actor, const Vec3& middle, const Vec3& at) {
    if (Body* b = edit(actor)) {
        b->aim = middle;
        b->at = at;
    }
}

void Combat::reshape(std::uint32_t actor, const Bounds& box) {
    if (Body* b = edit(actor)) b->box = box;
}

void Combat::shield(std::uint32_t actor, bool on) {
    constexpr std::uint32_t kHidden = kNoDirectDamage | 1;
    if (Body* b = edit(actor)) b->vitals.flags = on ? b->vitals.flags | kHidden : b->vitals.flags & ~kHidden;
}

// The boost counts shots and picking it up again fills it, it does not add up.
void Combat::give(unsigned effects, int amount, Player& player) {
    if (effects & kCloak) player.stealth = 13500;
    if (effects & kBarrier) player.shield = 6000;
    if (effects & kArmour) player.health = amount < 0 ? 1.0f : std::min(1.0f, player.health + amount / player_points_);
    for (int slot = 0; slot < kWeapons; ++slot) {
        Weapon& w = weapons_[slot];
        const int full = scaled(w.stats.max_ammo, difficulty_);
        if ((effects & (kRefillGun << slot)) && w.ammo < full)
            w.ammo = amount < 0 ? full : std::min(full, w.ammo + amount);
        if ((effects & (kPowerGun << slot)) && w.powered.max_ammo > 0) {
            if (w.power <= 0) w.burst = w.powered.burst;
            w.power = scaled(w.powered.max_ammo, difficulty_);
        }
    }
}

void Combat::max_armour(Player& player) {
    player_points_ = 0x7FFF;
    player.health = 1;
}

void Combat::rearm(Player& player) {
    player.health = 1;
    for (Weapon& w : weapons_) {
        w.ammo = scaled(w.stats.max_ammo, difficulty_);
        w.power = 0;
        w.wait = 0;
        w.burst = w.stats.burst;
    }
}

void Combat::wound(Player& player, int points, std::uint32_t by) {
    if (spares || player.unhurt || player.shield > 0) return;
    if (points > 0 && by) walker_hit_by_ = by;
    player.health = std::max(0.0f, player.health - points / player_points_);
}

// Both take the other's contact damage; flag 0x80 takes none. The original does this every step. What stops the
// player (flag 0x40) is touched when the player was pushed out of it in this step.
void Combat::touch(Player& player, World& world) {
    Bounds reach = player_box(player);
    reach.low = reach.low - Vec3{kTouch, -kTouch, kTouch};
    reach.high = reach.high + Vec3{kTouch, 0, kTouch};
    for (Body& b : bodies_) {
        const bool stops = b.vitals.flags & kStopsPlayer;
        if (!b.alive || !(stops || b.touches)) continue;
        const std::vector<std::uint32_t>& in = player.touching();
        const bool now = stops ? std::find(in.begin(), in.end(), b.actor) != in.end()
                               : reach.low.x < b.box.high.x && reach.high.x > b.box.low.x &&
                                     reach.low.y < b.box.high.y && reach.high.y > b.box.low.y &&
                                     reach.low.z < b.box.high.z && reach.high.z > b.box.low.z;
        if (now) {
            if (b.contact > 0) wound(player, b.contact, b.actor);
            if (player_contact_ > 0 && b.touches) {
                World::Body box;
                box.place.t = box.middle = (b.box.low + b.box.high) * 0.5f;
                box.half = (b.box.high - b.box.low) * 0.5f;
                box.ground = std::hypot(box.half.x, box.half.z);
                box.tall = box.half.y;
                torn_from_ = player.touching_middle(box);
                hurt(b, player_contact_, world, kRunOver);
                torn_from_ = player.model_middle();
            }
        }
    }
}

void Combat::shoot(std::uint32_t owner, const WeaponStats& stats, const Vec3& from, Player& player, World& world,
                   const Mark& mark) {
    fired_.push_back(owner);
    const int target = mark.actor ? first_of(mark.actor) : -1;
    const Vec3 to = mark.at ? *mark.at : target < 0 ? player.model_middle() : bodies_[target].middle();
    if (stats.type == kShieldType) {
        auto dome = std::find_if(domes_.begin(), domes_.end(), [owner](const Dome& d) { return d.owner == owner; });
        if (dome == domes_.end()) dome = domes_.insert(domes_.end(), Dome{owner, {}, 0, {}});
        dome->stats = stats;
        dome->ticks = kDomeTicks;
        return;
    }
    if (stats.type == kFlamethrower) {
        events_.push_back({from, 0, 1, stats.sound});
        auto jet = std::find_if(jets_.begin(), jets_.end(), [owner](const Jet& j) { return j.owner == owner; });
        if (jet == jets_.end()) jet = jets_.insert(jets_.end(), Jet{});
        jet->owner = owner;
        jet->from = from;
        jet->to = to;
        jet->stats = stats;
        jet->ticks = kBurnTicks;
        jet->target = mark.actor;
        const Body* shooter = body(owner);
        jet->team = shooter ? shooter->vitals.team : -1;
        if (!effects_) return;
        const auto look = effects_->defs[0].find(stats.muzzle);
        if (look != effects_->defs[0].end()) jet->look = look->second;
        return;
    }
    Vec3 at;
    if (hits_at_once(stats.type)) {
        const bool stopped = world.blocked(from, to, at);
        if (stats.type == kElectric)
            strike(stats, from, stopped ? at : to);
        else {
            events_.push_back({from, stats.muzzle, 0, stats.sound});
            events_.back().way = to - from;
        }
        events_.push_back({stopped ? at : to, stats.hit});
        if (stopped || mark.at) return;  // a beam between two posts only shows
        if (target < 0)
            wound(player, stats.damage, owner);
        else if (bodies_[target].alive)
            hurt(bodies_[target], stats.damage, world, stats.kind, owner);
        return;
    }
    Shot shot;
    shot.stats = stats;
    shot.id = ++shots_fired_;
    shot.owner = owner;
    shot.all = mark.all;
    shot.at = shot.start = from;
    if (mark.carried) {
        shot.stats.type = kGrenadeType;
        shot.way = *mark.carried;
        shot.gravity = stats.range;
        shot.fuse = stats.fuse;
    } else if (lobbed(stats.type) || stats.type == kGrenadeType) {
        shot.way = lob(from, to, stats.speed, stats.range);
        shot.gravity = stats.range;
        shot.fuse = stats.fuse;
    } else {
        // Program: a hidden walker is not led, the shot goes straight at it.
        Vec3 ahead = to;
        if (stats.type == kLeadType && stats.speed > 0 && (target >= 0 || player.stealth <= 0))
            ahead = lead(from, to, target >= 0 ? bodies_[target].way : Vec3{player.vx * kPace, 0, player.vz * kPace},
                         stats);
        shot.way = unit(ahead - from) + mark.stray;  // not made a unit again: the program flies it as it is
        shot.speed = stats.accel > 0 ? stats.speed / 8 : stats.speed;
        if (follows(stats.type)) shot.target = target < 0 ? kAtPlayer : target;
    }
    events_.push_back({from, stats.muzzle, 0, stats.sound});
    events_.back().shot = shot.id;
    events_.back().way = shot.way;
    events_.back().points = points_of(shot);
    pieces_.push_back(shot);  // like the walker's, see fire()
}

const Body* Combat::body(std::uint32_t actor) const {
    const int first = first_of(actor);
    return first < 0 ? nullptr : &bodies_[first];
}

std::vector<std::uint32_t> Combat::take_destroyed() {
    std::vector<std::uint32_t> out;
    out.swap(destroyed_);
    return out;
}

std::vector<std::uint32_t> Combat::take_falling() {
    std::vector<std::uint32_t> out;
    out.swap(falling_);
    return out;
}

std::vector<Hit> Combat::take_hits() {
    std::vector<Hit> out;
    out.swap(hits_);
    return out;
}

std::vector<std::uint32_t> Combat::take_fired() {
    std::vector<std::uint32_t> out;
    out.swap(fired_);
    return out;
}

bool Combat::take_out(std::uint32_t actor, World& world) {
    if (!edit(actor)) return false;
    each_of(actor, [](Body& part) { part.alive = false; });
    world.remove(actor);
    return true;
}

bool Combat::set_hit_points(std::uint32_t actor, int points) {
    bool found = false;
    each_of(actor, [&](Body& b) {
        if (!b.alive) return;
        b.vitals.hit_points = b.full = points;
        found = true;
    });
    return found;
}

void Combat::revive(std::uint32_t actor, const Bounds& box) {
    each_of(actor, [&](Body& b) {
        b.alive = true;
        b.stood.reset();
        b.box = box;
        b.vitals.hit_points = b.full;
        b.column = b.kinds = 0;
    });
}

Body* Combat::edit(std::uint32_t actor) {
    Body* out = nullptr;
    each_of(actor, [&](Body& b) {
        if (!out && b.alive) out = &b;
    });
    return out;
}

void Combat::damage(std::uint32_t actor, int points, World& world) {
    if (Body* b = edit(actor)) hurt(*b, points, world);
}

std::vector<std::pair<std::uint32_t, int>> Combat::take_lost() {
    std::vector<std::pair<std::uint32_t, int>> out;
    out.swap(lost_);
    return out;
}

std::vector<EffectEvent> Combat::take_events() {
    std::vector<EffectEvent> out;
    out.swap(events_);
    return out;
}

// Program (UpdateWalkerAim 0x4470d0): the cockpit pitches and turns toward the lock, this far and this much a step at
// most, and back to level without one. Its length on the ground is the longer axis and some of the shorter one.
void Combat::lean_to_target(const Player& player) {
    constexpr int kPitch = 400, kYaw = 0x80, kRate = 0x18;
    constexpr float kUnits = kTurn / (2 * 3.14159265f);
    Lean want;
    if (const Body* locked = target()) {
        const Vec3 d = locked->middle() - mount_;
        float longer = std::max(std::fabs(d.x), std::fabs(d.z)), shorter = std::min(std::fabs(d.x), std::fabs(d.z));
        if (shorter > longer / 2) {
            const float rest = longer - shorter;
            longer = (longer * 75 + shorter * 106) / 128;
            shorter = rest;
        }
        const float away = longer + shorter * 15 / 64;
        const int down = static_cast<int>(std::floor(-sim_math::atan2(d.y, away) * kUnits));
        int turn = (static_cast<int>(std::floor(sim_math::atan2(-d.z, d.x) * kUnits)) - player.heading) & (kTurn - 1);
        if (turn > kTurn / 2) turn -= kTurn;
        want = {std::clamp(down, -kPitch, kPitch), std::clamp(turn, -kYaw, kYaw)};
    }
    lean_.pitch += std::clamp(want.pitch - lean_.pitch, -kRate, kRate);
    lean_.yaw += std::clamp(want.yaw - lean_.yaw, -kRate, kRate);
}

// Program (UpdateWalker 0x446e00): without a target it looks for the nearest one straight ahead (UpdateTargetLock
// 0x45a240), then lets go of what is no longer roughly ahead (DropLostTarget 0x45a2a0), then the button takes another
// one. So a step without a target follows a lost one. Walls do not count.
void Combat::aim(unsigned pressed, const Player& player) {
    const Vec3 ahead = forward_of(player);
    const auto distance = [&](const Body& b, float cone) {
        if (!b.stood) return kLockRange;
        const Vec3 d = *b.stood - Vec3{player.x, player.y, player.z};
        const float far = sim_math::hypot(d.x, d.z);
        return far < kLockRange && d.x * ahead.x + d.z * ahead.z >= cone * far ? far : kLockRange;
    };
    const auto nearest = [&](int but) {
        float best = kLockRange;
        int found = -1;
        for (int i = 0; i < static_cast<int>(bodies_.size()); ++i) {
            const Body& b = bodies_[i];
            if (i == but || !b.alive || b.vitals.team == team_ || (b.vitals.flags & kNoTarget)) continue;
            const float far = distance(b, kLockCone);
            if (far < best) {
                best = far;
                found = i;
            }
        }
        return found;
    };
    if (target_ < 0) target_ = nearest(-1);
    if (target_ >= 0) {
        const Body& b = bodies_[target_];
        if (!b.alive || (b.vitals.flags & kEndsLock) || distance(b, kKeepCone) >= kLockRange) target_ = -1;
    }
    if (!(pressed & kTarget)) return;
    if (const int other = nearest(target_); other >= 0) target_ = other;
}

void Combat::step(unsigned buttons, Player& player, World& world) {
    const unsigned pressed = buttons & ~last_;
    last_ = buttons;
    ++steps_;
    torn_from_ = player.model_middle();
    const bool able = player.state != State::Dead && !player.transforming;
    if (player.state != State::Dead) aim(pressed, player);
    if (arms_ && player.state != State::Dead) lean_to_target(player);
    for (int slot = 0; slot < kWeapons; ++slot) {
        Weapon& w = weapons_[slot];
        // A negative delay is credit: the rockets of a volley leave in steps that follow each other, and the reload
        // after the last one is that much shorter.
        if (w.wait > 0) w.wait = std::max(0, w.wait - kStepTicks);
        const bool powered = w.power > 0;
        const bool once = w.stats.flags & kOnce;
        const bool held = able && ((once ? pressed : buttons) & (kGun << slot));
        if (held && once && set_off()) continue;
        if (w.stats.type == kShieldType) hold_shield(w, held && (powered || w.ammo > 0));
        if (!held || w.wait > 0 || (!powered && w.ammo <= 0)) continue;
        if (w.stats.type == kShieldType && !shield_.on) continue;
        const WeaponStats& stats = w.used();
        fire(w, player, world);
        if (!player.unhurt) --(powered ? w.power : w.ammo);
        if (--w.burst <= 0) {
            w.burst = stats.burst;
            w.wait += stats.reload;
        } else {
            w.wait += stats.delay;
        }
        if (powered && w.power == 0) w.burst = w.stats.burst;
    }
    if (player.state != State::Dead) touch(player, world);
    if (owed_ + player.scorched > 0) wound(player, owed_ + player.scorched);
    owed_ = 0;
    sort();
    for (std::size_t i = 0; i < shots_.size();) {
        if (fly(shots_[i], player, world))
            ++i;
        else
            shots_.erase(shots_.begin() + i);
    }
    shots_.insert(shots_.end(), pieces_.begin(), pieces_.end());
    pieces_.clear();
    fade();
    shine(world);
    spread(player, world);
    burn(player, world);
    push_shield(player, world);
    push_domes(player, world);
    for (Body& b : bodies_) b.stood = b.at;
}

namespace {
bool right_arm_only(const Weapon& weapon) {
    const int type = weapon.used().type;
    return type == kElectric || type == kFlamethrower;
}

}  // namespace

Vec3 gun_point(const Player& player) {
    return Vec3{player.x, player.y + kMuzzleUp, player.z} + forward_of(player) * kMuzzleAhead;
}

Transform shot_place(const Shot& shot) {
    constexpr float kFullTurn = 2 * 3.14159265f;
    if (shot.gravity > 0) {  // shells, mines and grenades stay level; a mine that jumps up turns
        const float turned = shot.armed ? shot.ticks / 40.0f : sim_math::atan2(-shot.way.z, shot.way.x);
        return stand(shot.at, turned + kFullTurn / 4);
    }
    // The front of the model points where the shot flies.
    const Vec3 ahead = unit(shot.way);
    Vec3 side = unit(cross({0, 1, 0}, ahead)), up = cross(ahead, side);
    if (shot.stats.flags & kSpins) {
        const float a = shot.ticks * (kFullTurn * 64 / 4096);  // 64 of 4096 a tick
        const float s = sim_math::sin(a), c = sim_math::cos(a);
        const Vec3 turned = side * c + up * s;
        up = up * c - side * s;
        side = turned;
    }
    return {{{side.x, up.x, ahead.x}, {side.y, up.y, ahead.y}, {side.z, up.z, ahead.z}}, shot.at};
}

bool Combat::clear_shot(const Player& player, const World& world) const {
    const Body* locked = target();
    const auto clear = [&](int arm) {
        Vec3 at;
        return !world.blocked(at_arm(arm, player), locked->middle(), at);
    };
    return locked && (clear(0) || (!right_arm_only(weapons_[0]) && clear(1)));
}

// Program (0x4590d0, 0x4595e0): a shot leaves the right arm when what the weapon has left (boosted shots before
// ammunition) is even, else the left one. The electric gun and the flamethrower always take the right one.
int Combat::arm_of(const Weapon& weapon) {
    if (right_arm_only(weapon)) return 0;
    return (weapon.power > 0 ? weapon.power : weapon.ammo) & 1;
}

Vec3 Combat::at_arm(int arm, const Player& player) const {
    if (!arms_) return gun_point(player);
    const float from_north = (player.heading + kTurn / 4.0f) * (2 * 3.14159265f / kTurn);  // as models are turned
    return lean_point((*arms_)[arm], mount_, from_north, lean_);
}

void Combat::settle_arms() {
    for (int& ticks : kick_) ticks = std::max(0, ticks - kStepTicks);
}

std::array<float, 2> Combat::kick() const {
    const auto back = [](int t) { return t > kKickHome ? (kKickTicks - t) / 512.0f : t / 1024.0f; };
    return {back(kick_[0]), back(kick_[1])};
}

void Combat::fire(const Weapon& weapon, Player& player, World& world) {
    const WeaponStats& stats = weapon.used();
    const bool powered = weapon.power > 0;
    const Vec3 ahead = forward_of(player);
    const int arm = arm_of(weapon);
    const Vec3 from = at_arm(arm, player);
    if (&weapon == &weapons_[1]) kick_[arm] = kKickTicks;
    const Body* locked = target();
    // What these show at the gun is their own picture, not an effect that is played.
    const bool own =
        stats.type == kElectric || stats.type == kShieldType || stats.type == kFlamethrower || stats.type == kRingType;
    const EffectDef& light = powered ? weapon.powered_flame : weapon.flame;
    const int flash = stats.type == kBeamType ? light.chain : own ? 0 : stats.muzzle;
    events_.push_back({from, flash, 1, stats.sound, true});
    events_.back().way = locked ? locked->middle() - from : ahead;
    // Program (FireHitscanWeapon 0x4595e0): the flash is made on the arm that shoots, at point 0 of its model.
    if (stats.type == kMiniGun || stats.type == kLaser) events_.back().radius = arm_radius_;
    if (stats.type == kShieldType) return;
    if (stats.type == kFlamethrower) {
        burning_ = kBurnTicks;
        burns_ = stats;
        flame_ = light;
        return;
    }
    if (stats.type == kRingType) return spread(stats, light, from);
    if (stats.type == kBeamType) {
        if (light.speed <= 0) return;
        Ray ray;
        ray.at = from;
        ray.way = locked ? unit(locked->middle() - from) : ahead;
        ray.stats = stats;
        ray.look = light;
        while (!glow_at(light, ray.reach).over) ray.reach += kSeconds;
        rays_.push_back(ray);
        return;
    }
    if (hits_at_once(stats.type)) {
        const Vec3 end = locked ? locked->middle() : from + ahead * stats.range;
        Vec3 at;
        const bool stopped = world.blocked(from, end, at);
        if (!stopped) at = end;
        events_.push_back({at, stats.hit, 1});
        if (stats.type == kLaser) trace(from, at, powered);
        if (stats.type == kElectric) bolt(bolt_look(stats), from, at);
        if (stopped) return;
        // Only the locked target is hurt, or what stands around the end of the shot.
        if (stats.radius > 0) burst(end, stats, 0, player, world);
        if (locked && locked->alive && (stats.radius <= 0 || (locked->vitals.flags & kOnlyDirectDamage)))
            hurt(bodies_[target_], stats.damage, world, stats.kind);
        if (locked && stats.type == kElectric && powered) chain(end, stats, world);
        return;
    }
    Shot shot;
    shot.stats = stats;
    shot.at = shot.start = from;
    shot.id = ++shots_fired_;
    events_.back().shot = shot.id;  // the muzzle effect goes with the shot
    if (weapon.stats.flags & kOnce) remote_ = shot.id;
    shot.half = powered ? weapon.powered_half : weapon.half;
    shot.fuse = stats.fuse;
    if (stats.type == kMineType) {
        shot.gravity = kMineGravity;  // it is dropped where the gun is
    } else if (lobbed(stats.type) || stats.type == kGrenadeType) {
        shot.light = light;
        shot.gravity = stats.range;
        // Up to half as long again.
        if (stats.type == kGrenadeType) shot.fuse += (random() & 31) * stats.fuse / 64;
        Vec3 aim_at = locked ? locked->middle() : from + ahead * kLobAhead;
        World::Floor f;
        if (!locked && world.floor(aim_at.x, aim_at.z, from.y + 1, f)) aim_at.y = f.height;
        shot.way = lob(from, aim_at, stats.speed, stats.range);
    } else {
        shot.way = locked ? unit(locked->middle() - from) : ahead;
        shot.speed = stats.accel > 0 ? stats.speed / 8 : stats.speed;
        shot.target = target_;
    }
    events_.back().points = points_of(shot);
    // Program: the actors of a step are listed before they are updated (SendMessageToActiveActors 0x43a8c0), so a new
    // shot, whoever fired it, first flies in the next step and its muzzle effect starts at the gun.
    pieces_.push_back(shot);
}

// The shot's own model box at at, nothing for a model without one.
std::optional<World::Body> Combat::shot_box(const Shot& shot, const Vec3& at) const {
    const auto found = scene_->models.find(shot.stats.model);
    if (found == scene_->models.end() || found->second.bounds.empty()) return std::nullopt;
    const FrameBound& b = found->second.bounds[0];
    Transform place = shot_place(shot);
    place.t = at;
    return World::Body{place, apply(place, b.centre), b.centre, b.half, b.ground, b.half.y};
}

// Program: the same test as against an actor, at the end of the step. A shot without a model is a point.
bool Combat::meets_player(const Shot& shot, const Vec3& at, const Player& player) const {
    if (!shot.owner || player.state == State::Dead) return false;
    World::Body point;
    point.place.t = point.middle = at;
    return player.met_by(shot_box(shot, at).value_or(point));
}

std::vector<Struck> Combat::in_the_way(const Shot& shot, const Vec3& to, const World& world, float& first) {
    std::vector<Struck> struck;
    first = 2;
    const std::optional<World::Body> own = shot_box(shot, to);
    const auto test = [&](Body& b) {
        if (!b.alive || b.open) return;
        // Program: a shot meets an actor where their model boxes overlap at the end of a step, not where the way
        // between enters, and every actor it is in there takes the hit (TestCrossListPairs 0x4503d0).
        // The upright box is that of the actor as it was added: turned, it reaches further by up to half its
        // longer side, and the shot's own box comes on top.
        const float side = 1 + std::max(b.box.high.x - b.box.low.x, b.box.high.z - b.box.low.z) / 2;
        const Vec3 rim{side, 1, side};
        // The box of a gun of a carrier moves with it but does not turn: no rough test for those.
        std::optional<int> in;
        if (own && (b.part >= 0 || enters(shot.at, to, {b.box.low - rim, b.box.high + rim}) <= 1))
            in = world.in_solid(b.actor, *own, b.part, b.apart);
        const float t = !in ? enters(shot.at, to, b.box) : *in ? 1 : 2;
        if (t > 1 || t > first) return;
        if (t < first) struck.clear();
        first = t;
        for (const Struck& s : struck)
            if (s.body == &b) return;  // nearby() names some twice
        struck.push_back({&b, in && b.each_part ? *in : 1});
    };
    if (!shot.owner) {
        for (Body& b : bodies_) test(b);
        return struck;
    }
    // Never its owner, nor a copy of the same spawner. The team does not matter (program).
    const Vec3 middle = (shot.at + to) * 0.5f;
    nearby(middle, length(to - shot.at) / 2 + kStray, [&](const Body& b) {
        if ((shot.all || (b.vitals.flags & kHitByActors)) && (b.actor & 0xFFFF) != (shot.owner & 0xFFFF))
            test(bodies_[&b - bodies_.data()]);
    });
    return struck;
}

// Where a lobbed shell is at the end of the step.
Vec3 Combat::fall_on(Shot& shot) {
    const WeaponStats& stats = shot.stats;
    const bool rose = shot.way.y >= 0;
    shot.way.y -= stats.range * kSeconds;  // the range field is its gravity
    if (stats.type == kSplitType && rose && shot.way.y < 0) split(shot);
    return shot.at + shot.way * kSeconds;
}

// Where any other shot is at the end of the step.
Vec3 Combat::fly_on(Shot& shot, const Player& player, const World& world) {
    const WeaponStats& stats = shot.stats;
    shot.speed = std::min(stats.speed, shot.speed + stats.accel * kSeconds);
    float travel = shot.speed * kSeconds;
    // Program: a shot that homes on a hidden walker loses it for good once it is this near.
    if (shot.target == kAtPlayer && player.stealth > 0 && length(player.model_middle() - shot.at) < kLosesHidden)
        shot.target = -1;
    const bool at_player = shot.target == kAtPlayer && player.state != State::Dead;
    if (at_player || (shot.target >= 0 && bodies_[shot.target].alive)) {
        // Follows its target: a quarter of the way towards it each step, straight once it is that close.
        const Vec3 to = (at_player ? player.model_middle() : bodies_[shot.target].middle()) - shot.at;
        if (shot.rising) {
            shot.way = unit(shot.way * 3 + unit(unit(to) + Vec3{0, kClimb, 0}));
        } else if (length(to) <= travel) {
            travel = length(to);
            shot.way = unit(to);
        } else {
            shot.way = unit(shot.way * 3 + unit(to));
        }
    }
    Vec3 next = shot.at + shot.way * travel;
    if (stats.type == kDroneType) keep_up(shot, next, world);
    return next;
}

// false when the shot has ended.
bool Combat::fly(Shot& shot, Player& player, World& world) {
    const WeaponStats& stats = shot.stats;
    shot.ticks += kStepTicks;
    if (stats.type == kGrenadeType || (stats.type == kMineType && !shot.owner)) return roll(shot, player, world);
    if (shot.over) {
        explode(shot, player, world);
        return false;
    }
    const Vec3 next = lobbed(stats.type) ? fall_on(shot) : fly_on(shot, player, world);
    Vec3 wall;
    // Program: a lobbed shell tests the whole way against the ground, any other shot only where its step ends, and one
    // that is under it there ends half way.
    bool stopped = world.blocked(shot.at, next, wall, lobbed(stats.type));
    if (!stopped && !lobbed(stats.type) && world.under_ground(next)) {
        stopped = true;
        wall = (shot.at + next) * 0.5f;
    }
    const Vec3 end = stopped ? wall : next;
    float first = 2;
    std::vector<Struck> struck = in_the_way(shot, end, world, first);
    // An actor met where the step ends is as near as the player: the player goes first.
    const bool on_player = first >= 1 && meets_player(shot, end, player);
    if (on_player) {
        first = 1;
        struck.clear();
    }
    const bool met = !struck.empty();
    shot.at = met || on_player ? shot.at + (end - shot.at) * first : end;
    const bool spent = !lobbed(stats.type) && length(shot.at - shot.start) >= stats.range;
    if (met && stats.type == kDroneType) return bite(shot, struck, player, world);
    if (!met && !on_player && !stopped && !spent && shot.ticks < kShotTicks) return true;
    if (lobbed(stats.type)) {
        explode(shot, player, world);
        return false;
    }
    show_hit(shot);
    strike_home(shot, struck, on_player, player, world);
    return false;
}

// The damage of a shot that has ended: struck are those it met, on_player whether the player was in its way first.
void Combat::strike_home(const Shot& shot, const std::vector<Struck>& struck, bool on_player, Player& player,
                         World& world) {
    const WeaponStats& stats = shot.stats;
    const bool met = !struck.empty();
    const auto hit = [&] {
        for (const Struck& s : struck)
            if (s.body->alive) hurt(*s.body, stats.damage * s.times, world, kStruck, shot.owner);
    };
    if ((shot.owner ? met : stats.type == kHoming) && stats.radius > 0) {
        // Whom it strikes takes the whole damage and then its share of the splash, which wears off along the way.
        WeaponStats splash = stats;
        if (stats.flags & kWearsOff)
            splash.damage -=
                static_cast<int>(stats.damage * std::min(length(shot.at - shot.start) / stats.range, 1.0f));
        hit();
        burst(shot.at, splash, shot.owner, player, world);
    } else if (stats.radius > 0) {
        burst(shot.at, stats, shot.owner, player, world);
    } else if (met) {
        hit();
    } else if (on_player) {
        wound(player, stats.damage, shot.owner);
    }
}

// Damage that falls off to nothing at the radius, for everybody whoever shot. Only the player's tears foot soldiers.
void Combat::burst(const Vec3& at, const WeaponStats& stats, std::uint32_t owner, Player& player, World& world) {
    const auto share = [&](const Vec3& to) {
        const float far = around(to, at);
        return far < stats.radius ? static_cast<int>(stats.damage * (stats.radius - far) / stats.radius) : 0;
    };
    for (Body& b : bodies_)
        if (b.alive && !(b.vitals.flags & kNoSplashDamage))
            if (const int damage = share(b.centre())) hurt(b, damage, world, owner ? 0 : kBlast, owner);
    wound(player, share({player.x, player.y, player.z}), owner);
}

// What happens to an actor, for its damage table.
void Combat::report(const Body& body, int column) {
    constexpr std::uint32_t kOneEffect = 0x40000;  // the number is that of an effect, not of a table
    const bool one = (body.vitals.flags & kOneEffect) != 0;
    const int number = body.vitals.effects;
    events_.push_back({body.centre(), one ? number : 0, 0, 0, false, one ? 0 : number, column});
    events_.back().kinds = body.kinds;
    events_.back().actor = body.actor;
    events_.back().half = (body.box.high.y - body.box.low.y) / 2;
    events_.back().radius = body.radius;
    if (body.part < 0) events_.back().drops = kCarried | body.actor;
}

void Combat::hurt(Body& body, int damage, World& world, int kind, std::uint32_t by) {
    if (body.vitals.flags & kNoDirectDamage) return;
    body.struck_by = by;
    body.vitals.hit_points -= damage;
    constexpr int kKept = 0x1e;  // of the kind, a bit for each group of the damage table but the first
    if (kind == kRunOver || kind == kStruck)
        body.kinds = 0;
    else if (kind != kBlast)
        body.kinds |= kind & kKept;
    hits_.push_back({body.actor, body.vitals.hit_points < 0 && body.part < 0, by});
    if (body.vitals.hit_points >= 0) {  // destroyed below zero, not at it
        // Smoke and fire once each, as the hit points fall below 3/4, 1/2 and 1/4.
        const int points = body.vitals.hit_points;
        const int column = points <= body.full / 4      ? 3
                           : points < body.full / 2     ? 2
                           : points < body.full * 3 / 4 ? 1
                                                        : 0;
        if (column > body.column) {
            body.column = column;
            report(body, column);
            // It goes along with the actor. ponytail: that of a gun of a carrier stays where it was struck.
            if (body.part < 0) events_.back().shot = kCarried | body.actor;
        }
        return;
    }
    body.alive = false;
    if (body.part >= 0) {
        report(body, 0);
        lost_.push_back({body.actor, body.part});
        return;
    }
    each_of(body.actor, [](Body& part) { part.alive = false; });
    world.remove(body.actor);
    // Program: four times its hit points below zero is too much to fall over, if only bullets did it.
    const bool torn =
        body.tears && (kind == kBlast || kind == kRunOver || (!body.kinds && body.vitals.hit_points <= -4 * body.full));
    if (body.crashes) {
        crashes_ = crashes_ * 1103515245u + 12345u;
        if (static_cast<int>(crashes_ >> 16 & 15) < body.crashes) {  // nothing shows before it hits the ground
            body.falling = true;
            falling_.push_back(body.actor);
            return;
        }
    }
    body.falling = body.falls && !torn;
    const int column = torn ? kTorn : !body.falling ? 0 : body.tears && body.kinds == kShock ? kShocked : kFalls;
    report(body, column);
    // Program (CheckActorDeath 0x41ba80): only a touch or a blast of the player throws the pieces, away from him.
    // Assumption: a blast from the middle of the legs, only touches are measured.
    if (torn && (kind == kBlast || kind == kRunOver)) events_.back().away = unit(body.middle() - torn_from_);
    (body.falling ? falling_ : destroyed_).push_back(body.actor);
}

void Combat::lies(std::uint32_t actor) {
    each_of(actor, [&](Body& b) {
        if (!b.falling) return;
        b.falling = false;
        report(b, 0);
        destroyed_.push_back(actor);
    });
}

}  // namespace fcop

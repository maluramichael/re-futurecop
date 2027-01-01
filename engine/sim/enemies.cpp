#include "sim/enemies.h"

#include <algorithm>
#include <cmath>

#include "core/sim_math.h"
#include "sim/combat_math.h"
#include "sim/enemies_parts.h"

namespace fcop {

using namespace enemies_parts;

namespace {

// Flags of a gun block.
constexpr int kSpinningShots = 0x2000;  // the shots turn around the way they fly
constexpr int kOff = 0x100;             // until a script turns it on
constexpr int kLevel = 0x100;           // path flag: the body does not tilt (program 0x424bc0)
constexpr int kGroundTilt = 0x200;      // without kLevel, follows the normal of the terrain
constexpr int kWeakens = 0x1000;        // the splash of its shots gets weaker with the way flown
constexpr int kStraight = 7;            // of a shot that flies the way the gun faces, whatever it aims at

constexpr int kHideOrShow = 85, kPace = 86;                      // the messages of a script to class 27
constexpr int kGo = 19, kSpeed = 22, kWeapon = 38, kStill = 45;  // and to the others
constexpr float kUnknownTurn = 1.4f;  // vermutet: radians per second where the data gives no turn speed

constexpr float kInstant = 1000;
// Of the path flags, field 32.
constexpr int kCrawlsInTurns = 2, kNeverBrakes = 8, kTurnsBackAtOnce = 0x400, kSharp = 0x800, kKeepsHeading = 0x1000,
              kLeaves = 0x8000;

// The classes that are an enemy, a vehicle or a walker.
constexpr int kProp = 11, kForceField = 31;  // force_field.cpp pushes, this only moves it

bool acts(int kind) {
    for (const int k : {5, 6, 8, 9, 20, 26, 27, 28, 30, kNeutralClass, kOpponentClass})
        if (k == kind) return true;
    return false;
}

bool follows_path(int kind) {
    return kind == 5 || kind == 20 || kind == 26 || kind == 28 || kind == kForceField;
}

Extent extent(const Scene& scene, std::uint32_t model) {
    const auto found = scene.models.find(model);
    if (found == scene.models.end() || found->second.bounds.empty()) return {};
    const FrameBound& b = found->second.bounds[0];
    return {b.centre, b.radius, b.half.y};
}

// Its path block, the class fields from at.
void take_path(Enemy& e, const Scene& scene, const Actor& a, std::size_t at) {
    for (const ActorSlot& slot : a.slots) {
        if (slot.type != "Cnet") continue;
        const auto found = scene.paths.find(slot.number);
        if (found == scene.paths.end() || found->second.empty()) continue;
        // Fields from at: 0 path flags (1 may turn back, 0x10 follows the ground), 2 speed, 4 height over the
        // nodes, 6 the part of its speed it keeps in a turn (4096 all of it), 8 and 10 how fast it gets faster and
        // slower.
        const std::vector<PathNode>& net = found->second;
        const Vec3 here{a.east, 0, -a.south};
        int nearest = 0;
        for (int i = 1; i < static_cast<int>(net.size()); ++i)
            if (flat(net[i].at, here) < flat(net[nearest].at, here)) nearest = i;
        e.path = &net;
        e.from = nearest;
        for (const int link : net[nearest].link)
            if (link >= 0 && e.to < 0 && !net[link].blocked) e.to = link;
        e.stopped = (a.i16(at) & 0x40) != 0;
        e.cruise = e.wanted = path_speed(a.i16(at + 2));
        e.in_turns = a.i16(at + 6) / 4096.0f;
        if (a.kind == 26) e.soldier_bits = a.u8(59);
        e.gain = path_change(a.i16(at + 8));
        e.loss = path_change(a.i16(at + 10));
        e.never_brakes = a.i16(at) & kNeverBrakes;
        e.level = a.i16(at) & kLevel;
        e.tilts_to_ground = !e.level && (a.i16(at) & kGroundTilt);
        e.sharp = a.i16(at) & kSharp;
        e.crawls_in_turns = a.i16(at) & kCrawlsInTurns;
        e.turns_back_at_once = a.i16(at) & kTurnsBackAtOnce;
        e.keeps_heading = a.i16(at) & kKeepsHeading;
        e.leaves = (a.i16(at) & kLeaves) != 0;
        e.height = a.i16(at + 4) * 16 / 8192.0f;
        e.may_return = a.i16(at) & 1;
        e.follow_ground = (a.i16(at) & 0x10) || a.kind == 26;
        e.seek = {a.u8(at + 18) & 0xF, a.i16(at + 12), a.i16(at + 16), a.i16(at + 14) * 16 / 8192.0f};
        e.starting = e.to >= 0;
        break;
    }
}

}  // namespace

bool Enemy::sees() const {
    return std::any_of(weapons.begin(), weapons.end(), [](const EnemyWeapon& w) { return w.seen; });
}

// Program (SetActorMode 0x41b4e0, UpdateClass26 0x41ad90): below five hit points a foot soldier no longer stands still
// to shoot but walks on, unless its record says otherwise (soldiers of spawner 612 in M2C, recorded).
// ponytail: whoever is hurt also runs from who did it, and to a node to hide at where the net has one.
bool Enemy::stands_to_shoot(int hit_points) const {
    return kind == 26 && sees() && (hit_points > 4 || (soldier_bits & 2));
}

bool Enemy::sees_player() const {
    return std::any_of(weapons.begin(), weapons.end(), [](const EnemyWeapon& w) { return w.seen && !w.target; });
}

Enemies::Enemies(Scene& scene) {
    for (const Actor& a : scene.actors) {
        int id = 0;
        WeaponStats stats;
        if (weapon_def(a, id, stats)) weapons_.emplace(id, stats);
        if (a.kind == kPlayerClass && player_ < 0) {
            team_ = vitals(a).team;
            player_ = static_cast<int>(a.number);
            player_group_ = a.u8(9);
            player_rank_ = std::min<int>(a.u8(11), 15);
            player_blocks_ = (vitals(a).flags & kObstacle) != 0;
            if (!a.slots.empty() && a.slots[0].type == "Cobj")
                player_extent_ = extent(scene, static_cast<std::uint32_t>(a.slots[0].number));
        }
    }
    for (const Actor& a : scene.actors) {
        // Spawners also put up props, the statues of the La Brea temple, and the force field that is the catapult of
        // mission 7.
        if (!acts(a.kind) && !(a.spawner && (a.kind == kProp || a.kind == kForceField))) {
            if (!(vitals(a).flags & kObstacle)) continue;
            for (const Instance& i : scene.instances)
                if (i.actor == a.number) others_.emplace(a.number, extent(scene, i.model));
            continue;
        }
        std::vector<Instance> parts;
        for (const Instance& i : a.disabled ? scene.waiting : scene.instances)
            if (i.actor == a.number) parts.push_back(i);
        if (parts.empty()) continue;
        if (a.spawner) {
            Spawner s{a, parts};
            for (const Instance& i : parts) enclose(s.box, scene.models.at(i.model), i.place);
            s.wait = first_wait(a);
            s.off = a.disabled;
            spawners_.push_back(std::move(s));
            auto& all = scene.instances;
            all.erase(std::remove_if(all.begin(), all.end(), [&](const Instance& i) { return i.actor == a.number; }),
                      all.end());
            continue;
        }
        enemies_.push_back(make(scene, a, parts));
        enemies_.back().deck = World::is_deck(a);
        const PopUp& p = enemies_.back().popup;
        for (Instance& i : scene.instances) {
            if (i.actor != a.number) continue;
            i.place.t = plus(i.place.t, p.lift);
            if (p.on) show(scene, i, p, 0);
            i.home = i.place;
            i.moves = moves(enemies_.back(), a, i);
            mount_guns(enemies_.back(), scene, i, parts.back().model);
            if (i.model == parts.front().model) enemies_.back().hull = i;
            if (enemies_.back().lead.on) enemies_.back().lead.parts.push_back(i);
        }
    }
}

int Enemies::moves(const Enemy& e, const Actor& a, const Instance& i) {
    // Of a turret with a base and of a carrier with mounted guns only the gun turns with the aim.
    const bool gun_on_top =
        (a.kind == 8 || a.kind == kNeutralClass) && !a.slots.empty() && i.model == a.slots[0].number;
    const bool mounted = (a.kind == 20 || a.kind == 28) && i.mount >= 0;
    const bool whole = a.kind == 6 || a.kind == 30 || a.kind == 27;
    if (e.spins || (e.turn > 0 && !e.weapons.empty() && (gun_on_top || mounted || whole))) return 2;
    return e.path || e.flight.on || e.popup.travel > 0 ? 1 : 0;
}

namespace {

// Fields: 52 and 53 the teams of its sides, 54 and 55 their radar bytes, 56 and 57 the step of the texture, 58 how near
// one has to come, to which the program adds two cells.
void read_neutral(Enemy& e, const Actor& a) {
    Neutral& n = e.neutral;
    n.on = true;
    for (std::size_t side = 0; side < 2; ++side) {
        n.team[side] = a.u8(52 + side);
        n.radar[side] = a.u8(54 + side);
    }
    n.shift_u = a.u8(56);
    n.shift_v = a.u8(57);
    n.reach = (a.i16(58) + 1024) / 512.0f;
}

// How fast it turns, and whether its guns tilt. After the guns are made.
void read_turn(Enemy& e, const Actor& a) {
    if (a.kind == 6 || a.kind == 8 || a.kind == 30 || a.kind == kNeutralClass) {
        // Field 40 is the turn speed (4096 the full turn, per tick after the program's two shifts), 0 cannot turn.
        e.turn = ((a.i16(40) * 16 / 218) >> 4) * 300 * 2 * kPi / 4096;
        e.limited = a.i16(44) & 0x20;
        // Program (InitTurretActor 0x41bf90, UpdateTurretActor 0x41c3e0): flag 2 tilts a gun that follows its weapon
        // (1) or somebody it looked for itself.
        const bool tilts = (a.i16(44) & 2) && ((a.i16(44) & 1) || ((a.i16(44) & 4) && a.u8(33) != 0));
        for (EnemyWeapon& w : e.weapons) w.tilts = tilts;
        // It neither follows its weapon (1) nor looks for somebody to turn to (byte 33).
        e.spins = a.kind != 8 && a.kind != kNeutralClass && e.turn != 0 && (a.i16(44) & 5) == 4 && a.u8(33) == 0;
    } else if (a.kind == 27) {
        e.turn = (a.i16(32) & (kTurnsToPlayer | kSpins)) ? kPopUpTurn : 0;
    } else if (a.kind == 5 || a.kind == 26) {
        e.turn = kInstant;
    } else {
        e.turn = kUnknownTurn;
    }
}

}  // namespace

void Enemies::add_gun(Enemy& e, const Actor& a, std::size_t offset, int part) const {
    EnemyWeapon w;
    w.part = part;
    w.block = gun_block(a, offset);
    const auto found = weapons_.find(w.block.weapon);
    if (w.block.weapon < 0 || found == weapons_.end()) return;
    // Without a kind of target it names the player, or an actor to burn towards. The post of an electric fence
    // names the other post. ponytail: in the program a gun without one shoots straight ahead, only the opponent's
    // further guns are like that.
    const bool fence = w.block.target_type == 2 && found->second.type == kBolt;
    // Program: a gun with look mode 0 fires without looking for a target, and type 7 along the way it faces
    // (0x44d960): the posts around the castle switches of mission 6, which name an actor that is not there.
    w.ahead =
        w.block.mode == 0 && w.block.target_type == 0 && w.block.target != player_ && found->second.type == kStraight;
    if (fence || (!w.ahead && w.block.target_type == 0 && w.block.target != player_)) {
        if (!fence && found->second.type != combat_math::kFlamethrower) return;
        w.at_actor = w.block.target;
    }
    w.off = (w.block.flags & kOff) != 0;
    w.stats = found->second;
    if (w.block.flags & kSpinningShots) w.stats.flags |= combat_math::kSpins;
    if (w.block.flags & kWeakens) w.stats.flags |= combat_math::kWearsOff;
    w.burst = w.stats.burst;
    w.timer = w.stats.delay;
    // Program (InitTurretPart 0x425530, UpdatePathTurret 0x4258d0): flag 0x10 of a mounted gun's byte.
    w.tilts = (a.kind == 20 || a.kind == 28) && (a.u8(56 + std::max(part, 0)) & 0x10);
    e.weapons.push_back(w);
}

void Enemies::arm(Enemy& e, const Actor& a) const {
    if (a.kind == 28) {
        // Guns on the slots 3 to 6, one block each; flag 4 of the gun's byte takes the weapon away.
        for (std::size_t i = 0; i < 4; ++i)
            if (3 + i < a.slots.size() && a.slots[3 + i].type == "Cobj" && !(a.u8(56 + i) & 4))
                add_gun(e, a, i ? 48 + 16 * i : 16, static_cast<int>(i));
        return;
    }
    add_gun(e, a, 16);
    // Sky Captain has two more guns, fields 68 and 84.
    if (a.kind == kOpponentClass) {
        add_gun(e, a, 68);
        add_gun(e, a, 84);
    }
}

Enemy Enemies::make(const Scene& scene, const Actor& a, const std::vector<Instance>& parts) {
    Enemy e;
    e.actor = a.number;
    e.kind = a.kind;
    e.gun_locked = turret(e) || locked_by_gun(a);
    e.extent = extent(scene, parts.front().model);
    // The gun stands last: its heading is where a turret looks.
    const Transform& place = parts.back().place;
    e.at = e.start = parts.front().place.t;
    e.heading = e.heading0 = e.aim = e.aim0 = sim_math::atan2(place.m[0][2], place.m[2][2]);

    if (a.kind == 27) {
        e.popup = pop_up(a, scene.models.at(parts.front().model), e.at);
        if (e.popup.on) e.at = e.start = e.popup.hidden;
    }

    if (a.kind == kProp) return e;  // it has neither weapon nor path
    if (a.kind == kForceField) {
        // No weapons; its path block starts at field 16 (program: InitForceField).
        take_path(e, scene, a, 16);
        return e;
    }
    arm(e, a);

    if (a.kind == 6)
        for (int k = 0; k < 2; ++k) {
            const Vec3 top = apply(place, top_of(scene.models.at(parts.back().model), k, 0));
            e.mounts[k] = {top.x - e.at.x, top.y - e.at.y, top.z - e.at.z};
        }
    if (a.kind == kNeutralClass) read_neutral(e, a);
    read_turn(e, a);
    if (a.kind == kAircraftClass || a.kind == kOpponentClass) take_off(e, a);
    e.lead.on = a.kind == kOpponentClass && e.flight.on;

    if (follows_path(a.kind)) take_path(e, scene, a, 32);
    if (e.path && (a.kind == 5 || a.kind == 20 || a.kind == 28)) {
        e.hull = parts.front();
        const auto& m = e.hull.place.m;
        e.up = {m[0][1], m[1][1], m[2][1]};
    }
    return e;
}

const Enemy* Enemies::find(std::uint32_t actor) const {
    for (const Enemy& e : enemies_)
        if (e.actor == actor) return &e;
    return nullptr;
}

void Enemies::drop_lost_parts(Scene& scene, Combat& combat, World& world) {
    for (const auto& [owner, mount] : combat.take_lost()) {
        const auto lost = [actor = owner, part = mount](const Instance& i) {
            return i.actor == actor && i.mount == part;
        };
        scene.instances.erase(std::remove_if(scene.instances.begin(), scene.instances.end(), lost),
                              scene.instances.end());
        world.remove_part(owner, mount);
        for (Enemy& e : enemies_)
            if (e.actor == owner)
                e.weapons.erase(std::remove_if(e.weapons.begin(), e.weapons.end(),
                                               [part = mount](const EnemyWeapon& w) { return w.part == part; }),
                                e.weapons.end());
    }
}

void Enemies::step(Scene& scene, Combat& combat, Player& player, World& world, const SpawnScript& script) {
    ticks_ += kStepTicks;
    run_spawners(scene, combat, world, script);
    combat.sort();
    drop_lost_parts(scene, combat, world);
    for (const std::uint32_t actor : combat.take_falling())
        for (Enemy& e : enemies_)
            if (e.actor == actor) fall(e, combat.body(actor)->kinds == combat_math::kShock, scene);
    for (Enemy& e : enemies_) {
        const Body* body = combat.body(e.actor);
        if (body && body->falling && e.flight.on) {
            if (crash(e, combat, world)) combat.lies(e.actor);
            continue;
        }
        if (body && body->falling) {
            e.fallen += kStepTicks;
            if (e.fallen <= e.fall.ticks) continue;
            // Without a rest its model goes here, before anybody could leave one.
            auto& all = scene.instances;
            if (!e.fall.rest)
                all.erase(std::remove_if(all.begin(), all.end(), [&](const Instance& i) { return i.actor == e.actor; }),
                          all.end());
            combat.lies(e.actor);
        }
        if (!body || !body->alive) continue;
        if (e.starting) {
            e.to = way_on(e, combat, player);
            e.starting = false;
            if (e.to >= 0) e.heading = e.first_heading = towards((*e.path)[e.from].at, (*e.path)[e.to].at);
        }
        const Vec3 before = e.at;
        const float headed = e.heading;
        const Vec3 up = e.up;
        const float nose = e.nose;
        // The original never brakes for the walker: it drives on into it (docs/kampf.md).
        move(e, combat, player, world);
        if (e.popup.on) peek(e, scene, combat, player, world);
        if (e.flight.on) fly(e, combat, player, world);
        const Vec3 by{e.at.x - before.x, e.at.y - before.y, e.at.z - before.z};
        combat.move(e.actor, by);
        const float turned = std::remainder(e.heading - headed, 6.2831853f);
        if (e.deck && (by.x != 0 || by.y != 0 || by.z != 0 || turned != 0 || nose != e.nose || up.x != e.up.x ||
                       up.z != e.up.z)) {
            world.deck(e.actor, scene.models.at(e.hull.model), place_of(e, e.hull));
            if (player.on == e.actor && player.state != State::Air) player.ride(before, e.at, turned);
        }
        if (e.popup.on && (e.popup.flags & kShielded)) combat.shield(e.actor, e.popup.state == Hide::Down);
        if (e.spins && !e.halted &&
            std::all_of(e.weapons.begin(), e.weapons.end(), [](const EnemyWeapon& w) { return w.off; })) {
            e.aim = e.heading = wrap(e.aim + e.turn * kSeconds);
            continue;
        }
        // An aircraft shoots only while it is after its target, Sky Captain always.
        if (e.weapons.empty() || (e.flight.on && !e.lead.on && e.flight.state != 0)) continue;
        flare(e, combat, player, world);
        shoot(e, combat, player, world);
    }
    brake(combat, player);
    set_middles(scene, combat);
    place_solids(scene, world);
}

// Program: an actor is locked and aimed at by the middle of its model box as it stands (actor+0x5c). The gun of a
// turret is an actor of its own, and it is the one that counts, also on a path turret whose gun can be locked on.
void Enemies::set_middles(const Scene& scene, Combat& combat) const {
    for (const Enemy& e : enemies_) {
        if (e.gun_locked) {
            if (e.weapons.empty()) continue;
            const EnemyWeapon& gun = e.weapons.front();
            combat.set_middle(e.actor, gun_middle(e, gun, combat), gun.model ? place_of(e, gun.gun).t : e.at);
            continue;
        }
        const auto hull = scene.models.find(e.hull.model);  // some actors have no model
        if (hull != scene.models.end() && !hull->second.bounds.empty())
            combat.set_middle(e.actor, apply(place_of(e, e.hull), hull->second.bounds[0].centre), e.at);
    }
}

// Program: every body is tested with its actor's matrix and the boxes of the frame it shows.
void Enemies::place_solids(const Scene& scene, World& world) const {
    std::map<std::uint32_t, const Enemy*> by_actor;
    for (const Enemy& e : enemies_) by_actor.emplace(e.actor, &e);
    for (const Instance& i : scene.instances) {
        const auto found = by_actor.find(i.actor);
        if (found == by_actor.end()) continue;
        const Model& model = scene.models.at(i.model);
        if (!i.moves && model.frames <= 1) continue;
        world.put(i.actor, i.model, i.mount, model, i.moves ? place_of(*found->second, i) : i.place,
                  shown_frame(i, model, ticks_ / 300.0f));
    }
}

static bool order_pop_up(PopUp& p, int message, int value) {
    if (!p.on) return false;
    if (message == kPace)
        p.pace = value;
    else if (!value && (p.state == Hide::Rising || p.state == Hide::Up))
        p.enter(Hide::Ducking, kMoving);
    else if (value && (p.state == Hide::Down || p.state == Hide::Ducking))
        p.enter(Hide::Rising, kMoving);
    return true;
}

bool Enemies::order(std::uint32_t actor, int message, int value) {
    for (Enemy& e : enemies_) {
        if (e.actor != actor) continue;
        if (message == 30) {
            for (EnemyWeapon& w : e.weapons) w.off = value == 0;
            return !e.weapons.empty();
        }
        if (message == kStill) {
            if (e.kind != 6 && e.kind != 8 && e.kind != 30) return false;
            e.halted = value == 0;
            return true;
        }
        if (message > 30 && message <= 35) {
            // By class, actor number, group, team and mask of teams, numbered like the kinds of target of a gun block.
            for (EnemyWeapon& w : e.weapons) {
                w.block.target_type = message - 30;
                w.block.target = value;
                w.at_actor = -1;
                w.seen = false;
            }
            return !e.weapons.empty();
        }
        if (message == kWeapon) {
            const auto found = weapons_.find(value);
            if (found == weapons_.end()) return false;
            for (EnemyWeapon& w : e.weapons) {
                w.block.weapon = value;
                w.stats = found->second;
                w.burst = std::min(w.burst, w.stats.burst);
            }
            return !e.weapons.empty();
        }
        if (message == kPace || message == kHideOrShow) return order_pop_up(e.popup, message, value);
        if (!e.path) return false;
        // Program (ApplyPathCommands 0x440120): it heads for the new speed only when the next turn or brake ends.
        if (message == kSpeed) {
            e.cruise = ((value * 0x2900 / 300) >> 4) * 300 / 8192.0f;
            return true;
        }
        // Program (ApplyPathCommands 0x440120): the message replaces mode and value of the path record, range and
        // chance stay. The way it has already chosen stays too.
        if (message != kGo) {
            e.seek.mode = message - 1;
            e.seek.value = value;
            return true;
        }
        e.stopped = value == 0;
        if (!e.stopped) e.wanted = e.pace();
        if (!e.stopped && e.to < 0) e.starting = true;
        return true;
    }
    return false;
}

void Enemies::pose(Scene& scene) const {
    std::map<std::uint32_t, const Enemy*> by_actor;
    for (const Enemy& e : enemies_) by_actor.emplace(e.actor, &e);
    for (Instance& i : scene.instances) {
        if (!i.moves) continue;
        const auto found = by_actor.find(i.actor);
        if (found == by_actor.end()) continue;
        i.place = place_of(*found->second, i);
    }
}

namespace {

Transform pitched(float pitch) {
    Transform tip;
    tip.m[1][1] = tip.m[2][2] = sim_math::cos(pitch);
    tip.m[1][2] = sim_math::sin(pitch);
    tip.m[2][1] = -tip.m[1][2];
    return tip;
}

Transform path_body(const Enemy& e) {
    if (e.path && (e.kind == 5 || e.kind == 20 || e.kind == 28)) {
        // The hull's load pose may already lean with the terrain. Replace that orientation about the hull origin.
        Transform from_home;
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col) from_home.m[row][col] = e.hull.place.m[col][row];
        Transform body = combine(stand({}, e.heading), pitched(e.nose));
        if (e.tilts_to_ground) {
            using namespace combat_math;
            const Vec3 ahead{sim_math::sin(e.heading), 0, sim_math::cos(e.heading)};
            const Vec3 right = unit(cross(e.up, ahead)), forward = cross(right, e.up);
            body = {{{right.x, e.up.x, forward.x}, {right.y, e.up.y, forward.y}, {right.z, e.up.z, forward.z}}};
        }
        return combine(body, from_home);
    }
    if (e.flight.crashes) {
        using namespace combat_math;
        const Vec3 ahead = unit(e.flight.way), right = unit(cross(e.up, ahead));
        const Transform body{{{right.x, e.up.x, ahead.x}, {right.y, e.up.y, ahead.y}, {right.z, e.up.z, ahead.z}}};
        return combine(body, stand({}, -e.heading0));
    }
    return stand({}, e.heading - e.heading0);
}

}  // namespace

Transform Enemies::place_of(const Enemy& e, const Instance& i) {
    const Transform body = path_body(e);
    const Vec3 arm = apply(body, {i.home.t.x - e.start.x, i.home.t.y - e.start.y, i.home.t.z - e.start.z});
    // Program (UpdateTurretActor 0x41c3e0, UpdatePathTurret 0x4258d0): a gun that tilts turns as a whole about its
    // origin, the shot leaves it as it stands.
    float pitch = 0;
    for (const EnemyWeapon& w : e.weapons)
        if (i.moves == 2 && (w.part < 0 || w.part == i.mount)) pitch = w.pitch;
    Transform out = combine(i.moves == 2 ? stand({}, e.aim - e.aim0) : body, combine(i.home, pitched(pitch)));
    out.t = {e.at.x + arm.x, e.at.y + arm.y, e.at.z + arm.z};
    return out;
}

}  // namespace fcop

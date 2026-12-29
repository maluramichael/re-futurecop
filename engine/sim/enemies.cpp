#include "sim/enemies.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "sim/combat_math.h"
#include "sim/sim_math.h"

namespace fcop {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kSeconds = kStepTicks / 300.0f;
constexpr int kPlayerClass = 1, kTankClass = 5, kAircraftClass = 9, kNeutralClass = 36, kOpponentClass = 37;

// Flags of a gun block.
constexpr int kNarrowAhead = 0x800;     // fires only almost straight ahead, the flags 1 to 4 then count nothing
constexpr int kSpinningShots = 0x2000;  // the shots turn around the way they fly
constexpr int kOff = 0x100;             // until a script turns it on
constexpr int kByRank = 0x40;           // the most important target first, then the nearest
constexpr int kHitsAll = 0x200;         // its shots hit everybody on their way
constexpr int kLevel = 0x100;           // path flag: the body does not tilt (program 0x424bc0)
constexpr int kWeakens = 0x1000;        // the splash of its shots gets weaker with the way flown
constexpr int kLooksAgain = 0x4000;     // before each shot, though it has a target
constexpr int kInTurn = 0x20;           // the shots leave the two mounts of the model in turn
constexpr int kBolt = 11;               // weapon type of the electric fences
constexpr int kStraight = 7;            // of a shot that flies the way the gun faces, whatever it aims at
constexpr float kFenceSeen = 24;        // cells from the player: the beams of fences farther away are left out

// Class 27 turns 8 of 4096 a tick (program). Its field 32: 1 changes only when a script says so, 2 takes no hit while
// hidden, 4 turns to the player, 8 is placed where it comes out to, 0x10 turns around while out, 0x20 waits exactly
// its two times, else up to half as long again, 0x40 sounds while it moves, 0x80 leaves only at the end of the hidden
// animation.
constexpr float kPopUpTurn = 8 * 300 * 2 * kPi / 4096;
constexpr int kForScript = 1, kShielded = 2, kTurnsToPlayer = 4, kPlacedOut = 8, kSpins = 0x10, kExactWaits = 0x20,
              kSoundsMoving = 0x40, kAfterAnimation = 0x80;
constexpr int kHideOrShow = 85, kPace = 86;            // the messages of a script to class 27
constexpr int kSpeed = 22, kWeapon = 38, kStill = 45;  // and to the others
constexpr int kMoving = 18000;                         // at most this long on the way out or back (program)
// What the animation reports: its end, and the markers of its frames.
constexpr unsigned kEnded = 1, kMayShoot = 2, kShotNow = 4;

constexpr float kUnknownTurn = 1.4f;  // vermutet: radians per second where the data gives no turn speed

constexpr float kInstant = 1000;

// What drives brakes for the nearest actor with this flag (recorded in the original, docs/kampf.md): so near its body,
// within 60 degrees of its way and hardly higher or lower. It stands for what has no path within 16 degrees and with
// the middles so near, both measured with rough_length.
constexpr std::uint32_t kObstacle = 0x2000, kTouches = 0x200;
constexpr float kBrakesWithin = 2, kStopsWithin = 2, kSameHeight = 0x1400 / 8192.0f;
constexpr float kInTheCone = 0.5f, kStraightAhead = 0xF600 / 65536.0f;
constexpr int kBrakes = 300;     // ticks, again and again while the other one is there
constexpr int kNeverBrakes = 8;  // of the path flags, field 32

// A speed of the files, and what a step adds to one, in cells per second.
float path_speed(int field) {
    return ((field * 256 / 300) >> 4) * 300 / 8192.0f;
}
float path_change(int field) {
    return ((field * 256 / 300 * kStepTicks) >> 4) * 300 / 8192.0f;
}

// The program's length of two sides where it looks for who is in the way: up to 3 percent longer than the exact one
// off the axes, so what stands 10 degrees beside a way along the grid does not stop a vehicle.
float rough_length(float a, float b) {
    const float low = std::min(std::abs(a), std::abs(b)), high = std::max(std::abs(a), std::abs(b));
    return low > high / 2 ? (105 * high + 76 * low) / 128 : high + 15 * low / 64;
}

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

float wrap(float a) {
    while (a > kPi) a -= 2 * kPi;
    while (a < -kPi) a += 2 * kPi;
    return a;
}

Vec3 plus(const Vec3& a, const Vec3& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Extent extent(const Scene& scene, std::uint32_t model) {
    const auto found = scene.models.find(model);
    if (found == scene.models.end() || found->second.bounds.empty()) return {};
    const FrameBound& b = found->second.bounds[0];
    return {b.centre, b.radius, b.half.y};
}

float flat(const Vec3& a, const Vec3& b) {
    return sim_math::hypot(b.x - a.x, b.z - a.z);
}

float towards(const Vec3& from, const Vec3& to) {
    return sim_math::atan2(to.x - from.x, to.z - from.z);
}

// What the frame a track has just reached tells.
unsigned marker(const Track& t, int frame) {
    const int id = t.signal;
    return (id == 1 || id == 2) && t.signal_frame == frame ? 1u << id : 0;
}

// The frame of a track after it ran for n frame times.
int frame_of(const Track& t, int n) {
    const int count = std::abs(t.to - t.from) + 1;
    if (t.end == 2) n = std::min(n, count - 1);
    if (t.end == 1) n = count < 2 ? 0 : n % (2 * count - 2);
    if (t.end == 1 && n >= count) n = 2 * count - 2 - n;
    return t.from + (t.to < t.from ? -1 : 1) * (n % count);
}

// Runs the animation of a pop-up and reports what happened in it.
unsigned play(PopUp& p, int ticks) {
    if (!p.tracks || static_cast<std::size_t>(p.playing) >= p.tracks->size()) return 0;
    const Track& t = (*p.tracks)[p.playing];
    // A still picture tells its marker all the time.
    if (t.mode == 0 || t.frame_time == 0) return marker(t, t.from);
    unsigned events = p.fresh ? marker(t, t.from) : 0;
    p.fresh = false;
    const int each = static_cast<int>(t.frame_time), count = std::abs(t.to - t.from) + 1;
    int n = p.elapsed / each;
    p.elapsed += ticks;
    while (++n <= p.elapsed / each) {
        if ((t.end == 0 && n % count == 0) || (t.end == 2 && n >= count)) events |= kEnded;
        // Another track follows.
        if (t.end == 0 && n == count && t.next != p.playing && t.next < p.tracks->size()) {
            const int left = p.elapsed - count * each;
            p.playing = t.next;
            p.elapsed = 0;
            p.fresh = true;
            return events | play(p, left);
        }
        events |= marker(t, frame_of(t, n));
    }
    return events;
}

// How it comes out, read from the fields of class 27: an offset to move by (38 east, 40 south, 42 up, speed 44) and
// the animations of its model (50 to 53 the states, 54 the shot).
PopUp pop_up(const Actor& a, const Model& model, const Vec3& placed) {
    PopUp p;
    p.on = true;
    p.flags = a.i16(32);
    p.tracks = &model.tracks;
    p.sound = a.u8(13);
    const Vec3 offset{a.i16(38) / 512.0f, a.i16(42) / 512.0f, -a.i16(40) / 512.0f};
    const float way = std::sqrt(offset.x * offset.x + offset.y * offset.y + offset.z * offset.z);
    // Cells of 8192 units, a whole number of them per tick.
    p.rate = a.i16(44) > 0 ? std::max(1, a.i16(44) * 16 / 300) : 0;
    for (const auto& [state, field] :
         {std::pair{Hide::Down, 50}, {Hide::Rising, 51}, {Hide::Up, 53}, {Hide::Ducking, 52}})
        p.track[static_cast<int>(state)] = a.u8(field);
    p.fire = a.u8(54);
    const auto wait = [&a](std::size_t field) {
        return std::max(0, static_cast<int>(static_cast<std::int16_t>(a.i16(field) * 4096 / 218)));
    };
    p.down = wait(46);
    p.up = wait(48);
    p.enter(Hide::Down, p.down + 1);
    if (p.rate) {
        p.travel = static_cast<int>(std::ceil(way * 8192 / p.rate));
        const bool placed_out = (p.flags & kPlacedOut) != 0;
        p.offset = placed_out ? Vec3{-offset.x, -offset.y, -offset.z} : offset;
        if (placed_out) p.lift = offset;
    }
    p.hidden = plus(placed, p.lift);
    return p;
}

// Puts an instance into the animation of its pop-up at the frame it has reached.
void show(const Scene& scene, Instance& i, const PopUp& p, int now) {
    if (static_cast<std::size_t>(p.playing) >= scene.models.at(i.model).tracks.size()) return;
    i.track = p.playing;
    i.since = (now - p.elapsed) / 300.0f;
}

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

void PopUp::enter(Hide next, int ticks) {
    state = next;
    timer = ticks;
    playing = track[static_cast<int>(next)];
    elapsed = 0;
    fresh = next == Hide::Up;
    sounds = (flags & kSoundsMoving) && (next == Hide::Rising || next == Hide::Ducking);
}

bool Enemy::sees() const {
    return std::any_of(weapons.begin(), weapons.end(), [](const EnemyWeapon& w) { return w.seen; });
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
            s.wait = a.spawn_every;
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

Enemy Enemies::make(const Scene& scene, const Actor& a, const std::vector<Instance>& parts) {
    Enemy e;
    e.actor = a.number;
    e.kind = a.kind;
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

    const auto take_path = [&](std::size_t at) {
        for (const ActorSlot& slot : a.slots) {
            if (slot.type != "Cnet") continue;
            const auto found = scene.paths.find(slot.number);
            if (found == scene.paths.end() || found->second.empty()) continue;
            // Fields from at: 0 path flags (1 may turn back, 0x10 follows the ground), 2 speed, 4 height over the
            // nodes, 8 and 10 how fast it gets faster and slower.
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
            e.cruise = path_speed(a.i16(at + 2));
            e.gain = path_change(a.i16(at + 8));
            e.loss = path_change(a.i16(at + 10));
            e.never_brakes = a.i16(at) & kNeverBrakes;
            e.level = a.i16(at) & kLevel;
            e.height = a.i16(at + 4) * 16 / 8192.0f;
            e.may_return = a.i16(at) & 1;
            e.follow_ground = (a.i16(at) & 0x10) || a.kind == 26;
            e.seek = {a.u8(at + 18) & 0xF, a.i16(at + 12), a.i16(at + 16), a.i16(at + 14) * 16 / 8192.0f};
            e.starting = e.to >= 0;
            break;
        }
    };

    const auto add = [&](std::size_t offset, int part = -1) {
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
        w.ahead = w.block.mode == 0 && w.block.target_type == 0 && w.block.target != player_ &&
                  found->second.type == kStraight;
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
    };
    if (a.kind == kForceField) {
        // No weapons; its path block starts at field 16 (program: InitForceField).
        take_path(16);
        return e;
    }
    if (a.kind == 28) {
        // Guns on the slots 3 to 6, one block each; flag 4 of the gun's byte takes the weapon away.
        for (std::size_t i = 0; i < 4; ++i)
            if (3 + i < a.slots.size() && a.slots[3 + i].type == "Cobj" && !(a.u8(56 + i) & 4))
                add(i ? 48 + 16 * i : 16, static_cast<int>(i));
    } else {
        add(16);
        // Sky Captain has two more guns, fields 68 and 84.
        if (a.kind == kOpponentClass) {
            add(68);
            add(84);
        }
    }

    if (a.kind == 6)
        for (int k = 0; k < 2; ++k) {
            const Vec3 top = apply(place, top_of(scene.models.at(parts.back().model), k, 0));
            e.mounts[k] = {top.x - e.at.x, top.y - e.at.y, top.z - e.at.z};
        }

    if (a.kind == kNeutralClass) {
        // Fields: 52 and 53 the teams of its sides, 54 and 55 their radar bytes, 56 and 57 the step of the texture,
        // 58 how near one has to come, to which the program adds two cells.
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
    if (a.kind == kAircraftClass || a.kind == kOpponentClass) take_off(e, a);
    e.lead.on = a.kind == kOpponentClass && e.flight.on;

    if (follows_path(a.kind)) take_path(32);
    return e;
}

const Enemy* Enemies::find(std::uint32_t actor) const {
    for (const Enemy& e : enemies_)
        if (e.actor == actor) return &e;
    return nullptr;
}

// Any open neighbour but the one it came from, towards a goal the one that leads there; back only at a dead end,
// -1 when everything is shut.
int Enemies::next_node(const Enemy& e) {
    const std::vector<PathNode>& net = *e.path;
    const Vec3& here = net[e.to].at;
    int choice[4];
    int count = 0, best = -1;
    float most = -1e9f;
    for (const int link : net[e.to].link) {
        if (link < 0 || net[link].blocked || (link == e.from && !e.may_return)) continue;
        choice[count++] = link;
        if (e.goal < 0 && !e.hunts) continue;
        const Vec3 &there = net[link].at, &goal = e.hunts ? player_at_ : net[e.goal].at;
        const float towards_goal = (there.x - here.x) * (goal.x - here.x) + (there.z - here.z) * (goal.z - here.z);
        if (towards_goal > most) {
            most = towards_goal;
            best = link;
        }
    }
    if (best >= 0) return best;
    if (count) return choice[(random() >> 16) % count];
    return net[e.from].blocked ? -1 : e.from;
}

// Program (ChooseNextPathNode 0x440f70), for the start of a path; a later junction goes by next_node.
// Mode 0 takes any link. 1 to 5 head for the nearest actor in range of a class, number, group, team or mask of teams
// (the value), 9 to 13 away from it, 6 and 14 for the node of that number. With a chance in 4096, or nobody in range,
// any link after all. A link weighs by the highest bit of its dot product with the way there, a tie is a coin toss.
// No map has the modes 7, 8 and 15, here they take any link.
void Enemies::first_way(Enemy& e, const Combat& combat, const Player& player) {
    e.starting = false;
    const std::vector<PathNode>& net = *e.path;
    const Vec3& here = net[e.from].at;
    int open = 0;
    for (const int link : net[e.from].link) open += link >= 0 && !net[link].blocked;
    if (open > 1) {
        const Enemy::Seek& s = e.seek;
        const int kind = s.mode > 8 ? s.mode - 8 : s.mode;
        const bool by_chance = kind != 0 && s.chance > 0 && static_cast<int>((random() >> 16) & 0xFFF) < s.chance;
        Vec3 mark;
        bool heads = false;
        if (!by_chance && kind == 6 && s.value >= 0 && s.value < static_cast<int>(net.size())) {
            mark = net[s.value].at;
            heads = true;
        } else if (!by_chance && kind >= 1 && kind <= 5) {
            float nearest = s.range;
            const auto consider = [&](const Vec3& at) {
                if (flat(here, at) >= nearest) return;
                nearest = flat(here, at);
                mark = at;
                heads = true;
            };
            GunBlock who;
            who.target_type = kind;
            who.target = s.value;
            if (player.state != State::Dead && wants_player(e, who, combat)) consider({player.x, player.y, player.z});
            combat.nearby(here, s.range, [&](const Body& b) {
                if (b.part < 0 && b.actor != e.actor && !(b.vitals.flags & kNotLookedFor) && wants(who, b))
                    consider(b.centre());
            });
        }
        int most = -1;
        for (int k = 3; k >= 0; --k) {
            const int link = net[e.from].link[k];
            if (link < 0 || net[link].blocked) continue;
            int score = static_cast<int>(random() >> 16);
            if (heads) {
                const Vec3& there = net[link].at;
                // In the program's units, 32nds of a cell.
                int dot = static_cast<int>(std::lround(
                    ((there.x - here.x) * (mark.x - here.x) + (there.z - here.z) * (mark.z - here.z)) * 1024));
                if (s.mode > 8 && s.mode < 14) dot = -dot;
                const int bit = dot ? std::ilogb(std::abs(static_cast<double>(dot))) : 0;
                score = dot < 0 ? 31 - bit : 32 + bit;
            }
            if (score < most || (score == most && (random() >> 16) & 1)) continue;
            most = score;
            e.to = link;
        }
    }
    e.heading = towards(here, net[e.to].at);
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
        // One that waits at a node still has that node as its goal.
        const int goal = other.to < 0 ? other.from : other.to;
        if (goal == e.to) {
            if (left(e) <= left(other)) return;
        } else if (other.to < 0 || e.to != other.from) {
            // Chosen only now, so that whoever meets nobody goes the way it always went.
            if (e.next < 0) e.next = next_node(e);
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

void Enemies::move(Enemy& e, const World& world) {
    if (!e.path) return;
    // ponytail: the slope of the path's piece. The program tilts a body that follows the ground with the ground's
    // normal; take that from World::floor if a fire sector on a slope differs.
    if (e.to >= 0 && !e.level) {
        const Vec3 &a = (*e.path)[e.from].at, &b = (*e.path)[e.to].at;
        if (flat(a, b) > 1e-3f) e.nose = sim_math::atan2(b.y - a.y, flat(a, b));
    }
    // Walkers stand still to shoot.
    if (e.stopped || e.to < 0 || (e.kind == 26 && e.sees())) {
        e.speed = 0;
        return;
    }
    // While it brakes it only gets slower.
    e.braking = std::max(0, e.braking - kStepTicks);
    const float wanted = e.braking ? e.wanted : e.cruise;
    if (e.speed > wanted)
        e.speed = std::max({e.speed - e.loss, wanted, 0.0f});
    else if (!e.braking)
        e.speed = std::min(e.speed + e.gain, wanted);
    if (e.speed <= 0) return;
    const std::vector<PathNode>& net = *e.path;
    e.along += e.speed * kSeconds;
    float length = flat(net[e.from].at, net[e.to].at);
    for (int hops = 0; e.along >= length && hops < 4; ++hops) {
        e.along -= length;
        const int next = e.next >= 0 && !net[e.next].blocked ? e.next : next_node(e);
        e.next = -1;
        if (next < 0) {
            // Waits at the node until a script lets it go again.
            e.stopped = true;
            e.speed = 0;
            e.along = 0;
            e.from = e.to;
            e.to = -1;
            e.at = {net[e.from].at.x, net[e.from].at.y + e.height, net[e.from].at.z};
            return;
        }
        e.from = e.to;
        e.to = next;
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
}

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
    return lets_go(w.block.flags, facing(e.nose + w.pitch, wrap(s.bearing - e.aim), s.away, s.rise));
}

bool Enemies::dropped(const Enemy& e, const EnemyWeapon& w) {
    return w.stats.type == combat_math::kSpreadType && e.speed > 0;
}

bool Enemies::ready(const Enemy& e, EnemyWeapon& w, const Sight& s) {
    return load(w) && aimed(e, w, s);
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
                 {w.target, (w.block.flags & kHitsAll) != 0, nullptr, dropped(e, w) ? &way : nullptr});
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

// The states of class 27 as the program runs them. A gun reloads only while it is asked: hidden once the wait is over,
// out at the frames of the animation that carry marker 1. Marker 2 of the firing animation lets the shot go.
void Enemies::peek(Enemy& e, Scene& scene, Combat& combat, Player& player, World& world) {
    PopUp& p = e.popup;
    // A wait of up to half as long again, unless the flag asks for the exact one.
    const auto wait = [&](int ticks) {
        if ((p.flags & kExactWaits) || ticks < 2) return ticks;
        return ticks + static_cast<int>((random() >> 16) % static_cast<unsigned>(ticks / 2));
    };
    // Every gun is asked, so that each one reloads.
    const auto asked = [&] {
        bool any = false;
        for (EnemyWeapon& w : e.weapons) {
            const auto flags = w.block.flags;
            // Program (0x41d510): hidden, the sectors of the gun (1, 2, 4) do not count; it comes out for who it sees
            // and turns then.
            if (p.state == Hide::Down) w.block.flags &= ~7;
            if (w.seen && ready(e, w, sight(e, w, w.target, combat, player, world))) any = true;
            w.block.flags = flags;
        }
        return any;
    };
    const bool animated = p.tracks && !p.tracks->empty();
    if (!((p.flags & kForScript) && p.timer > 0)) {
        p.timer -= kStepTicks;
        if (p.timer <= 0) switch (p.state) {
                case Hide::Down: {
                    if (!asked()) {
                        p.timer = 0;
                        break;
                    }
                    const bool at_end = !animated || static_cast<std::size_t>(p.playing) >= p.tracks->size() || [&] {
                        const Track& t = (*p.tracks)[p.playing];
                        const int n = t.mode && t.frame_time ? p.elapsed / int(t.frame_time) : 0;
                        return frame_of(t, n) == t.to;
                    }();
                    if (!(p.flags & kAfterAnimation) || at_end) p.enter(Hide::Rising, kMoving);
                    break;
                }
                case Hide::Rising:
                    p.enter(Hide::Up, wait(p.up));
                    break;
                case Hide::Up:
                    // A shot is finished first.
                    if (!animated || p.playing != p.fire) p.enter(Hide::Ducking, kMoving);
                    break;
                case Hide::Ducking:
                    p.enter(Hide::Down, wait(p.down));
                    break;
            }
    }
    const int paced = p.pace ? kStepTicks * p.pace / 16 : kStepTicks;
    switch (p.state) {
        case Hide::Down:
            play(p, paced);
            break;
        case Hide::Rising:
        case Hide::Ducking: {
            if (!p.rate) {
                if (play(p, kStepTicks) & kEnded) p.timer = 0;
                break;
            }
            const bool out = p.state == Hide::Rising;
            p.moved = std::clamp(p.moved + (out ? kStepTicks : -kStepTicks), 0, p.travel);
            if (p.moved == (out ? p.travel : 0)) p.timer = 0;
            play(p, kStepTicks * p.rate);
            break;
        }
        case Hide::Up: {
            const unsigned events = play(p, paced);
            if ((events & kMayShoot) && p.timer > 0 && p.playing != p.fire && asked()) {
                p.playing = p.fire;
                p.elapsed = 0;
                p.fresh = true;
            }
            if (events & kShotNow) {
                for (EnemyWeapon& w : e.weapons) {
                    if (!w.seen || w.burst <= 0 || w.timer < w.stats.delay) continue;
                    const Sight s = sight(e, w, w.target, combat, player, world);
                    if (aimed(e, w, s))
                        fire(e, w, s, combat, player, world);
                    else
                        hold_back(w);
                }
            }
            break;
        }
    }
    const float out = p.travel ? static_cast<float>(p.moved) / p.travel : 0.0f;
    e.at = {p.hidden.x + p.offset.x * out, p.hidden.y + p.offset.y * out, p.hidden.z + p.offset.z * out};
    if (p.sounds) combat.sound(combat.body(e.actor)->centre(), p.sound);
    p.sounds = false;
    for (Instance& i : scene.instances)
        if (i.actor == e.actor) show(scene, i, p, ticks_);
}

// Dying starts where it stands, by one of the ways its data gives.
void Enemies::fall(Enemy& e, bool shocked, Scene& scene) {
    const auto a = std::find_if(scene.actors.begin(), scene.actors.end(),
                                [&](const Actor& actor) { return actor.number == (e.actor & 0xFFFF); });
    if (a == scene.actors.end()) return;
    const std::vector<Fall> ways = falls(scene, *a, shocked);
    if (ways.empty()) return;
    falls_ = falls_ * 1103515245u + 12345u;
    e.fall = ways[(falls_ >> 16) % ways.size()];
    for (Instance& i : scene.instances) {
        if (i.actor != e.actor) continue;
        i.track = e.fall.track;
        i.since = ticks_ / 300.0f;
    }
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
            const Vec3 to = plus(from, {w.stats.range * std::sin(e.aim), 0, w.stats.range * std::cos(e.aim)});
            combat.shoot(e.actor, w.stats, from, player, world, {0, false, &to});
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
    const auto see = [&](const EnemyWeapon& w) { return sight(e, w, w.target, combat, player, world); };
    const Vec3 muzzle = combat.body(e.actor)->centre();
    const auto place_of = [&](const EnemyWeapon& w) {
        return w.target ? combat.body(w.target)->middle() : player.model_middle();
    };
    // What it turns to: the target of its first gun that has one.
    float bearing = 0;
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
            const Sight s = w.seen ? see(w) : Sight{};                 // without a target it goes back level
            const float goal = std::clamp(s.tilt, -kPi / 4, kPi / 4);  // program: 45 degrees
            w.pitch += std::clamp(goal - w.pitch, -step, step);
        }
    }

    // The guns turn to what they see, else back to where they started. A pop-up turns only while it is out, and stays
    // as it was.
    float goal = looks ? bearing : e.kind == 26 || e.kind == 5 ? e.heading : e.aim0;
    if (e.popup.on && !(up && looks && (e.popup.flags & kTurnsToPlayer))) goal = e.aim;
    e.aim = wrap(e.aim + std::clamp(wrap(goal - e.aim), -step, step));
    if (e.popup.on && up && (e.popup.flags & kSpins)) e.aim = wrap(e.aim + step);
    if (e.limited) e.aim = e.aim0 + std::clamp(wrap(e.aim - e.aim0), -0.375f * kPi, 0.375f * kPi);
    if (e.kind == 6 || e.kind == 30 || e.kind == 27) e.heading = e.aim;
    if (e.kind == 26 && looks) e.heading = e.aim;
    // A pop-up with an animation shoots with it, in peek().
    if (!up || (e.popup.on && e.popup.tracks && !e.popup.tracks->empty())) return;

    for (EnemyWeapon& w : e.weapons) {
        // Program (UpdateEnemyWeapons 0x44e5e0): a gun loads with or without a target, that of a pop-up only while
        // it is asked. A fence loads in flare().
        if (w.at_actor >= 0 || w.off || (e.popup.on && !w.seen)) continue;
        if (!load(w) || !w.seen) continue;
        if (!aimed(e, w, see(w))) {
            hold_back(w);
            continue;
        }
        // Another one may have come nearer. The shot goes there once the gun has turned.
        if ((w.block.flags & kLooksAgain) && look(e, w, combat, player, world)) {
            if (!aimed(e, w, see(w))) {
                hold_back(w);
                continue;
            }
        }
        fire(e, w, see(w), combat, player, world);
    }
}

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

void Enemies::step(Scene& scene, Combat& combat, Player& player, World& world, const SpawnScript& script) {
    ticks_ += kStepTicks;
    player_at_ = {player.x, player.y, player.z};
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
        if (s.wait > 0) continue;
        s.wait += s.actor.spawn_every;
        spawn(n, scene, combat, world, script);
    }
    combat.sort();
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
    for (const std::uint32_t actor : combat.take_falling())
        for (Enemy& e : enemies_)
            if (e.actor == actor) fall(e, combat.body(actor)->kinds == combat_math::kShock, scene);
    for (Enemy& e : enemies_) {
        const Body* body = combat.body(e.actor);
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
        if (e.starting) first_way(e, combat, player);
        const Vec3 before = e.at;
        const float headed = e.heading;
        // The original never brakes for the walker: it drives on into it (docs/kampf.md).
        move(e, world);
        if (e.popup.on) peek(e, scene, combat, player, world);
        if (e.flight.on) fly(e, combat, player, world);
        const Vec3 by{e.at.x - before.x, e.at.y - before.y, e.at.z - before.z};
        combat.move(e.actor, by);
        const float turned = std::remainder(e.heading - headed, 6.2831853f);
        if (e.deck && (by.x != 0 || by.y != 0 || by.z != 0 || turned != 0)) {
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
// turret is an actor of its own, and it is the one that counts. ponytail: a path turret (class 20) keeps the upright
// box, the original splits it into path vehicle and gun.
void Enemies::set_middles(const Scene& scene, Combat& combat) const {
    constexpr int kPathTurret = 20;
    for (const Enemy& e : enemies_) {
        if (turret(e)) {
            if (!e.weapons.empty()) combat.set_middle(e.actor, gun_middle(e, e.weapons.front(), combat));
            continue;
        }
        const auto hull = scene.models.find(e.hull.model);  // some actors have no model
        if (e.kind != kPathTurret && hull != scene.models.end() && !hull->second.bounds.empty())
            combat.set_middle(e.actor, apply(place_of(e, e.hull), hull->second.bounds[0].centre));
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
        if (message == kPace || message == kHideOrShow) {
            PopUp& p = e.popup;
            if (!p.on) return false;
            if (message == kPace)
                p.pace = value;
            else if (!value && (p.state == Hide::Rising || p.state == Hide::Up))
                p.enter(Hide::Ducking, kMoving);
            else if (value && (p.state == Hide::Down || p.state == Hide::Ducking))
                p.enter(Hide::Rising, kMoving);
            return true;
        }
        if (!e.path) return false;
        const std::vector<PathNode>& net = *e.path;
        if (message == kSpeed) {
            e.cruise = ((value * 0x2900 / 300) >> 4) * 300 / 8192.0f;
            return true;
        }
        if (message == 7) {
            if (value >= static_cast<int>(net.size())) return false;
            e.goal = value;
            e.hunts = false;
            e.next = -1;
            return true;
        }
        // Program: 2 to 6 head at every junction for the nearest one of a class, number, group, team or mask of
        // teams. Only the walker (class 1) is sent for in the files.
        if (message == 2) {
            if (value != 1) return false;
            e.hunts = true;
            e.next = -1;
            return true;
        }
        e.stopped = value == 0;
        // Set off again from the node it waits at.
        if (!e.stopped && e.to < 0)
            for (const int link : net[e.from].link)
                if (link >= 0 && !net[link].blocked && e.to < 0) e.to = link;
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

Transform Enemies::place_of(const Enemy& e, const Instance& i) {
    const Transform body = stand({}, e.heading - e.heading0);
    const Vec3 arm = apply(body, {i.home.t.x - e.start.x, i.home.t.y - e.start.y, i.home.t.z - e.start.z});
    // Program (UpdateTurretActor 0x41c3e0, UpdatePathTurret 0x4258d0): a gun that tilts turns as a whole about its
    // origin, the shot leaves it as it stands.
    float pitch = 0;
    for (const EnemyWeapon& w : e.weapons)
        if (i.moves == 2 && (w.part < 0 || w.part == i.mount)) pitch = w.pitch;
    Transform tip;
    tip.m[1][1] = tip.m[2][2] = sim_math::cos(pitch);
    tip.m[1][2] = sim_math::sin(pitch);
    tip.m[2][1] = -tip.m[1][2];
    Transform out = combine(i.moves == 2 ? stand({}, e.aim - e.aim0) : body, combine(i.home, tip));
    out.t = {e.at.x + arm.x, e.at.y + arm.y, e.at.z + arm.z};
    return out;
}

}  // namespace fcop

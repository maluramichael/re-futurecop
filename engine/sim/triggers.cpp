#include "sim/triggers.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace fcop {
namespace {

constexpr int kScenery = 96;  // class

constexpr int kPlayerClass = 1;
// The pointed variable that ends the mission, and the variables that say how.
constexpr int kEndCountdown = 2, kDone = 16, kNeeded = 17;
constexpr int kTwoSides = 23;  // 1 in Precinct Assault
// Variables of Precinct Assault (docs/precinct-assault.md).
constexpr int kPoints = 25, kEarned = 31;  // of red, those of blue follow
constexpr int kComment = 56;               // what the opponent has to say something about
constexpr int kTookOne = 6, kBrokeOne = 7, kLostOne = 8;
constexpr int kOpponentClass = 37;
constexpr std::size_t kUnitKind = 9;  // field of a spawner: 1 tank, 2 chopper, 3 dreadnought, 4 fortress
constexpr int kRedOutposts = 33;      // and 34 those of blue
// Flags of an actor.
constexpr int kUsesItself = 0x100000;  // runs its use script on its own, not when it fires or serves
constexpr int kSilentEnd = 0x8000000;  // its removal runs nothing
// Messages.
constexpr int kBoxSwitch = 0x7C, kTimerRepeat = 0x7E, kNoMessage = 0x69;
constexpr int kSpawnerSwitch = 70, kSpawnerNow = 71;
// Every second the nearest actor that uses itself runs its script, if it is close enough to the player. The neutral
// turrets of Precinct Assault wait to be taken over instead. Effects, scenery and definitions are no actors here.
constexpr int kSelfUseTicks = 300, kTurretClass = 36, kLastActorClass = 38;
constexpr float kSelfUseCells = 17;
constexpr int kNeverByNumber = 21;  // a contact trigger that waits for a number passes over this class

// A spawner's actors carry its number with a count above it.
std::uint32_t file_number(std::uint32_t actor) {
    return actor & 0xFFFF;
}

}  // namespace

Triggers::Triggers(const MissionScripts& scripts, unsigned seed)
    : scripts_(scripts),
      machine_([this](int op, int a, int b, int c) { return act(op, a, b, c); }, seed),
      timers_(scripts.timers) {
    unsigned random = seed;
    for (const ScriptTimer& t : timers_) {
        random = random * 1103515245u + 12345u;
        countdown_.push_back(t.full || t.interval <= 0 ? t.interval : static_cast<int>((random >> 16) % t.interval));
    }
}

void Triggers::report(const std::string& text) {
    if (reported_.insert(text).second) log_.push_back(text);
}

std::vector<std::string> Triggers::take_log() {
    for (const std::string& error : machine_.take_errors()) report(error);
    std::vector<std::string> out;
    out.swap(log_);
    return out;
}

void Triggers::load(Scene& scene, const Loadout& weapons, int difficulty) {
    constexpr int kDifficulty = 2, kFirstWeapon = 10;  // variables 10 to 12
    machine_.set_variable(kDifficulty, difficulty);
    // One player, as the program sets it in every mission: Precinct Assault has its opponent only then, and the zones
    // of mission 3 wait for one walker instead of two (docs/formate.md).
    machine_.set_variable(3, 1);
    for (int slot = 0; slot < kWeapons; ++slot) machine_.set_variable(kFirstWeapon + slot, weapons[slot]);
    std::set<std::uint32_t> left;
    for (const Actor& a : scene.actors) {
        const auto found = scripts_.actors.find(a.number);
        if (a.spawner || found == scripts_.actors.end() || found->second.condition.empty()) continue;
        if (!machine_.run(found->second.condition, 0, static_cast<int>(a.number))) left.insert(a.number);
    }
    const auto drop = [&](auto& list, auto number) {
        list.erase(std::remove_if(list.begin(), list.end(), [&](const auto& x) { return left.count(number(x)) > 0; }),
                   list.end());
    };
    drop(scene.actors, [](const Actor& a) { return a.number; });
    drop(scene.instances, [](const Instance& i) { return i.actor; });
    drop(scene.triggers, [](const TriggerBox& b) { return b.actor; });
}

void Triggers::start(Scene& scene, Combat& combat, Enemies& enemies, Movers& movers, ForceFields& fields,
                     Radio& radio) {
    scene_ = &scene;
    combat_ = &combat;
    enemies_ = &enemies;
    movers_ = &movers;
    fields_ = &fields;
    radio_ = &radio;
    for (const TriggerBox& b : scene.triggers) boxes_.push_back({b, !(b.flags & kBoxOff)});
    for (const Actor& a : scene.actors) {
        const int kind = a.u8(kUnitKind), team = vitals(a).team;
        if (a.spawner && kind >= 1 && kind <= 4 && (team == 1 || team == 2) && precinct_assault(scene.actors))
            units_[a.number] = {team - 1, kind - 1};
        if (a.kind == kPlayerClass && player_ < 0) player_ = static_cast<int>(a.number);
        about_.emplace(a.number, std::pair<int, int>{a.kind, static_cast<int>(vitals(a).flags)});
        const auto found = scripts_.actors.find(a.number);
        if (!a.spawner && found != scripts_.actors.end() && !found->second.action.empty())
            machine_.run(found->second.action, 0, static_cast<int>(a.number));
    }
}

SpawnScript Triggers::spawns() {
    SpawnScript out;
    out.allowed = [this](std::uint32_t spawner) {
        const auto found = scripts_.actors.find(spawner);
        return found == scripts_.actors.end() || found->second.condition.empty() ||
               machine_.run(found->second.condition, 0, static_cast<int>(spawner)) != 0;
    };
    out.made = [this](std::uint32_t spawner, std::uint32_t made) {
        log_.push_back("spawned actor " + std::to_string(made) + " of spawner " + std::to_string(spawner));
        const auto unit = units_.find(spawner);
        if (unit != units_.end()) ++tally_[unit->second.first].counts[kMadeUnits + 2 * unit->second.second];
        const auto found = scripts_.actors.find(spawner);
        if (found != scripts_.actors.end() && !found->second.action.empty())
            machine_.run(found->second.action, 0, static_cast<int>(made));
    };
    return out;
}

int Triggers::radio(int op, std::size_t message) {
    if (message >= scripts_.radio.size() || scripts_.radio[message].empty()) {
        report("unknown radio message " + std::to_string(message));
        return 0;
    }
    if (!radio_) return 0;
    // 0x0C waits its turn, 0x0D and 0x0F go first, 0x0E only speaks into silence.
    if (op == 0x0E && !radio_->idle()) return 0;
    radio_->play(scripts_.radio[message], op == 0x0D || op == 0x0F);
    return 1;
}

void Triggers::message(int op, int to, int what, int value) {
    if (!seen_.insert({op, to, what, value}).second) return;
    unhandled_.push_back({op, to, what, value});
    log_.push_back("unhandled " + std::string(op_name(op)) + " " + std::to_string(what) + " value " +
                   std::to_string(value) + " to " + std::to_string(to));
}

int Triggers::act(int op, int a, int b, int c) {
    if (op >= 0x0C && op <= 0x0F) return radio(op, static_cast<std::size_t>(a));
    if (op == 0x2F) return hit_points(a, b);
    if (op == 0x3C || op == 0x3D) {
        to_spawner(op == 0x3D, a, b, c);
        return 0;
    }
    if (op == 0x38 && at_once(a, b, c)) return 0;
    // Messages to an actor, a group or a team arrive with the end of the step, as the original's mailboxes do.
    if (op >= 0x38 && op <= 0x3A) {
        queue_.push_back({op, a, b, c});
        return 0;
    }
    if (op == 0x3B) {
        set_node(a, b, c);
        return 0;
    }
    if (op == 0x3E && scenery(static_cast<std::uint32_t>(a), b, c)) return 0;
    message(op, a, b, c);
    return 0;
}

// Property 0 is the only one the files ask for: the hit points.
int Triggers::hit_points(int actor, int property) {
    if (property != 0) report("unknown property " + std::to_string(property) + " of actor " + std::to_string(actor));
    if (property != 0 || !combat_) return 0;
    const Body* body = combat_->body(static_cast<std::uint32_t>(actor));
    // A script names a spawner: ask the copy that is there.
    if (!body && enemies_)
        for (const Enemy& e : enemies_->all()) {
            if ((e.actor & 0xFFFF) != static_cast<std::uint32_t>(actor)) continue;
            body = combat_->body(e.actor);
            if (body && body->alive) break;
        }
    return body ? body->vitals.hit_points : 0;
}

// Program: a spawner hears these two and nothing else (0x44f2c0). Mission 6 sends it 60 once.
void Triggers::to_spawner(bool group, int a, int b, int c) {
    if (b != kSpawnerSwitch && b != kSpawnerNow) return;
    if (!enemies_) return;
    const std::uint32_t who = static_cast<std::uint32_t>(a);
    int heard = b == kSpawnerNow ? enemies_->spawn_now(who, group) : enemies_->enable(who, group, c != 0);
    if (!heard && !group) heard = arrive(who, c != 0);
    const std::string text = "spawner message " + std::to_string(b) + " value " + std::to_string(c) + " to " +
                             (group ? "group " : "") + std::to_string(a);
    report(heard ? text : text + ": no such spawner");
}

// The messages to an actor that do not wait for the end of the step. false for the others.
bool Triggers::at_once(int a, int b, int c) {
    if (b == kNoMessage) return true;
    if (b == kBoxSwitch) {
        // 1 switches the box on, 0 off, anything else takes it away.
        for (Box& box : boxes_) {
            if (box.at.match || box.at.actor != static_cast<std::uint32_t>(a)) continue;
            box.on = c == 1;
            box.used = c != 0 && c != 1;
            if (c == 1) box.inside = false;
        }
        return true;
    }
    if (b == kTimerRepeat) {
        if (a >= 0 && a < static_cast<int>(timers_.size()))
            timers_[a].repeat = c;
        else
            report("unknown timer " + std::to_string(a));
        return true;
    }
    return false;
}

// Shuts (blocked != 0) or opens a node of a net.
void Triggers::set_node(int net_number, int blocked, int node) {
    std::vector<PathNode>* net = scene_ ? scene_->net(net_number) : nullptr;
    if (net && node >= 0 && node < static_cast<int>(net->size())) {
        (*net)[node].blocked = blocked != 0;
        return;
    }
    report("unknown path node " + std::to_string(node) + " of net " + std::to_string(net_number));
}

// Scenery (class 96) is no actor in the original: it has messages of its own, which act at once. Only the first piece
// of a number hears them.
bool Triggers::scenery(std::uint32_t number, int what, int value) {
    constexpr int kLifetime = 25, kVisible = 27;
    if (!scene_) return false;
    const auto a = std::find_if(scene_->actors.begin(), scene_->actors.end(),
                                [number](const Actor& x) { return x.kind == kScenery && x.number == number; });
    if (a == scene_->actors.end()) return true;  // the original finds nobody either
    if (what != kVisible && !(what == kLifetime && value == 0)) return false;
    for (Instance& i : scene_->instances)
        if (i.actor == number) i.hidden = what == kLifetime || value == 0;
    report("scenery " + std::to_string(number) + (what == kVisible && value ? " shown" : " hidden"));
    changed_ = true;
    return true;
}

bool Triggers::arrive(std::uint32_t spawner, bool on) {
    constexpr int kLift = 10, kTeleporter = 29, kStation = 32;
    for (Actor& a : scene_->actors) {
        if (a.number != spawner || !a.spawner || (a.kind != kLift && a.kind != kTeleporter && a.kind != kStation))
            continue;
        // There is one of each, once it stands it stays.
        if (on) a.disabled = false;
        for (Box& box : boxes_)
            if (on && box.at.sends && box.at.actor == spawner) box.on = true;
        return true;
    }
    return false;
}

std::pair<int, int> Triggers::about(std::uint32_t actor) const {
    const auto found = about_.find(file_number(actor));
    return found == about_.end() ? std::pair<int, int>{} : found->second;
}

int Triggers::flags_of(std::uint32_t actor) const {
    return about(actor).second;
}

void Triggers::run(std::uint32_t actor, Slot slot, int argument, int other) {
    const auto found = scripts_.actors.find(file_number(actor));
    if (found == scripts_.actors.end()) return;
    machine_.run(scripts_.code, found->second.slot[slot], static_cast<int>(actor), argument, other);
}

void Triggers::walker_died(std::uint32_t by) {
    ++tally_[0].counts[kWalkerDeaths];
    if (!tally_[0].first_death) tally_[0].first_death = ticks_;
    if (by && about(by).first == kOpponentClass) ++tally_[1].counts[kWalkerKills];
}

void Triggers::removed(std::uint32_t actor, int argument) {
    const auto unit = units_.find(file_number(actor));
    // A copy that goes: the spawner itself has no number above 16 bits.
    if (unit != units_.end() && actor != file_number(actor))
        ++tally_[unit->second.first].counts[kLostUnits + 2 * unit->second.second];
    if (about(actor).first == kOpponentClass) {
        ++tally_[1].counts[kWalkerDeaths];
        if (!tally_[1].first_death) tally_[1].first_death = ticks_;
        const Body* body = combat_->body(actor);
        if (body && !body->struck_by) ++tally_[0].counts[kWalkerKills];
    }
    if (!(flags_of(actor) & kSilentEnd)) run(actor, kOnRemoved, argument, -1);
}

bool Triggers::ride(TriggerBox& box, Transform& place, World& world) {
    for (const Instance& i : scene_->instances) {
        if (i.actor != box.rides) continue;
        const Model& model = scene_->models.at(i.model);
        const int frame = shown_frame(i, model, machine_.pointed(0) / 300.0f);
        place = i.place;
        if (box.part >= 0) place.t = fcop::apply(i.place, top_of(model, box.part, frame));
        box.centre = place.t;
        // What moves with its animation stands in the way as it is now.
        const auto [last, fresh] = ridden_.emplace(box.rides, -1);
        if (last->second != frame) {
            last->second = frame;
            Bounds now = kNothing;
            for (const Vec3& p : pose(model, frame)) {
                const Vec3 at = fcop::apply(i.place, p);
                now.low = {std::min(now.low.x, at.x), std::min(now.low.y, at.y), std::min(now.low.z, at.z)};
                now.high = {std::max(now.high.x, at.x), std::max(now.high.y, at.y), std::max(now.high.z, at.z)};
            }
            world.put(box.rides, i.model, i.mount, model, i.place, frame);
            combat_->reshape(box.rides, now);
        }
        return true;
    }
    return false;
}

void Triggers::point(int side) {
    for (const int first : {kPoints, kEarned}) machine_.set_variable(first + side, machine_.variable(first + side) + 1);
}

// The program does this, no script: whoever takes a neutral turret gets a point, and the turret runs its use script.
void Triggers::taken(const Taken& t) {
    point(t.side);
    ++tally_[t.side].counts[kTookTurrets];
    const int by = t.by ? static_cast<int>(file_number(t.by)) : player_;
    if (t.by && about(t.by).first == kOpponentClass) machine_.set_variable(kComment, kTookOne);
    log_.push_back("turret " + std::to_string(t.turret) + " taken by " + std::to_string(by));
    if (flags_of(t.turret) & kUsesItself) run(t.turret, kOnUse, 0, by);
}

// The other side gets a point for a taken turret that goes. It grows back belonging to nobody.
void Triggers::lost(std::uint32_t turret) {
    const Enemy* e = about(turret).first == kTurretClass ? enemies_->find(turret) : nullptr;
    if (!e || e->neutral.owner < 0) return;
    const int side = 1 - e->neutral.owner;
    point(side);
    ++tally_[side].counts[kBrokeTurrets];
    if (side == 1) enemies_->replan();
    const Body* body = combat_->body(turret);
    const bool opponent = std::any_of(combat_->bodies().begin(), combat_->bodies().end(),
                                      [](const Body& b) { return b.alive && b.kind == kOpponentClass; });
    if (side == 1 && body && about(body->struck_by).first == kOpponentClass)
        machine_.set_variable(kComment, kBrokeOne);
    else if (side == 0 && opponent)
        machine_.set_variable(kComment, kLostOne);
}

bool Triggers::boxes(const Player& player, World& world, bool action) {
    bool taken = false;
    for (std::size_t n = 0; n < boxes_.size(); ++n) {
        TriggerBox& box = boxes_[n].at;
        if (boxes_[n].used) continue;
        Transform place;
        if (box.rides && !ride(box, place, world)) continue;
        if (!boxes_[n].on) continue;
        const int toucher = toucher_of(box, place, player);
        const bool entered = toucher >= 0 && !boxes_[n].inside;
        boxes_[n].inside = toucher >= 0;
        if (toucher >= 0) taken = touched(n, toucher, entered, world, action) || taken;
    }
    return taken;
}

// Who is in the box that it waits for, the last of them; -1 nobody. place: of what it rides on.
int Triggers::toucher_of(const TriggerBox& box, const Transform& place, const Player& player) const {
    const auto in = [&](const Vec3& at, float radius) {
        if (box.rides) {
            // Along the axes of what carries it.
            const Vec3 d{at.x - place.t.x, at.y - place.t.y, at.z - place.t.z};
            const auto along = [&](int k) {
                return std::abs(d.x * place.m[0][k] + d.y * place.m[1][k] + d.z * place.m[2][k]);
            };
            return along(0) < box.half.x + radius && along(1) < box.half.y + radius && along(2) < box.half.z + radius;
        }
        return std::abs(at.x - box.centre.x) < box.half.x + radius &&
               std::abs(at.y - box.centre.y) < box.half.y + radius &&
               std::abs(at.z - box.centre.z) < box.half.z + radius;
    };
    const auto wanted = [&](int number) {
        if (box.match == kByClass) return about(number).first == box.who;
        if (box.match == kByActor) return number == box.who && about(number).first != kNeverByNumber;
        return !box.match && number == (box.who < 0 ? player_ : box.who);
    };
    int toucher = -1;
    if (wanted(player_)) {
        if (player.state != State::Dead && in({player.x, player.y, player.z}, player.radius)) toucher = player_;
    }
    for (const Body& b : combat_->bodies()) {
        const int number = static_cast<int>(file_number(b.actor));
        if (!b.alive || b.part >= 0 || number == player_ || !wanted(number)) continue;
        const Vec3 c = b.centre();
        const float radius = std::max(b.box.high.x - b.box.low.x, b.box.high.z - b.box.low.z) / 2;
        if (in({c.x, b.box.low.y, c.z}, radius)) toucher = static_cast<int>(b.actor);
    }
    return toucher;
}

// Box n is touched. true when an actor was taken out of the scene by it.
bool Triggers::touched(std::size_t n, int toucher, bool entered, World& world, bool action) {
    const TriggerBox& box = boxes_[n].at;
    if (toucher == player_ && box.hurts > 0) combat_->hurt_player(box.hurts);
    if (toucher == player_ && box.sends) sent_to_ = box.to, sent_ = true;
    if (entered)
        log_.push_back((box.match ? "contact trigger " : "trigger box ") + std::to_string(box.actor) + " entered by " +
                       std::to_string(toucher));
    // A box asks only the player for the key, a contact trigger asks for it whoever touches.
    if ((box.flags & kBoxAction) && !action && (box.match || toucher == player_)) return false;
    if (!(box.flags & kBoxStays)) boxes_[n].used = true;
    // A contact trigger that does not stay goes without running anything but its removal script.
    const bool gives_up = box.match && !(box.flags & kBoxStays);
    if (!gives_up) run(box.actor, kOnHit, 0, toucher);
    bool taken = false;
    if ((box.flags & kBoxTakes) && toucher != player_ && combat_->take_out(toucher, world)) {
        auto& all = scene_->instances;
        all.erase(std::remove_if(all.begin(), all.end(),
                                 [toucher](const Instance& i) { return i.actor == std::uint32_t(toucher); }),
                  all.end());
        removed(toucher, 0);
        taken = true;
    }
    if (gives_up) gone(box.actor, 1, world);
    return taken || gives_up;
}

void Triggers::self_use(const Player& player) {
    self_use_ -= kStepTicks;
    if (self_use_ > 0) return;
    self_use_ = kSelfUseTicks;
    std::uint32_t nearest = 0;
    float least = kSelfUseCells;
    bool found = false;
    int broken = 0;  // the script's argument: hit points below zero
    const auto look = [&](std::uint32_t actor, const Vec3& at, int points) {
        const float east = std::abs(at.x - player.x), south = std::abs(at.z - player.z);
        const float far = std::max(east, south) + std::min(east, south) / 2;
        if (far >= least) return;
        least = far;
        nearest = actor;
        found = true;
        broken = points < 0;
    };
    const auto uses_itself = [&](std::uint32_t actor) {
        const auto [kind, flags] = about(actor);
        return kind <= kLastActorClass && kind != kTurretClass && (flags & kUsesItself);
    };
    for (const Actor& a : scene_->actors) {
        if (a.spawner || gone_.count(a.number) || !uses_itself(a.number)) continue;
        const Body* body = combat_->body(a.number);
        if (!body)
            look(a.number, {a.east, 0, -a.south}, vitals(a).hit_points);
        else if (body->alive)
            look(a.number, body->centre(), body->vitals.hit_points);
    }
    for (const Enemy& e : enemies_->all()) {
        const Body* body = combat_->body(e.actor);
        if (body && body->alive && uses_itself(e.actor)) look(e.actor, body->centre(), body->vitals.hit_points);
    }
    if (!found) return;
    if (nearest != self_) log_.push_back("actor " + std::to_string(nearest) + " runs its use script on its own");
    self_ = nearest;
    run(nearest, kOnUse, broken, -1);
}

bool Triggers::camera_zone(const Player& player) const {
    for (const Box& box : boxes_) {
        if (!(box.at.flags & kBoxCamera) || box.used) continue;
        if (std::abs(player.x - box.at.centre.x) <= box.at.half.x + player.radius &&
            std::abs(player.z - box.at.centre.z) <= box.at.half.z + player.radius)
            return true;
    }
    return false;
}

void Triggers::timers() {
    for (std::size_t n = 0; n < timers_.size(); ++n) {
        if (!timers_[n].repeat) continue;
        countdown_[n] -= kStepTicks;
        if (countdown_[n] >= 0) continue;
        countdown_[n] += timers_[n].interval;
        if (!machine_.run(scripts_.timer_code, timers_[n].condition)) continue;
        machine_.run(scripts_.timer_code, timers_[n].action);
        if (timers_[n].repeat > 0) --timers_[n].repeat;
    }
}

void Triggers::win() {
    const bool match = machine_.variable(kTwoSides) == 1;
    machine_.set_variable(kDone, machine_.variable(kNeeded) + (match ? 1 : 0));
    machine_.set_pointed(kEndCountdown, match ? 0x78 : 1);
}

bool Triggers::step(const Player& player, World& world, const std::vector<Hit>& hits,
                    const std::vector<std::uint32_t>& destroyed, const std::vector<std::uint32_t>& fired,
                    const std::vector<std::uint32_t>& served, bool action) {
    const int countdown = machine_.pointed(kEndCountdown);
    machine_.tick(kStepTicks);
    ticks_ += kStepTicks;
    for (int side = 0; side < 2 && !units_.empty(); ++side)
        if (!tally_[side].first_outpost && machine_.variable(kRedOutposts + side)) tally_[side].first_outpost = ticks_;
    if (countdown > 0 && machine_.pointed(kEndCountdown) == 0 && outcome_ == Outcome::Running)
        // In Precinct Assault the program's result screen reads the two the other way round (it raises the level when
        // they differ): the load script of the opponent sets the goal to 1, and reaching the red base sets 16 to 1.
        outcome_ = (machine_.variable(kDone) == machine_.variable(kNeeded)) != (machine_.variable(kTwoSides) == 1)
                       ? Outcome::Won
                       : Outcome::Lost;
    timers();
    self_use(player);
    for (const Hit& hit : hits)
        run(hit.actor, kOnHit, hit.destroyed, hit.by ? static_cast<int>(file_number(hit.by)) : player_);
    for (const std::uint32_t actor : fired)
        if (!(flags_of(actor) & kUsesItself)) run(actor, kOnUse, 0, player_);
    for (const std::uint32_t actor : served)
        if (!(flags_of(actor) & kUsesItself)) run(actor, kOnUse, 0, player_);
    for (const std::uint32_t actor : destroyed) {
        lost(actor);
        removed(actor, 1);
    }
    const std::vector<std::uint32_t> left = enemies_->take_left();
    for (const std::uint32_t actor : left) this->gone(actor, 1, world);
    const std::vector<Taken> turrets = enemies_->take_over(*scene_, *combat_, player, action);
    for (const Taken& t : turrets) taken(t);
    const bool gone = boxes(player, world, action);
    const bool delivered = deliver(world);
    return std::exchange(changed_, false) || delivered || gone || !turrets.empty() || !left.empty();
}

}  // namespace fcop

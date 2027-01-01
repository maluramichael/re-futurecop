// What the messages of a script do to the actors. The numbers and their effects are read from the original program,
// docs/formate.md lists them and those without one.
#include <algorithm>
#include <iterator>

#include "sim/triggers.h"

namespace fcop {
namespace {

constexpr int kMarkClass = 35, kStagedClass = 30, kPropClass = 11, kFloorClass = 12, kBoxClass = 95;
constexpr int kToGroup = 0x39, kToTeam = 0x3A;
constexpr int kLastActorClass = 38;
constexpr int kDeadly = 1 << 24;  // more hit points than anybody has
constexpr std::size_t kGroupField = 9, kRadarField = 10, kMarkFlags = 20, kMarkColours = 24;
// Flags of an actor's body.
constexpr std::uint32_t kShielded = 0x1000080, kNoTargetNow = 0x20000;

// The messages.
constexpr int kHunt = 2, kGoToNode = 7, kGoOrStop = 19, kSwitchWeapons = 30, kPopUp = 85, kPopUpPace = 86, kStage = 46,
              kAnimate = 50, kAttach = 100, kDetach = 101, kDamage = 60, kRemove = 61, kRadar = 62, kShield = 63,
              kNoTargetFlag = 64, kHitPoints = 65, kMark = 75, kSlide = 80, kLift = 82, kSelectView = 97,
              kHundreds = 56, kField = 110, kSpeed = 22, kTargetFirst = 31, kTargetLast = 35, kWeapon = 38, kStill = 45,
              kRunFrom = 51, kStopAt = 52, kSound = 57, kContact = 58, kTouch = 59, kShow = 69, kHalt = 83,
              kStamp = 103, kSpawnerSwitch = 70, kShiftTexture = 68, kMarkColour = 76, kTeam = 67;
// Only contact triggers hear these: whom they wait for, how they know them, off and on.
constexpr int kContactValue = 120, kContactMatch = 121, kContactSwitch = 122;
// What the enemies hear besides kGoOrStop.
constexpr int kEnemyOrders[] = {
    kHunt,  kGoToNode,    kSwitchWeapons,   kPopUp,           kPopUpPace,       kSpeed,     kWeapon,
    kStill, kTargetFirst, kTargetFirst + 1, kTargetFirst + 2, kTargetFirst + 3, kTargetLast};

// The turrets that stand. Program: they know the messages 41 to 46 and those of their weapons (0x41c830), no path's.
bool stands(int kind) {
    return kind == 6 || kind == 8 || kind == 30 || kind == 33 || kind == 36;
}

const char* receiver(int op) {
    return op == kToGroup ? "group " : op == kToTeam ? "team " : "";
}

// What one of its targets gets of a message.
struct Order {
    std::uint32_t target = 0;
    int message = 0, value = 0;
};

// The model of the body becomes the one of slot 0, 2, 3 or 4.
bool stage(Scene& scene, const Actor& actor, const Order& o, World& world) {
    if (actor.kind != kStagedClass || o.value < 0 || o.value > 3) return false;
    const std::size_t slot = o.value ? static_cast<std::size_t>(o.value) + 1 : 0;
    if (slot >= actor.slots.size() || actor.slots[slot].type != "Cobj") return false;
    const std::uint32_t model = actor.slots[slot].number;
    if (!scene.models.count(model)) return false;
    const auto staged = [&](std::uint32_t number) {
        for (const std::size_t s : {0, 2, 3, 4})
            if (s < actor.slots.size() && actor.slots[s].type == "Cobj" && actor.slots[s].number == number) return true;
        return false;
    };
    for (Instance& i : scene.instances)
        if (i.actor == o.target && staged(i.model)) {
            world.exchange(o.target, i.model, model, scene.models.at(model), i.place);
            i.model = model;
        }
    return true;
}

// clock: pointed variable 0, in ticks of 1/300 s.
bool animate(Scene& scene, const Order& o, Body* body, int clock) {
    bool found = false;
    for (Instance& i : scene.instances) {
        if (i.actor != o.target || o.value < 0) continue;
        if (static_cast<std::size_t>(o.value) >= scene.models.at(i.model).tracks.size()) continue;
        i.track = o.value;
        i.still = -1;
        i.since = clock / 300.0f;
        // vermutet: what takes no hit anyway and has opened, as the dome over the cannon, stops no shot.
        if (body && (body->vitals.flags & kNoDirectDamage)) body->open = o.value > 0;
        found = true;
    }
    return found;
}

// Runs on from a frame, or stops at it.
bool set_frame(Scene& scene, const Order& o, int clock) {
    bool found = false;
    for (Instance& i : scene.instances) {
        if (i.actor != o.target) continue;
        const Model& model = scene.models.at(i.model);
        if (static_cast<std::size_t>(i.track) >= model.tracks.size() || o.value >= model.frames) continue;
        const Track& t = model.tracks[i.track];
        i.still = o.message == kStopAt ? o.value : -1;
        // It goes on as if it had reached this frame by itself.
        i.since = clock / 300.0f - std::abs(o.value - t.from) * (t.frame_time / 300.0f);
        found = true;
    }
    return found;
}

void touch_or_show(Scene& scene, Actor& actor, Body* body, const Order& o) {
    const bool show = o.message == kShow;
    const std::uint32_t bit = show ? kUnseen : kUntouched;
    if (body) body->vitals.flags = o.value ? body->vitals.flags & ~bit : body->vitals.flags | bit;
    // The stations look at the flags of their record.
    if (!actor.fields.empty())
        actor.fields[0] = static_cast<std::uint8_t>(o.value ? actor.fields[0] & ~bit : actor.fields[0] | bit);
    if (show)
        for (Instance& i : scene.instances)
            if (i.actor == o.target) i.hidden = o.value == 0;
}

// The mark is value / 8, its new flags the rest: three bits a mark.
bool mark(Actor& actor, int value) {
    const int which = value >> 3;
    if (actor.kind != kMarkClass || which > 7 || actor.fields.size() < kMarkFlags + 4) return false;
    std::uint32_t bits = static_cast<std::uint32_t>(actor.i32(kMarkFlags));
    bits = (bits & ~(7u << (3 * which))) | (static_cast<std::uint32_t>(value & 7) << (3 * which));
    for (int i = 0; i < 4; ++i) actor.fields[kMarkFlags + i] = static_cast<std::uint8_t>(bits >> (8 * i));
    return true;
}

// The mark is value / 32, its new colour the rest.
bool mark_colour(Actor& actor, int value) {
    const std::size_t at = kMarkColours + (value >> 5);
    if (actor.kind != kMarkClass || (value >> 5) > 7 || actor.fields.size() <= at) return false;
    actor.fields[at] = static_cast<std::uint8_t>((actor.fields[at] & 0xE0) | (value & 0x1F));
    return true;
}

// Program: the model is drawn with its texture moved down by value: the lamps of an outpost in the colour of its side.
bool shift_texture(Scene& scene, std::uint32_t target, int value) {
    bool found = false;
    for (Instance& i : scene.instances)
        if (i.actor == target) {
            i.shift = {0, value};
            found = true;
        }
    return found;
}

}  // namespace

// Everybody the message is for who is still there: the actor of the number, the copies of a spawner, or all of a
// group or a team, which the player belongs to as well.
std::vector<std::uint32_t> Triggers::targets(const Message& m) const {
    const std::uint32_t to = static_cast<std::uint32_t>(m.to);
    std::vector<std::uint32_t> out;
    const auto add = [&](std::uint32_t actor) {
        const Body* body = combat_->body(actor);
        if (!gone_.count(actor) && (!body || body->alive)) out.push_back(actor);
    };
    const auto in_team = [&](std::uint32_t actor, const Actor& a) {
        const Body* body = combat_->body(actor);
        return (body ? body->vitals : vitals(a)).team == m.to;
    };
    for (const Actor& a : scene_->actors) {
        if (m.op == kToTeam) {
            // Behind class 38 come effects, scenery and definitions, which have no team.
            if (a.kind > kLastActorClass || (!a.spawner && !in_team(a.number, a))) continue;
        } else if (m.op == kToGroup ? static_cast<std::uint32_t>(a.u8(kGroupField)) != to : a.number != (to & 0xFFFF)) {
            continue;
        }
        if (!a.spawner) {
            add(a.number);
            continue;
        }
        for (const Enemy& e : enemies_->all()) {
            if ((e.actor & 0xFFFF) != a.number) continue;
            if (m.op == kToTeam ? in_team(e.actor, a) : m.op == kToGroup || to <= 0xFFFF || e.actor == to) add(e.actor);
        }
    }
    return out;
}

// An actor leaves the mission: what is drawn, hit and walked on goes. A negative argument runs no removal script.
void Triggers::gone(std::uint32_t actor, int argument, World& world) {
    const auto drop = [actor](auto& list) {
        list.erase(std::remove_if(list.begin(), list.end(), [actor](const auto& x) { return x.actor == actor; }),
                   list.end());
    };
    drop(scene_->instances);
    drop(scene_->decals);
    drop(scene_->screens);
    for (Box& box : boxes_)
        if (box.at.actor == actor) box.used = true;
    if (combat_->take_out(actor, world)) lost(actor);
    world.remove(actor);
    fields_->remove(actor);
    gone_.insert(actor);
    if (argument >= 0) removed(actor, argument);
}

bool Triggers::contact(std::uint32_t target, int message, int value) {
    bool found = false;
    for (Box& box : boxes_) {
        if (!box.at.match || box.at.actor != target) continue;
        found = true;
        if (message == kContactValue)
            box.at.who = value;
        else if (message == kContactMatch)
            box.at.match = value ? value : -1;  // 0 would make a box of it
        else
            box.on = value != 0;
        if (message == kContactSwitch && value && (box.at.flags & kContactRunsOnSwitch)) run(target, kOnUse, 0, -1);
    }
    return found;
}

bool Triggers::damage(std::uint32_t target, int value, Body* body, World& world) {
    if (static_cast<int>(target) == player_) {
        combat_->hurt_player(value < 2 ? kDeadly : value);
    } else if (body) {
        // Shield and all: 0 and 1 destroy, more is damage.
        body->vitals.flags &= ~kShielded;
        combat_->damage(target, value < 2 ? body->vitals.hit_points + 1 : value, world);
    } else if (value < 2) {
        gone(target, 1, world);  // scenery, decals, boxes: nothing to hurt
        return true;
    }
    return false;
}

bool Triggers::apply(std::uint32_t target, int message, int value, World& world, bool& changed) {
    const auto actor = std::find_if(scene_->actors.begin(), scene_->actors.end(),
                                    [target](const Actor& a) { return a.number == (target & 0xFFFF); });
    Body* body = combat_->edit(target);
    const Order order{target, message, value};
    const auto flag = [&](std::uint32_t bits) {
        if (!body) return false;
        if (value)
            body->vitals.flags |= bits;
        else
            body->vitals.flags &= ~bits;
        return true;
    };
    if (std::find(std::begin(kEnemyOrders), std::end(kEnemyOrders), message) != std::end(kEnemyOrders))
        return enemies_->order(target, message, value);
    switch (message) {
        case kContactValue:
        case kContactMatch:
        case kContactSwitch:
            return contact(target, message, value);
        case kSelectView:
            if (static_cast<int>(target) != player_) return false;
            view_ = value;
            return true;
        case kGoOrStop:
            // Mission 4 sends it to a prop and a trigger box as well, mission 8 to a turret (113), which have nowhere
            // to go in the original either.
            if (actor->kind == kPropClass || actor->kind == kFloorClass || actor->kind == kBoxClass ||
                stands(actor->kind))
                return true;
            return enemies_->order(target, message, value);
        case kSlide:
        case kLift:
        case kHalt:
            return movers_->order(*scene_, world, *combat_, target, message, value);
        case kDamage:
            if (damage(target, value, body, world)) changed = true;
            return true;
        case kRemove:
            gone(target, value == 1 ? -1 : 0, world);
            changed = true;
            return true;
        case kStage:
            if (!stage(*scene_, *actor, order, world)) return false;
            changed = true;
            return true;
        case kAnimate:
            return animate(*scene_, order, body, machine_.pointed(0));
        case kRunFrom:
        case kStopAt:
            return set_frame(*scene_, order, machine_.pointed(0));
        case kSound:
            sounds_[target] = value;
            return true;
        case kSpawnerSwitch:
            // Sent to the number of a spawner as to an actor it reaches the copies only. The original's have no use
            // for it, and the spawner does not hear it.
            return actor->spawner;
        case kContact:
            if (body) body->contact = value;
            for (Box& box : boxes_)
                if (box.at.match && box.at.actor == target) box.at.hurts = value;
            return true;
        case kTouch:
        case kShow:
            touch_or_show(*scene_, *actor, body, order);
            changed = true;
            return true;
        case kStamp:
            // Sent to the stampers of mission 3 only. The original has no use for it there either.
            return actor->kind == kPropClass;
        case kAttach:
            attached_.insert({target, value});
            return true;
        case kDetach:
            attached_.erase({target, value});
            return true;
        case kRadar:
            if (actor->fields.size() <= kRadarField) return false;
            actor->fields[kRadarField] = static_cast<std::uint8_t>(value);
            changed = true;
            return true;
        case kTeam:
            // Program: the byte of the team. Mission 7 turns a friendly vehicle with it.
            if (body) body->vitals.team = value;
            return body != nullptr;
        case kShield:
            return flag(kShielded);
        case kNoTargetFlag:
            return flag(kNoTargetNow);
        case kHitPoints:
            if (body) body->vitals.hit_points = value;
            return body != nullptr;
        case kHundreds:
            return combat_->set_hit_points(target, value * 100);
        case kField:
            return fields_->order(target, value);
        case kMark:
            if (!mark(*actor, value)) return false;
            changed = true;
            return true;
        case kMarkColour:
            if (!mark_colour(*actor, value)) return false;
            changed = true;
            return true;
        case kShiftTexture:
            if (!shift_texture(*scene_, target, value)) return false;
            changed = true;
            return true;
        default:
            return false;
    }
}

bool Triggers::deliver(World& world) {
    std::vector<Message> now;
    now.swap(queue_);  // what these set off waits for the next step
    bool changed = false;
    for (const Message& m : now) {
        const std::vector<std::uint32_t> to = targets(m);
        if (to.empty()) {
            report("message " + std::to_string(m.message) + " to " + receiver(m.op) + std::to_string(m.to) +
                   ": nobody there");
            continue;
        }
        bool applied = false;
        for (const std::uint32_t target : to) applied = apply(target, m.message, m.value, world, changed) || applied;
        if (applied)
            report("message " + std::to_string(m.message) + " value " + std::to_string(m.value) + " to " +
                   receiver(m.op) + std::to_string(m.to));
        else
            this->message(m.op, m.to, m.message, m.value);
    }
    return changed;
}

}  // namespace fcop

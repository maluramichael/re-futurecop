#include "sim/supplies.h"
#include "core/octagonal.h"
#include "core/sim_math.h"

#include <algorithm>
#include <cmath>

namespace fcop {
namespace {

constexpr int kServeTicks = 400;
// Of effect 200 (second bank of Csfx), which the original makes on the walker it serves.
constexpr int kRechargeSound = 33;
constexpr std::size_t kRestTrack = 0, kOpeningTrack = 1, kOpenTrack = 2, kClosingTrack = 3;

int station_frame(const Station& s, const Model& model) {
    using S = Station::State;
    const std::size_t track = s.state == S::Opening                         ? kOpeningTrack
                              : s.state == S::Open || s.state == S::Serving ? kOpenTrack
                              : s.state == S::Closing                       ? kClosingTrack
                                                                            : kRestTrack;
    return frame_at(model, track, s.ticks / 300.0f);
}

// FCopLAPD.exe 0x41ee70: check the ground distance first, then combine it with the height difference.
bool in_reach(const Station& s, const Model& model, const Player& player) {
    const FrameBound* box = frame_bound(model, station_frame(s, model));
    if (!box) return false;
    const float reach = player.radius + (s.state == Station::State::Closed ? s.def.opens_at : box->radius);
    const Vec3 at = apply(s.body.place, box->centre);
    const Vec3 middle = player.model_middle();
    const float ground = octagonal(at.x - middle.x, at.z - middle.z);
    return ground < reach && octagonal(ground, at.y - middle.y) < reach;
}

// How long a track of the model runs, in ticks.
int length(const Model& model, std::size_t track) {
    if (track >= model.tracks.size()) return 0;
    const Track& t = model.tracks[track];
    return (std::abs(t.to - t.from) + 1) * static_cast<int>(t.frame_time);
}

}  // namespace

Supplies::Supplies(Scene& scene) {
    for (const Actor& a : scene.actors) {
        StationDef station;
        ItemDef item;
        const bool is_station = station_def(a, station);
        if (!is_station && (a.disabled || !item_def(a, item))) continue;
        // The body comes first, what a station shows inside after it.
        std::vector<Instance> parts;
        for (const Instance& i : a.disabled ? scene.waiting : scene.instances)
            if (i.actor == a.number) parts.push_back(i);
        if (parts.empty()) continue;
        if (is_station) {
            Station s;
            s.actor = a.number;
            s.def = station;
            s.body = parts.front();
            if (parts.size() > 1) {
                s.item = parts[1].model;
                s.has_item = true;
            }
            stations_.push_back(s);
        } else {
            items_.push_back({a.number, item, parts.front(), a.spawn_every});
        }
    }
    const auto taken = [this](const Instance& i) {
        return std::any_of(stations_.begin(), stations_.end(), [&](const Station& s) { return s.actor == i.actor; }) ||
               std::any_of(items_.begin(), items_.end(), [&](const Item& t) { return t.actor == i.actor; });
    };
    auto& all = scene.instances;
    all.erase(std::remove_if(all.begin(), all.end(), taken), all.end());
}

bool Supplies::serving() const {
    return std::any_of(stations_.begin(), stations_.end(),
                       [](const Station& s) { return s.state == Station::State::Serving; });
}

std::vector<std::uint32_t> Supplies::take_served() {
    std::vector<std::uint32_t> out;
    out.swap(served_);
    return out;
}

void Supplies::step(const Scene& scene, unsigned buttons, Player& player, Combat& combat) {
    const unsigned pressed = buttons & ~last_;
    last_ = buttons;
    ticks_ += kStepTicks;
    const bool alive = player.state != State::Dead;
    for (Station& s : stations_) {
        using S = Station::State;
        const Model& model = scene.models.at(s.body.model);
        const auto enter = [&s](S state) {
            s.state = state;
            s.ticks = 0;
        };
        s.ticks += kStepTicks;
        // A script shows a hidden one and lets it be touched.
        const auto a = std::find_if(scene.actors.begin(), scene.actors.end(),
                                    [&s](const Actor& actor) { return actor.number == s.actor; });
        std::uint32_t flags = a == scene.actors.end() ? 0 : vitals(*a).flags;
        // One of a spawner is not there until a script sets that off (Triggers::arrive).
        if (a != scene.actors.end() && a->disabled) flags |= kUnseen | kUntouched;
        s.body.hidden = (flags & kUnseen) != 0;
        switch (s.state) {
            case S::Closed:
                if (alive && !(flags & kUntouched) && in_reach(s, model, player)) enter(S::Opening);
                break;
            case S::Opening:
                if (s.ticks >= length(model, kOpeningTrack)) enter(S::Open);
                break;
            case S::Open:
                if (alive && (pressed & kAction) && !serving() && in_reach(s, model, player)) {
                    combat.give(s.def.effects, s.def.amount, player);
                    combat.sound({player.x, player.y, player.z}, kRechargeSound);
                    enter(S::Serving);
                    served_.push_back(s.actor);
                }
                break;
            case S::Serving:
                if (s.ticks >= kServeTicks) enter(S::Closing);
                break;
            case S::Closing:
                if (s.ticks >= length(model, kClosingTrack)) enter(S::Spent);
                break;
            case S::Spent:
                if (s.def.respawn >= 0 && s.ticks >= s.def.respawn) enter(S::Closed);
                break;
        }
    }
    for (Item& t : items_) {
        if (t.gone > 0) {
            t.gone = std::max(0, t.gone - kStepTicks);
            if (t.gone == 0) t.gone = -1;
        }
        const Vec3& at = t.body.place.t;
        if (t.gone >= 0 || !alive || std::abs(player.x - at.x) > t.def.east ||
            std::abs(player.z - at.z) > t.def.south || std::abs(player.y - at.y) > t.def.up)
            continue;
        combat.give(t.def.effects, -1, player);
        t.gone = t.respawn;
    }
}

void Supplies::draw(SceneMesh& out, const Scene& scene, float time, const Camera& eye) const {
    constexpr float kBam = 2 * 3.14159265f / kTurn;
    for (const Station& s : stations_) {
        if (s.body.hidden) continue;
        using S = Station::State;
        const Model& model = scene.models.at(s.body.model);
        const int frame = station_frame(s, model);
        add_frame(out, model, s.body.place, frame, time, eye);
        if (!s.has_item || (s.state != S::Open && s.state != S::Serving)) continue;
        // What is inside turns slowly, a boost fast and the other way round.
        const bool boost = (s.def.effects & (kPowerGun | kPowerHeavy | kPowerSpecial)) != 0;
        const float turned =
            sim_math::atan2(s.body.place.m[0][2], s.body.place.m[0][0]) + ticks_ * (boost ? -16 : 4) * kBam;
        const Transform on_top = stand(apply(s.body.place, top_of(model, 0, frame)), turned);
        add_model(out, scene.models.at(s.item), on_top, time, eye);
    }
    for (const Item& t : items_) {
        if (t.gone >= 0) continue;
        const float turned = sim_math::atan2(t.body.place.m[0][2], t.body.place.m[0][0]) + ticks_ * t.def.spin * kBam;
        add_model(out, scene.models.at(t.body.model), stand(t.body.place.t, turned), time, eye);
    }
}

}  // namespace fcop

#include "sim/enemies.h"

#include <algorithm>
#include <cmath>

#include "sim/enemies_parts.h"

namespace fcop {

namespace enemies_parts {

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

}  // namespace enemies_parts

using namespace enemies_parts;

namespace {

// What the animation reports: its end, and the markers of its frames.
constexpr unsigned kEnded = 1, kMayShoot = 2, kShotNow = 4;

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

}  // namespace

void PopUp::enter(Hide next, int ticks) {
    state = next;
    timer = ticks;
    playing = track[static_cast<int>(next)];
    elapsed = 0;
    fresh = next == Hide::Up;
    sounds = (flags & kSoundsMoving) && (next == Hide::Rising || next == Hide::Ducking);
}

// The states of class 27 as the program runs them. A gun reloads only while it is asked: hidden once the wait is over,
// out at the frames of the animation that carry marker 1. Marker 2 of the firing animation lets the shot go.
void Enemies::peek(Enemy& e, Scene& scene, Combat& combat, Player& player, World& world) {
    PopUp& p = e.popup;
    if (!((p.flags & kForScript) && p.timer > 0)) {
        p.timer -= kStepTicks;
        if (p.timer <= 0) next_hide(e, combat, player, world);
    }
    play_hide(e, combat, player, world);
    const float out = p.travel ? static_cast<float>(p.moved) / p.travel : 0.0f;
    e.at = {p.hidden.x + p.offset.x * out, p.hidden.y + p.offset.y * out, p.hidden.z + p.offset.z * out};
    if (p.sounds) combat.sound(combat.body(e.actor)->centre(), p.sound);
    p.sounds = false;
    for (Instance& i : scene.instances)
        if (i.actor == e.actor) show(scene, i, p, ticks_);
}

// A wait of up to half as long again, unless the flag asks for the exact one.
int Enemies::hide_wait(const PopUp& p, int ticks) {
    if ((p.flags & kExactWaits) || ticks < 2) return ticks;
    return ticks + static_cast<int>((random() >> 16) % static_cast<unsigned>(ticks / 2));
}

// Every gun is asked, so that each one reloads.
bool Enemies::asked(Enemy& e, const Combat& combat, const Player& player, const World& world) {
    bool any = false;
    for (EnemyWeapon& w : e.weapons) {
        const auto flags = w.block.flags;
        // Program (0x41d510): hidden, the sectors of the gun (1, 2, 4) do not count; it comes out for who it sees
        // and turns then.
        if (e.popup.state == Hide::Down) w.block.flags &= ~7;
        if (w.seen) {
            Sight s = sight(e, w, w.target, combat, player, world);
            if (ready(e, w, s)) any = true;
        }
        w.block.flags = flags;
    }
    return any;
}

// The wait of the state is over.
void Enemies::next_hide(Enemy& e, const Combat& combat, const Player& player, const World& world) {
    PopUp& p = e.popup;
    const bool animated = p.tracks && !p.tracks->empty();
    switch (p.state) {
        case Hide::Down: {
            if (!asked(e, combat, player, world)) {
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
            p.enter(Hide::Up, hide_wait(p, p.up));
            break;
        case Hide::Up:
            // A shot is finished first.
            if (!animated || p.playing != p.fire) p.enter(Hide::Ducking, kMoving);
            break;
        case Hide::Ducking:
            p.enter(Hide::Down, hide_wait(p, p.down));
            break;
    }
}

// One step of the state: its animation, how far out it is, and the shots of the firing animation.
void Enemies::play_hide(Enemy& e, Combat& combat, Player& player, World& world) {
    PopUp& p = e.popup;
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
            if ((events & kMayShoot) && p.timer > 0 && p.playing != p.fire && asked(e, combat, player, world)) {
                p.playing = p.fire;
                p.elapsed = 0;
                p.fresh = true;
            }
            if (events & kShotNow) fire_shots(e, combat, player, world);
            break;
        }
    }
}

// Marker 2 of the firing animation: the guns that see somebody and are loaded.
void Enemies::fire_shots(Enemy& e, Combat& combat, Player& player, World& world) {
    for (EnemyWeapon& w : e.weapons) {
        if (!w.seen || w.burst <= 0 || w.timer < w.stats.delay) continue;
        Sight s = sight(e, w, w.target, combat, player, world);
        scatter(w, s);
        if (aimed(e, w, s))
            fire(e, w, s, combat, player, world);
        else
            hold_back(w);
    }
}

// Dying starts where it stands, by one of the ways its data gives.
void Enemies::fall(Enemy& e, bool shocked, Scene& scene) {
    if (e.flight.on) return start_crash(e);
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

}  // namespace fcop

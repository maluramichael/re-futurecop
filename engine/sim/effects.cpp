#include "sim/effects.h"

#include <algorithm>
#include <cmath>

#include "data/scene_parts.h"
#include "sim/combat_math.h"
#include "sim/player.h"

namespace fcop {
namespace {

constexpr float kSeconds = kStepTicks / 300.0f;
constexpr std::size_t kMostParticles = 700, kMostLater = 200;  // program: 700 points of showers
constexpr std::size_t kMostArcs = 64, kMostHalos = 64, kMostDiscs = 200, kMostRipples = 200;
// A ring with a positive acceleration never grows slower than this (program: 4096, cells per second).
constexpr float kSlowestRipple = 4096 / 512.0f * 300 / 256;
constexpr float kHalfBody = 0.5f;                          // of what has no model, the program's own value
constexpr int kDeepest = 12;                               // chains of the CD go nine deep
constexpr std::size_t kMostTrails = 64, kMostPoints = 40;  // the program's pool of one glow
// What the program shows for a soldier torn apart whose table names nothing, and for the electric death.
constexpr int kPlainBlast = 0x5b, kElectricDeath = 0xd2;
constexpr float kShortest = 0.1f, kTurnAround = 2 * 3.14159265f;
constexpr float kThinnest = 2 * 40 / 512.0f;  // the program draws no sprite narrower

// Program: a size of 0 is the radius of the model of whoever it is about, below 0 that many times it.
float sized(float size, float source) {
    return size > 0 ? size : (size < 0 ? -size : 1) * (source > 0 ? source : kHalfBody);
}

// One step of a point of a ribbon.
void advance(Trail::Point& p, const EffectDef& look) {
    p.age += kSeconds;
    p.way.y += look.lift * kSeconds;
    p.at = {p.at.x + p.way.x * kSeconds, p.at.y + p.way.y * kSeconds, p.at.z + p.way.z * kSeconds};
}

// Where an effect of this definition stands when it is made at a place.
Vec3 raised(const Vec3& at, const EffectDef* look) {
    return {at.x, at.y + look->raise, at.z};
}

}  // namespace

// Program (UpdateGlows 0x449430, stepping 0x4498d0): each step a channel gains (end - start) * 4096 / duration * 8 >> 8
// up to its end, the next colour begins once all three are there; a stage shorter than 16 changes nothing and lasts one
// step. After the third it is gone.
Glow glow_at(const EffectDef& d, float age) {
    const std::uint32_t colors[4] = {d.from, d.to, d.last, 0};
    std::uint32_t color = d.from;
    int stage = 0;
    for (long steps = std::lround(age / kSeconds); steps > 0 && stage < 3; --steps) {
        const int duration = static_cast<int>(std::lround(d.stages[stage] * 4800));
        std::uint32_t next = 0;
        bool there = true;
        for (int shift = 0; shift < 24; shift += 8) {
            const int start = colors[stage] >> shift & 255, end = colors[stage + 1] >> shift & 255;
            int now = color >> shift & 255;
            const int gain = duration < 16 ? 0 : ((end - start) * 4096 / duration * kStepTicks) >> 8;
            if (gain) {
                now = gain > 0 ? std::min(now + gain, end) : std::max(now + gain, end);
                there = there && now == end;
            }
            next |= static_cast<std::uint32_t>(now) << shift;
        }
        color = next;
        if (there && ++stage < 3) color = colors[stage];
    }
    return {0xFF000000u | color, stage >= 3};
}

std::uint32_t mix(std::uint32_t from, std::uint32_t to, float t) {
    std::uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const float a = static_cast<float>((from >> shift) & 255), b = static_cast<float>((to >> shift) & 255);
        out |= static_cast<std::uint32_t>(a + (b - a) * t) << shift;
    }
    return out;
}

float Effects::random() {
    seed_ = seed_ * 1103515245u + 12345u;
    return static_cast<float>((seed_ >> 16) & 0x7FFF) / 32767.0f;
}

void Effects::sound(int code, const Vec3& at, bool player) {
    if (!code) return;
    if (const SoundEntry* s = data_.sound(code, player)) sounds_.push_back({code, s->wave, s->most, at});
}

void Effects::play(const EffectEvent& e) {
    sound(e.sound, e.at, e.player);
    if (e.drops)
        later_.erase(std::remove_if(later_.begin(), later_.end(),
                                    [&e](const Later& l) { return l.from.shot == e.drops && !l.from.hung; }),
                     later_.end());
    if (e.column >= 0)
        show_table(e);
    else
        spawn(
            e.bank, e.effect, e.at, e.player, 0,
            {e.shot, e.alone, 0, e.radius > 0 ? e.radius : e.half, e.way, {}, false, e.half, e.body, false, e.points});
}

// Program: every kind of damage the actor took shows the effect of its group, group 0 steps in when none of them names
// one. Without a table an actor goes quietly, only a soldier torn apart has a blast of its own.
void Effects::show_table(const EffectEvent& e) {
    const auto found = data_.damage.find(e.table);
    const DamageTable t = found == data_.damage.end() ? DamageTable{} : found->second;
    const auto show = [&](int effect) {
        spawn(e.bank, effect, e.at, e.player, 0,
              {e.shot,
               e.alone,
               0,
               e.radius > 0 ? e.radius : e.half,
               e.way,
               {},
               false,
               e.half,
               e.body,
               false,
               {},
               255,
               e.away});
        return effect != 0;
    };
    if (e.effect && (e.column == 0 || e.column == kFalls)) {
        show(e.effect);
    } else if (e.column == kTorn) {
        show(t.torn ? t.torn : kPlainBlast);
    } else if (e.column == kFalls) {
        show(t.falls);
    } else if (e.column == kShocked) {
        show(kElectricDeath);
    } else {
        const int column = e.column & 3;
        bool shown = false;
        for (int group = 1; group < kDamageGroups; ++group)
            if (e.kinds >> group & 1) shown |= show(t.effect[group][column]);
        if (!shown) show(!column && t.either && random() < 0.5f ? t.falls : t.effect[0][column]);
    }
}

void Effects::follow(std::uint32_t shot, const Vec3& at, const Vec3& way) {
    using combat_math::operator+;
    // ponytail: the offset of what follows keeps its direction while the shot turns, at most a quarter cell.
    for (Arc& a : arcs_)
        if (a.with == shot) a.centre = raised(at + a.off, a.look), a.fed = true;
    for (Later& l : later_)
        if (l.from.shot == shot) l.at = at, l.fed = true;
    for (Halo& h : halos_)
        if (h.with == shot) h.centre = raised(at, h.look), h.fed = true;
    const auto along = [&](auto& list) {
        for (auto& one : list)
            if (one.with == shot) {
                using combat_math::operator+;  // v141 does not look it up in a generic lambda
                if (one.look->follows) one.centre = raised(at + one.off, one.look);
                one.fed = true;
            }
    };
    along(discs_);
    along(ripples_);
    for (Trail& t : trails_) {
        if (t.shot != shot) continue;
        t.fed = true;
        t.head = at;
        const Vec3 step{at.x - t.last.x, at.y - t.last.y, at.z - t.last.z};
        const float far = std::sqrt(step.x * step.x + step.y * step.y + step.z * step.z), gap = t.look->gap;
        using combat_math::operator*;
        const Vec3 back = combat_math::unit(way) * -t.look->speed;
        for (int n = 1; gap * n <= far; ++n) {
            const float part = gap * n / far;
            const Vec3 point{t.last.x + step.x * part, t.last.y + step.y * part, t.last.z + step.z * part};
            t.points.push_back({point, back, 0});
            advance(t.points.back(), *t.look);
        }
        const float made = far >= gap ? std::floor(far / gap) * gap / far : 0;
        t.last = {t.last.x + step.x * made, t.last.y + step.y * made, t.last.z + step.z * made};
        if (t.points.size() > kMostPoints) t.points.erase(t.points.begin(), t.points.end() - kMostPoints);
    }
}

void Effects::hang(std::uint32_t actor, int effect, const Vec3& at, float size, Shape shape) {
    spawn(0, effect, at, false, 0, {kCarried | actor, false, effect, size, {}, std::move(shape)});
}

void Effects::take_down(std::uint32_t actor, int effect) {
    const std::uint32_t with = kCarried | actor;
    const auto found = data_.defs[0].find(effect);
    const EffectDef* look = found == data_.defs[0].end() ? nullptr : &found->second;
    later_.erase(std::remove_if(later_.begin(), later_.end(),
                                [&](const Later& l) { return l.from.shot == with && l.from.hung == effect; }),
                 later_.end());
    halos_.erase(
        std::remove_if(halos_.begin(), halos_.end(), [&](const Halo& h) { return h.with == with && h.look == look; }),
        halos_.end());
    const auto drop = [&](auto& list) {
        list.erase(std::remove_if(list.begin(), list.end(),
                                  [&](const auto& one) { return one.with == with && one.look == look; }),
                   list.end());
    };
    drop(arcs_);
    drop(discs_);
    drop(ripples_);
}

void Effects::later(const Later& next) {
    if (later_.size() < kMostLater) later_.push_back(next);
}

const EffectDef* Effects::look_up(int bank, int effect) const {
    for (const int b : {bank, 1 - bank})
        if (const auto found = data_.defs[b].find(effect); found != data_.defs[b].end()) return &found->second;
    return nullptr;
}

bool Effects::looped(int bank, int effect) const {
    for (int n = 0, at = effect; n < kDeepest; ++n) {
        const EffectDef* const d = look_up(bank, at);
        if (!d || !d->chain || d->chain == at) return false;
        at = d->chain;
        if (at == effect) return true;
    }
    return false;
}

void Effects::spawn(int bank, int effect, const Vec3& place, bool player, int depth, const Source& from) {
    const auto [shot, alone, hung, size, way, shape, copy, below, body, landed, points, named, away] = from;
    if (!effect || depth > kDeepest || bank < 0 || bank >= kEffectBanks) return;
    const EffectDef* const found = look_up(bank, effect);
    if (!found) return;
    // Program: such a loop stops with what made it. A shot is gone as it strikes, so its hit shows none of it.
    if (!hung && !shot && looped(bank, effect)) return;
    const EffectDef& d = *found;
    using combat_math::operator+;
    // Program: a definition that names no point takes that of the effect before it (0x42ca04). A glow stays at the
    // actor itself.
    const int point = d.point != 255 ? d.point : named;
    Vec3 off = point >= 0 && point < 4 ? points.mounts[point] : points.middle;
    if (d.point_turns) off = apply(points.turn, off);
    const Vec3 at = raised(d.kind == 87 ? place : place + off, &d);
    // Program: a shower throws its points again itself, every other effect is made again, with its sound.
    if (!alone && !(copy && d.kind == 94)) sound(d.sound, place, player);
    if (d.kind == 87 && shot && !(shot & kCarried) && d.gap > 0) {
        if (trails_.size() < kMostTrails) {
            Trail t;
            t.shot = shot;
            t.look = &d;
            t.head = t.last = at;
            // Program (UpdateGlows 0x449430): a resting emitter does not go with the shot. The only one is the walker's
            // backblast (glow 79), whose definition turns its points half a turn, against the shot.
            if (d.rests) {
                using combat_math::operator*;
                t.shot = 0, t.lasts = d.lasts, t.floor = at.y;
                t.jet = combat_math::unit(way) * -d.speed;
            }
            t.points.push_back({at, t.jet, 0, random() * kTurnAround});  // the ribbon is there from the start
            t.fed = true;
            trails_.push_back(t);
        }
    } else if (d.kind == 88) {
        if (arcs_.size() < kMostArcs) {
            arcs_.push_back(strike(d, at, shot, [this] { return random(); }, around_, size, shape));
            arcs_.back().off = off;
        }
    } else if (d.kind == 92 && hung && d.swell == 0) {
        if (halos_.size() < kMostHalos) halos_.push_back({&d, shot, at, sized(d.start, size), 0, true});
    } else if (d.kind == 89) {
        // Without an end of its own there is one per actor, however often it repeats.
        if (d.life <= 0)
            discs_.erase(std::remove_if(discs_.begin(), discs_.end(),
                                        [&, with = shot](const Disc& o) { return o.with == with && o.look == &d; }),
                         discs_.end());
        const float turned = d.turned < 0 ? random() : d.turned / 4096.0f;
        if (discs_.size() < kMostDiscs)
            discs_.push_back({&d, shot, at, sized(d.radius, size), 0, turned * kTurnAround, true, off});
    } else if (d.kind == 92) {
        const float radius = sized(d.start, size);
        // Program: the plane is set once, from the angles of the definition, for some from the direction of what made
        // it: an upright ring then stands across that way, a level one lies along it.
        const auto angle = [&](int i) { return d.angle[i] < 0 ? random() * -d.angle[i] : d.angle[i]; };
        float turned = angle(0), tipped = angle(1);
        if (d.faces && (way.x != 0 || way.z != 0)) {
            turned += std::atan2(-way.z, way.x) * 4096 / kTurnAround;
            tipped += std::atan2(way.y, std::hypot(way.x, way.z)) * 4096 / kTurnAround;
        }
        if (ripples_.size() < kMostRipples)
            ripples_.push_back({&d, shot, at, radius, d.swell, turned, tipped, 0, true, off});
    } else if (d.kind == 90) {
        shatter(bank, d, place, depth, from);
    } else {
        // The points of a shower end on the floor under it.
        // ponytail: one floor for the whole burst, the program asks under every point.
        float ground = place.y - (below > 0 ? below : size > 0 ? size : kHalfBody);
        if (d.kind == 94 && around_.ground) {
            const std::vector<float> floors = around_.ground->heights(at.x, at.z);
            float best = -1e9f;
            for (const float f : floors)
                if (f <= at.y) best = std::max(best, f);
            if (best > -1e9f) ground = best;
        }
        for (int n = 0; n < d.count && particles_.size() < kMostParticles; ++n) {
            Particle p;
            p.at = at;
            p.life = std::max(d.life > 0 ? d.life : d.fade, kShortest);
            p.fade = d.kind == 93 && d.fade > 0 ? d.fade : p.life;
            p.size = d.size;
            p.from = d.from;
            p.to = d.to;
            p.sprite = d.sprite;
            const float around = random() * kTurnAround;
            float out = 0, up = 0;
            if (d.kind == 93) {
                if (d.size < 0) p.size = -d.size * (size > 0 ? size : kHalfBody);
                p.grow = d.grow;
                p.lift = d.lift;
                p.spin = d.spin;
                p.dark = d.dark;
                p.level = d.level;
                p.angle = (d.turned < 0 ? random() * -d.turned : d.turned) * kTurnAround / 4096;
                const float steep = d.angle[1] * kTurnAround / 4096;
                out = std::cos(steep) * d.speed;
                up = std::sin(steep) * d.speed;
            } else {
                const float steep = (d.angle[0] + random() * (d.angle[1] - d.angle[0])) * kTurnAround / 4096;
                const float speed = d.speed + random() * (d.rise - d.speed);
                const Vec3 way_out{std::cos(around) * std::cos(steep), std::sin(steep),
                                   std::sin(around) * std::cos(steep)};
                const float start = d.radius < 0 ? -d.radius * random() : d.radius;
                const auto shaken = [this](float most) { return (random() * 2 - 1) * most; };
                p.at = {at.x + way_out.x * start + shaken(d.jitter[1]), at.y + way_out.y * start + shaken(d.jitter[1]),
                        at.z + way_out.z * start + shaken(d.jitter[1])};
                out = speed * std::cos(steep) + shaken(d.jitter[0]);
                up = speed * std::sin(steep) + shaken(d.jitter[0]);
                p.lift = d.lift;
                p.drag = d.drag;
                p.drift = d.drift;
                p.fade = d.fade;
                p.colours = d.shape;
                p.glows = d.glows;
                p.dots = d.dots > 0 ? d.dots : 1 + static_cast<int>(random() * (-d.dots - 0.01f));
                p.floor = ground;
            }
            p.way = {std::cos(around) * out, up, std::sin(around) * out};
            particles_.push_back(p);
        }
    }
    if (alone || copy) return;
    // Program: the repeats. An endless one stops with what made it; at a place that is gone at once, so it shows once.
    constexpr int kAlways = 1 << 30;
    const bool endless = d.again == 0;
    const int times = !endless ? d.again : (hung || shot) ? kAlways : 1;
    if (times > 1)
        later({place,
               effect,
               bank,
               times - 1,
               d.pause,
               d.pause,
               {shot, false, hung, size, way, shape, true, below, body, landed, points, point},
               hung || endless || d.stops || d.beam.ends});
    // Program: with that flag the chain waits for the last repeat, after endless ones it never comes.
    if (!d.chain || d.chain == effect || (d.closes && endless)) return;
    const float delay = d.closes ? d.again * d.pause : d.delay;
    if (delay > 0)
        later({place,
               d.chain,
               bank,
               1,
               delay,
               0,
               {shot, false, hung, size, way, shape, false, below, body, landed, points, point},
               hung || d.beam.ends});
    else
        spawn(bank, d.chain, place, player, depth + 1,
              {shot, false, hung, size, way, shape, false, below, body, landed, points, point});
}

void Effects::step() {
    const auto moved = [](const Vec3& at, const Vec3& way) {
        return Vec3{at.x + way.x * kSeconds, at.y + way.y * kSeconds, at.z + way.z * kSeconds};
    };
    for (Particle& p : particles_) {
        p.age += kSeconds;
        if (p.drag > 0) {
            const float part = std::min(p.drag * kSeconds, 1.0f);
            p.way = {p.way.x * (1 - part), p.way.y + (p.drift - p.way.y) * part, p.way.z * (1 - part)};
        }
        p.way.y += p.lift * kSeconds;
        p.size += p.grow * kSeconds;
        p.angle += p.spin * kSeconds;
        p.at = moved(p.at, p.way);
        if (p.at.y >= p.floor) continue;
        if (p.dots && p.way.y < 0)
            p.age = p.life;
        else if (!p.dots)
            p.at.y = p.floor, p.way = {};
    }
    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.age >= p.life; }),
        particles_.end());
    step_pieces();
    limbs_.erase(std::remove_if(limbs_.begin(), limbs_.end(), [](Limbs& l) { return !step_limbs(l); }), limbs_.end());
    for (Trail& t : trails_) {
        if (!t.fed) t.shot = 0;
        t.fed = false;
        // Program: points are made before they all move. The resting emitter counts its time down first, so the
        // backblast has only one.
        if (t.look->rests) {
            t.age += kSeconds;
            const Vec3 newest = t.points.empty() ? t.head : t.points.back().at;
            if (t.age < t.lasts && !t.points.empty() &&
                std::hypot(t.head.x - newest.x, t.head.y - newest.y, t.head.z - newest.z) >= t.look->gap)
                t.points.push_back({t.head, t.jet, 0, random() * kTurnAround});
        } else if (t.age < t.lasts) {
            t.age += kSeconds;
            t.way.y -= t.fall * kSeconds;
            t.head = moved(t.head, t.way);
            if (t.head.y < t.floor) t.head.y = t.floor, t.way = {}, t.fall = 0;
            // Program: the next one is made when the newest is the gap away, so a piece at rest burns upward.
            const Vec3 newest = t.points.empty() ? t.head : t.points.back().at;
            if (t.points.empty() ||
                std::hypot(t.head.x - newest.x, t.head.y - newest.y, t.head.z - newest.z) >= t.look->gap)
                t.points.push_back({t.head, t.jet, 0, random() * kTurnAround});
        }
        for (Trail::Point& p : t.points) advance(p, *t.look);
        t.points.erase(std::remove_if(t.points.begin(), t.points.end(),
                                      [&t](const Trail::Point& p) { return glow_at(*t.look, p.age).over; }),
                       t.points.end());
    }
    trails_.erase(std::remove_if(trails_.begin(), trails_.end(),
                                 [](const Trail& t) { return !t.shot && t.points.empty() && t.age >= t.lasts; }),
                  trails_.end());
    const Chance chance = [this] { return random(); };
    arcs_.erase(std::remove_if(arcs_.begin(), arcs_.end(), [&](Arc& a) { return !step_arc(a, chance, around_); }),
                arcs_.end());
    halos_.erase(std::remove_if(halos_.begin(), halos_.end(), [](const Halo& h) { return !h.fed; }), halos_.end());
    for (Halo& h : halos_) h.ticks += kStepTicks, h.fed = false;
    discs_.erase(std::remove_if(discs_.begin(), discs_.end(),
                                [](Disc& o) {
                                    const bool gone = o.with && !o.fed;
                                    const float life = o.look->life;
                                    o.age += kSeconds;
                                    o.fed = false;
                                    if (life <= 0) return !o.with || gone;
                                    return o.age >= life || (gone && o.look->ends);
                                }),
                 discs_.end());
    ripples_.erase(std::remove_if(ripples_.begin(), ripples_.end(),
                                  [](Ripple& w) {
                                      const EffectDef& d = *w.look;
                                      const bool gone = w.with && !w.fed;
                                      w.fed = false;
                                      w.ticks += kStepTicks;
                                      if (d.accel > 0) w.swell = std::max(w.swell - d.accel * kSeconds, kSlowestRipple);
                                      w.radius += w.swell * kSeconds;
                                      if (gone && d.ends) return true;
                                      if (d.end > 0 && w.radius >= d.end) return true;
                                      return d.fade > 0 ? w.ticks >= d.fade * 300 : !w.with || gone;
                                  }),
                   ripples_.end());
    // spawn() may add to the list while it is walked.
    std::vector<Later> waiting;
    waiting.swap(later_);
    for (Later& l : waiting) {
        if (l.from.shot && !l.fed && l.ends) continue;
        l.fed = false;
        l.wait -= kSeconds;
        if (l.wait > 0) {
            later_.push_back(l);
            continue;
        }
        spawn(l.bank, l.effect, l.at, false, 1, l.from);
        if (--l.left > 0) {
            l.wait = l.every;
            later_.push_back(l);
        }
    }
}

std::vector<SoundStart> Effects::take_sounds() {
    std::vector<SoundStart> out;
    out.swap(sounds_);
    return out;
}

namespace {

// Program: a picture adds texel * colour / 128, and a channel over 127 counts as 127 (software polygon setup,
// FCopLAPD.exe 0x40d911). The engine's pass doubles the colour, so without this it goes up to twice as bright.
std::uint32_t picture_color(std::uint32_t c) {
    std::uint32_t out = c & 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) out |= std::min((c >> shift) & 0xFFu, 127u) << shift;
    return out;
}

std::uint32_t twice(std::uint32_t c) {  // the program shows a colour twice as bright
    std::uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) out |= std::min((c >> shift & 255) * 2, 255u) << shift;
    return out;
}

// The colour of a point of a shower at its age.
std::uint32_t dot_color(const Particle& p) {
    float t = p.fade > 0 ? p.age / p.fade : 0;
    if (p.colours == 1) {
        int gone = static_cast<int>(((p.from >> 16 & 255) + (p.from >> 8 & 255) + (p.from & 255)) * t);
        std::uint32_t out = 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8) {
            const int here = static_cast<int>(p.from >> shift & 255);
            out |= static_cast<std::uint32_t>(std::max(here - gone, 0)) << shift;
            gone = std::max(gone - here, 0);
        }
        return twice(out);
    }
    if (p.colours == 2) t = std::fmod(t, 2.0f), t = t > 1 ? 2 - t : t;
    return twice(mix(p.from, p.to, std::min(t, 1.0f)));
}

// A colour of a disc: there after `over` seconds, and back and forth if it swings. A shorter time does not change it.
std::uint32_t swung(std::uint32_t from, std::uint32_t to, float age, float over, bool swings) {
    if (over < 16 / 4096.0f) return from | 0xFF000000u;
    float t = age / over;
    if (swings) t = std::fmod(t, 2.0f), t = t > 1 ? 2 - t : t;
    return mix(from, to, std::min(t, 1.0f));
}

// The disc of class 89 as the program cuts it: four quarters of wedges around the middle, or thin spikes.
void add_disc(std::vector<TerrainVertex>& list, const Disc& disc, const Vec3& right, const Vec3& up, const Vec3& eye) {
    using namespace combat_math;
    const EffectDef& d = *disc.look;
    const float radius = disc.radius + d.grow * disc.age;
    const int quarter = d.sides / 4;
    if (radius <= 0 || quarter <= 0) return;
    const bool swings = (d.shape & 1) != 0;
    const std::uint32_t rim = scene_parts::with_edge(swung(d.rim_from, d.rim_to, disc.age, d.stages[1], swings));
    const std::uint32_t middle = scene_parts::with_edge(swung(d.from, d.to, disc.age, d.stages[0], swings));
    constexpr float kNearer = 1;  // cells towards the eye, the program's sorting depth of a disc
    const auto vertex = [&](float angle, float r, std::uint32_t color) {
        const Vec3 at = disc.centre + right * (std::cos(angle) * r) - up * (std::sin(angle) * r);  // clockwise
        const Vec3 near = at + unit(eye - at) * kNearer;
        return TerrainVertex{near.x, near.y, near.z, color, 0, 0};
    };
    const float step = kTurnAround / (quarter * 4);
    if ((d.shape & 6) == 4) {
        const float base = radius / static_cast<float>(1 << std::min(d.spike, 16));
        for (int n = 0; n < quarter * 4; ++n) {
            const float a = disc.turned + step * n;
            for (const TerrainVertex& v : {vertex(a, radius, rim), vertex(a + kTurnAround / 4, base, middle),
                                           vertex(a - kTurnAround / 4, base, middle)})
                list.push_back(v);
        }
        return;
    }
    const int wide = d.shape & 2 ? d.spike : 0;
    for (int q = 0; q < 4; ++q) {
        const float turned = disc.turned + kTurnAround / 4 * q;
        float a = turned;
        for (int n = 0; n < quarter; ++n) {
            const float b = turned + step * (wide + 1 + n);
            for (const TerrainVertex& v : {vertex(0, 0, middle), vertex(a, radius, rim), vertex(b, radius, rim)})
                list.push_back(v);
            a = b;
        }
    }
}

// The ring or ball of class 92: every channel loses the same, so that the strongest runs out after the fade time.
void add_ripple(std::vector<TerrainVertex>& list, const Ripple& w, const Vec3& eye) {
    using combat_math::operator-;
    const EffectDef& d = *w.look;
    int most = 0;
    for (int shift = 0; shift < 24; shift += 8)
        most = std::max({most, static_cast<int>(d.from >> shift & 255), static_cast<int>(d.to >> shift & 255)});
    const int gone = d.fade > 0 ? static_cast<int>(w.ticks * most / (d.fade * 300)) : 0;
    const auto left = [gone](std::uint32_t c) {
        std::uint32_t out = 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8)
            out |= static_cast<std::uint32_t>(std::max(static_cast<int>(c >> shift & 255) - gone, 0)) << shift;
        return out;
    };
    if (d.shape & 0x40) {
        // Half a cell towards the eye, the program's sorting depth: smaller and nearer looks the same from there.
        const Vec3 to = w.centre - eye;
        const float far = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
        const float near = far > 1 ? (far - 0.5f) / far : 1;
        using combat_math::operator+;
        using combat_math::operator*;
        // vermutet: the first colour is on top, as of the shockwave.
        add_shell(list, eye + to * near, {1, 0, 0}, w.radius * near, d.shape & 0x80 ? ShellPart::Top : ShellPart::Whole,
                  twice(left(d.from)), twice(left(d.to)), eye, false);
        return;
    }
    add_flat_ring(list, w.centre, w.radius, d.width, w.turned + w.ticks * d.turn[0] / 256.0f,
                  w.tipped + w.ticks * d.turn[1] / 256.0f, twice(left(d.from)), twice(left(d.to)), eye,
                  {d.sides, (d.shape & 0x10) == 0, (d.shape & 0x200) != 0});
}

// Program (DrawGlows 0x448970): the strip of smoke, 19x64 texels of Cbmp 10, one quad from point to point.
constexpr int kSmokePage = 9;
constexpr float kSmokeLeft = 144.5f / kTextureSize, kSmokeRight = 162.5f / kTextureSize;
constexpr float kSmokeNew = 84.5f / kTextureSize, kSmokeOld = 147.5f / kTextureSize;

// A ribbon from the shot back along its points: added light, either the smoke in its colour or its colour in the
// middle and black at the edges.
void add_trail(std::vector<TerrainVertex>& list, const Trail& t, const Vec3& eye) {
    using namespace combat_math;
    const EffectDef& d = *t.look;
    Vec3 last = t.head;
    float age = 0;
    bool begun = t.shot != 0 || t.age < t.lasts;
    for (std::size_t n = t.points.size(); n-- > 0;) {
        const Trail::Point& p = t.points[n];
        if (begun) {
            const Vec3 side = unit(cross(p.at - last, eye - p.at));
            const auto at = [](const Vec3& v, std::uint32_t c) { return TerrainVertex{v.x, v.y, v.z, c, 0, 0}; };
            const float wide_a = d.radius + d.grow * age, wide_b = d.radius + d.grow * p.age;
            const TerrainVertex a = at(last, glow_at(d, age).color), b = at(p.at, glow_at(d, p.age).color);
            if (d.smoke) {
                const auto edge = [](const TerrainVertex& middle, const Vec3& v, float u, float along) {
                    return TerrainVertex{v.x, v.y, v.z, middle.color, u, along};
                };
                const TerrainVertex near_left = edge(a, last - side * wide_a, kSmokeLeft, kSmokeNew),
                                    near_right = edge(a, last + side * wide_a, kSmokeRight, kSmokeNew),
                                    far_right = edge(b, p.at + side * wide_b, kSmokeRight, kSmokeOld),
                                    far_left = edge(b, p.at - side * wide_b, kSmokeLeft, kSmokeOld);
                for (const TerrainVertex& v : {near_left, near_right, far_right, near_left, far_right, far_left})
                    list.push_back(v);
            } else
                for (const float to : {1.0f, -1.0f}) {
                    const TerrainVertex c = at(last + side * (wide_a * to), 0xFF000000u);
                    const TerrainVertex e = at(p.at + side * (wide_b * to), 0xFF000000u);
                    // Both halves wound the same way round: the pass shows fronts only.
                    if (to > 0)
                        for (const TerrainVertex& v : {a, c, e, a, e, b}) list.push_back(v);
                    else
                        for (const TerrainVertex& v : {a, e, c, a, b, e}) list.push_back(v);
                }
        }
        begun = true;
        last = p.at;
        age = p.age;
    }
}

// One picture that faces the eye, turned in the picture plane.
// Program (DrawDecal 0x4373e0): a picture is sorted 0x100, half a cell, nearer than its middle, so that the flame of a
// hit shows in front of the wall the shot struck. Same place and size on the screen. Plain points stay where they are.
void add_picture(std::vector<TerrainVertex>& list, const Vec3& at, float half, float turned, std::uint32_t color,
                 const Sprite* sprite, const Vec3& right, const Vec3& up, const Vec3& eye) {
    using namespace combat_math;
    constexpr float kNearer = 0.5f;
    if (sprite) color = picture_color(color);
    const float u = sprite ? static_cast<float>(sprite->width) / sprite->side : 0;
    const float v = sprite ? static_cast<float>(sprite->height) / sprite->side : 0;
    const float s = std::sin(turned), c = std::cos(turned);
    const auto corner = [&](float x, float y) {
        const float a = x * c - y * s, b = x * s + y * c;
        Vec3 p = at + right * (a * half) + up * (b * half);
        if (sprite) p = p + unit(eye - p) * kNearer;
        return TerrainVertex{p.x, p.y, p.z, color, x < 0 ? 0 : u, y > 0 ? 0 : v};
    };
    for (const TerrainVertex& w :
         {corner(-1, 1), corner(1, 1), corner(1, -1), corner(-1, 1), corner(1, -1), corner(-1, -1)})
        list.push_back(w);
}

}  // namespace

void add_flat_ring(std::vector<TerrainVertex>& list, const Vec3& centre, float radius, float width, float turned,
                   float tipped, std::uint32_t edge, std::uint32_t color, const Vec3& eye, const RingCut& cut) {
    using namespace combat_math;
    constexpr float kBam = kTurnAround / 4096;
    constexpr float kNearer = 0.5f;  // cells, the sorting bias 0x100 of its faces (DrawFlatRing 0x419410)
    const float a = turned * kBam, b = (1024 - tipped) * kBam;
    // One axis level and turned about the vertical, the other one tipped.
    const Vec3 level{-std::sin(a), 0, -std::cos(a)},
        other{std::cos(b) * std::cos(a), -std::sin(b), -std::cos(b) * std::sin(a)};
    const auto point = [&](int n, float r) {
        const float round = kTurnAround * n / cut.pieces;
        const Vec3 at = centre + level * (std::cos(round) * r) + other * (std::sin(round) * r);
        // Same place in the picture, but in front of the wall the walker stands at, as the original draws it.
        return at + unit(eye - at) * kNearer;
    };
    const auto vertex = [](const Vec3& v, std::uint32_t c) { return TerrainVertex{v.x, v.y, v.z, c, 0, 0}; };
    const float rim[3] = {radius, radius + width, radius + 2 * width};
    const int eighth = cut.pieces / 8;
    for (int n = 0; n < cut.pieces; ++n) {
        if (cut.dashed) {
            const int at = n % eighth, from_axis = n / eighth % 2 ? eighth - 1 - at : at;
            if (from_axis >= eighth / 2) continue;
        }
        for (int band = 0; band < (cut.one_band ? 1 : 2); ++band) {
            const std::uint32_t in = band ? color : edge, beyond = band ? edge : color;
            const TerrainVertex p = vertex(point(n, rim[band]), in), q = vertex(point(n, rim[band + 1]), beyond),
                                r = vertex(point(n + 1, rim[band + 1]), beyond),
                                s = vertex(point(n + 1, rim[band]), in);
            // Both ways round, so that either side of the ring shows.
            for (const TerrainVertex& v : {p, q, r, p, r, s, p, r, q, p, s, r}) list.push_back(v);
        }
    }
}

void add_shell(std::vector<TerrainVertex>& list, const Vec3& middle, const Vec3& ahead, float radius, ShellPart part,
               std::uint32_t top, std::uint32_t low, const Vec3& eye, bool rim) {
    using namespace combat_math;
    constexpr int kRound = 32, kRings = 16;
    const Vec3 up{0, 1, 0}, side = cross(up, ahead);
    const int rings = part == ShellPart::Top ? kRings / 2 : kRings;
    const auto point = [&](int ring, int n) {
        const float a = kTurnAround * n / kRound, down = kTurnAround / 2 * ring / kRings;
        const Vec3 out = (ahead * std::cos(a) + side * std::sin(a)) * std::sin(down) + up * std::cos(down);
        const Vec3 at = middle + out * radius;
        const float facing = std::abs(dot(out, unit(eye - at)));
        const std::uint32_t color = mix(top, low, static_cast<float>(ring) / rings);
        const float by = rim ? 0.3f + 2.2f * std::pow(1 - facing, 3.0f) : 1;
        std::uint32_t lit = 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8)
            lit |= static_cast<std::uint32_t>(std::clamp((color >> shift & 255) * by, 0.0f, 255.0f)) << shift;
        return TerrainVertex{at.x, at.y, at.z, lit, 0, 0};
    };
    const int quarter = kRound / 4;
    const bool front = part == ShellPart::Front;
    const int first = front ? -quarter : 0, last = front ? quarter : kRound;
    for (int ring = 0; ring < rings; ++ring)
        for (int n = first; n < last; ++n) {
            const TerrainVertex a = point(ring, n), b = point(ring, n + 1), c = point(ring + 1, n + 1),
                                d = point(ring + 1, n);
            // Both sides: the open half shows its inside.
            for (const TerrainVertex& v : {a, b, c, a, c, b, a, c, d, a, d, c}) list.push_back(v);
        }
}

void add_glow(std::vector<TerrainVertex>& list, const Vec3& at, float radius, float core, std::uint32_t color,
              const Vec3& right, const Vec3& up) {
    constexpr int kSides = 10;
    const auto rim = [&](int n, float r, std::uint32_t c) {
        const float a = -kTurnAround * n / kSides;  // clockwise
        const float x = std::cos(a) * r, y = std::sin(a) * r;
        return TerrainVertex{
            at.x + right.x * x + up.x * y, at.y + right.y * x + up.y * y, at.z + right.z * x + up.z * y, c, 0, 0};
    };
    const TerrainVertex middle{at.x, at.y, at.z, color, 0, 0};
    for (int n = 0; n < kSides; ++n) {
        const TerrainVertex a = rim(n, radius * core, color), b = rim(n + 1, radius * core, color);
        const TerrainVertex c = rim(n, radius, 0xFF000000u), d = rim(n + 1, radius, 0xFF000000u);
        for (const TerrainVertex& v : {middle, a, b, a, c, d, a, d, b}) list.push_back(v);
    }
}

void add_particles(SceneMesh& out, const Effects& effects, const Camera& eye) {
    const float sy = std::sin(eye.yaw * kDegrees), cy = std::cos(eye.yaw * kDegrees);
    const float sp = std::sin(eye.pitch * kDegrees), cp = std::cos(eye.pitch * kDegrees);
    const Vec3 right{cy, 0, -sy}, up{-sy * sp, cp, -cy * sp};
    for (const Trail& t : effects.trails())
        add_trail(out.add[t.look->smoke ? kSmokePage : kModelPages - 1], t, {eye.x, eye.y, eye.z});
    for (const Arc& a : effects.arcs()) add_arc(out.add[kModelPages - 1], a, {eye.x, eye.y, eye.z});
    for (const Halo& h : effects.halos())
        add_flat_ring(out.add[kModelPages - 1], h.centre, h.radius, h.look->width,
                      h.look->angle[0] + h.ticks * h.look->turn[0] / 256.0f,
                      h.look->angle[1] + h.ticks * h.look->turn[1] / 256.0f, twice(h.look->from), twice(h.look->to),
                      {eye.x, eye.y, eye.z});
    // The program doubles a colour after it has blended it over the surface: an orange disc is yellow only in its
    // middle. Adding the disc twice does the same.
    std::vector<TerrainVertex> discs;
    for (const Disc& d : effects.discs()) add_disc(discs, d, right, up, {eye.x, eye.y, eye.z});
    for (int pass = 0; pass < 2; ++pass)
        out.add[kModelPages - 1].insert(out.add[kModelPages - 1].end(), discs.begin(), discs.end());
    for (const Ripple& w : effects.ripples()) add_ripple(out.add[kModelPages - 1], w, {eye.x, eye.y, eye.z});
    add_pieces(out, effects.pieces(), eye);
    add_limbs(out, effects.limbs(), eye);
    const float tall = std::tan(eye.fov * kDegrees / 2) / 480;
    for (const Particle& p : effects.particles()) {
        if (p.dots) {
            // Seen at the running original: a square of so many pixels, its colour twice as bright, over what is there.
            const float far = std::sqrt((p.at.x - eye.x) * (p.at.x - eye.x) + (p.at.y - eye.y) * (p.at.y - eye.y) +
                                        (p.at.z - eye.z) * (p.at.z - eye.z));
            const float half = eye.ortho > 0 ? p.dots / eye.ortho / 2 : p.dots * far * tall;
            add_picture(p.glows ? out.add[kModelPages - 1] : out.pages[kModelPages - 1].solid, p.at, half, 0,
                        dot_color(p), nullptr, right, up, {eye.x, eye.y, eye.z});
            continue;
        }
        const auto sprite = effects.data().sprites.find(p.sprite);
        const bool textured = sprite != effects.data().sprites.end();
        const std::uint32_t color = mix(p.from, p.to, std::min(p.age / p.fade, 1.0f));
        // Program (UpdatePictureEffects 0x42e8f0): the least width counts as it is drawn, it grows from its own.
        const float half = std::max(p.size, kThinnest) / 2;
        if (p.sprite >= 0 && !textured) {
            // vermutet: a picture the data do not have (number 2 of the hits) is a plain glow.
            add_glow(out.add[kModelPages - 1], p.at, half, 0.3f, color, right, up);
            continue;
        }
        std::vector<TerrainVertex>& list = !textured ? out.add[kModelPages - 1]
                                           : p.dark  ? out.dark[p.sprite]
                                                     : out.sprites[p.sprite];
        // A level one shows from above only.
        add_picture(list, p.at, half, p.angle, color, textured ? &sprite->second : nullptr,
                    p.level ? Vec3{1, 0, 0} : right, p.level ? Vec3{0, 0, 1} : up, {eye.x, eye.y, eye.z});
    }
    // Program: a glow with that flag shows picture 10 on every point, as wide as its ribbon is there.
    constexpr int kFlame = 10;
    const auto flame = effects.data().sprites.find(kFlame);
    for (const Trail& t : effects.trails()) {
        const EffectDef& d = *t.look;
        if (!d.puffs || flame == effects.data().sprites.end()) continue;
        for (const Trail::Point& p : t.points)
            add_picture(out.sprites[kFlame], p.at, std::max(d.radius + d.grow * p.age, kThinnest / 2), p.turned,
                        glow_at(d, p.age).color, &flame->second, right, up, {eye.x, eye.y, eye.z});
    }
}

}  // namespace fcop

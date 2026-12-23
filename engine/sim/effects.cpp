#include "sim/effects.h"

#include <algorithm>
#include <cmath>

#include "sim/combat_math.h"
#include "sim/player.h"

namespace fcop {
namespace {

constexpr float kSeconds = kStepTicks / 300.0f;
constexpr std::size_t kMostParticles = 600, kMostLater = 200;
constexpr std::size_t kMostArcs = 64, kMostHalos = 64;
constexpr int kDeepest = 12;                               // chains of the CD go nine deep
constexpr std::size_t kMostTrails = 64, kMostPoints = 40;  // the program's pool of one glow
// What the program shows for a soldier torn apart whose table names nothing, and for the electric death.
constexpr int kPlainBlast = 0x5b, kElectricDeath = 0xd2;
constexpr float kShortest = 0.1f, kFall = 4, kTurnAround = 2 * 3.14159265f;

}  // namespace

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
    if (e.column >= 0)
        show_table(e);
    else
        spawn(e.bank, e.effect, e.at, e.player, 0, {e.shot, e.alone, 0, 0});
}

// Program: every kind of damage the actor took shows the effect of its group, group 0 steps in when none of them names
// one. Without a table an actor goes quietly, only a soldier torn apart has a blast of its own.
void Effects::show_table(const EffectEvent& e) {
    const auto found = data_.damage.find(e.table);
    const DamageTable t = found == data_.damage.end() ? DamageTable{} : found->second;
    const auto show = [&](int effect) {
        spawn(e.bank, effect, e.at, e.player, 0, {e.shot, e.alone, 0, 0});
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
    for (Arc& a : arcs_)
        if (a.with == shot) a.centre = at, a.fed = true;
    for (Later& l : later_)
        if (l.from.shot == shot) l.at = at, l.fed = true;
    for (Halo& h : halos_)
        if (h.with == shot) h.centre = at, h.fed = true;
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
        }
        const float made = far >= gap ? std::floor(far / gap) * gap / far : 0;
        t.last = {t.last.x + step.x * made, t.last.y + step.y * made, t.last.z + step.z * made};
        if (t.points.size() > kMostPoints) t.points.erase(t.points.begin(), t.points.end() - kMostPoints);
    }
}

void Effects::hang(std::uint32_t actor, int effect, const Vec3& at, float half) {
    spawn(0, effect, at, false, 0, {kCarried | actor, false, effect, half});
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
    arcs_.erase(
        std::remove_if(arcs_.begin(), arcs_.end(), [&](const Arc& a) { return a.with == with && a.look == look; }),
        arcs_.end());
}

void Effects::later(const Later& next) {
    if (later_.size() < kMostLater) later_.push_back(next);
}

void Effects::spawn(int bank, int effect, const Vec3& at, bool player, int depth, const Source& from) {
    const auto [shot, alone, hung, half] = from;
    if (!effect || depth > kDeepest || bank < 0 || bank >= kEffectBanks) return;
    // A number the bank does not have may be in the other one.
    auto found = data_.defs[bank].find(effect);
    if (found == data_.defs[bank].end()) {
        found = data_.defs[1 - bank].find(effect);
        if (found == data_.defs[1 - bank].end()) return;
    }
    const EffectDef& d = found->second;
    if (!alone) sound(d.sound, at, player);
    if (d.kind == 87 && shot && !(shot & kCarried) && d.gap > 0) {
        if (trails_.size() < kMostTrails) {
            Trail t;
            t.shot = shot;
            t.look = &d;
            t.head = t.last = at;
            t.points.push_back({at, {}, 0});  // the ribbon is there from the start
            t.fed = true;
            trails_.push_back(t);
        }
    } else if (d.kind == 88) {
        if (arcs_.size() < kMostArcs) arcs_.push_back(strike(d, at, shot, [this] { return random(); }));
        if (!alone && !hung && d.repeats > 1 && d.every > 0)
            later({at, effect, bank, d.repeats - 1, d.every, d.every, {shot, true, 0, 0}, d.beam.ends});
    } else if (d.kind == 92 && hung && d.swell == 0) {
        if (halos_.size() < kMostHalos)
            halos_.push_back({&d, shot, at, d.start < 0 ? -d.start * half : d.start, 0, true});
    } else {
        for (int n = 0; n < d.count && particles_.size() < kMostParticles; ++n) {
            Particle p;
            p.at = at;
            p.life = std::max(d.life, kShortest);
            p.size = d.size;
            p.from = d.from;
            p.to = d.to;
            p.sprite = d.sprite;
            const float around = d.kind == 92 ? static_cast<float>(n) / d.count * kTurnAround : random() * kTurnAround;
            const float up = d.kind == 92 || d.kind == 93 ? 0 : random();
            const float speed = d.speed * (d.kind == 92 || d.kind == 93 ? 1 : 0.3f + random());
            p.way = {std::cos(around) * speed * (1 - up), up * speed + d.rise, std::sin(around) * speed * (1 - up)};
            p.fall = d.kind == 90 || d.kind == 94 || d.kind == 89 ? kFall : 0;
            particles_.push_back(p);
        }
    }
    if (alone) return;
    const bool chains = d.chain && d.chain != effect;
    float delay = d.beam.chains ? d.repeats * d.every : d.delay;
    if (hung) {
        constexpr int kAlways = 1 << 30;
        int times = d.again ? d.again : kAlways;
        if (d.closes && d.again)
            delay = times * d.pause;
        else if (chains && delay > 0)  // the chain takes its place
            times = std::min(times, static_cast<int>(std::ceil(delay / std::max(d.pause, kSeconds))));
        if (times > 1) later({at, effect, bank, times - 1, d.pause, d.pause, {shot, true, hung, half}, true});
    }
    if (!chains) return;
    if (delay > 0)
        later({at, d.chain, bank, 1, delay, 0, {shot, false, hung, half}, hung || d.beam.ends});
    else
        spawn(bank, d.chain, at, player, depth + 1, {shot, false, hung, half});
}

void Effects::step() {
    for (Particle& p : particles_) {
        p.age += kSeconds;
        p.way.y -= p.fall * kSeconds;
        p.at = {p.at.x + p.way.x * kSeconds, p.at.y + p.way.y * kSeconds, p.at.z + p.way.z * kSeconds};
    }
    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.age >= p.life; }),
        particles_.end());
    for (Trail& t : trails_) {
        if (!t.fed) t.shot = 0;
        t.fed = false;
        const float life = t.look->life;
        for (Trail::Point& p : t.points) {
            p.age += kSeconds;
            p.at = {p.at.x + p.way.x * kSeconds, p.at.y + p.way.y * kSeconds, p.at.z + p.way.z * kSeconds};
        }
        t.points.erase(
            std::remove_if(t.points.begin(), t.points.end(), [life](const Trail::Point& p) { return p.age >= life; }),
            t.points.end());
    }
    trails_.erase(
        std::remove_if(trails_.begin(), trails_.end(), [](const Trail& t) { return !t.shot && t.points.empty(); }),
        trails_.end());
    const Chance chance = [this] { return random(); };
    arcs_.erase(std::remove_if(arcs_.begin(), arcs_.end(), [&chance](Arc& a) { return !step_arc(a, chance); }),
                arcs_.end());
    halos_.erase(std::remove_if(halos_.begin(), halos_.end(), [](const Halo& h) { return !h.fed; }), halos_.end());
    for (Halo& h : halos_) h.ticks += kStepTicks, h.fed = false;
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

// The colour of a glow at this age.
std::uint32_t glow_color(const EffectDef& d, float age) {
    const std::uint32_t colors[4] = {d.from, d.to, d.last, 0};
    for (int i = 0; i < 3; ++i) {
        if (age < d.stages[i]) return mix(colors[i], colors[i + 1], age / d.stages[i]);
        age -= d.stages[i];
    }
    return 0xFF000000u;
}

// A ribbon from the shot back along its points: added light, its colour in the middle and black at the edges.
void add_trail(std::vector<TerrainVertex>& list, const Trail& t, const Vec3& eye) {
    using namespace combat_math;
    const EffectDef& d = *t.look;
    Vec3 last = t.head;
    float age = 0;
    bool begun = t.shot != 0;
    for (std::size_t n = t.points.size(); n-- > 0;) {
        const Trail::Point& p = t.points[n];
        if (begun) {
            const Vec3 side = unit(cross(p.at - last, eye - p.at));
            const auto at = [](const Vec3& v, std::uint32_t c) { return TerrainVertex{v.x, v.y, v.z, c, 0, 0}; };
            const float wide_a = d.radius + d.grow * age, wide_b = d.radius + d.grow * p.age;
            const TerrainVertex a = at(last, glow_color(d, age)), b = at(p.at, glow_color(d, p.age));
            for (const float to : {1.0f, -1.0f}) {
                const TerrainVertex c = at(last + side * (wide_a * to), 0xFF000000u);
                const TerrainVertex e = at(p.at + side * (wide_b * to), 0xFF000000u);
                for (const TerrainVertex& v : {a, c, e, a, e, b}) list.push_back(v);
            }
        }
        begun = true;
        last = p.at;
        age = p.age;
    }
}

}  // namespace

void add_flat_ring(std::vector<TerrainVertex>& list, const Vec3& centre, float radius, float width, float turned,
                   float tipped, std::uint32_t edge, std::uint32_t color, const Vec3& eye) {
    using namespace combat_math;
    constexpr int kPieces = 32;
    constexpr float kBam = kTurnAround / 4096;
    constexpr float kNearer = 1;  // cells the ring is drawn towards the eye, vermutet
    const float a = turned * kBam, b = (1024 - tipped) * kBam;
    // One axis level and turned about the vertical, the other one tipped.
    const Vec3 level{-std::sin(a), 0, -std::cos(a)},
        other{std::cos(b) * std::cos(a), -std::sin(b), -std::cos(b) * std::sin(a)};
    const auto point = [&](int n, float r) {
        const float round = kTurnAround * n / kPieces;
        const Vec3 at = centre + level * (std::cos(round) * r) + other * (std::sin(round) * r);
        // Same place in the picture, but in front of the wall the walker stands at, as the original draws it.
        return at + unit(eye - at) * kNearer;
    };
    const auto vertex = [](const Vec3& v, std::uint32_t c) { return TerrainVertex{v.x, v.y, v.z, c, 0, 0}; };
    const float rim[3] = {radius, radius + width, radius + 2 * width};
    for (int n = 0; n < kPieces; ++n)
        for (int band = 0; band < 2; ++band) {
            const std::uint32_t in = band ? color : edge, beyond = band ? edge : color;
            const TerrainVertex p = vertex(point(n, rim[band]), in), q = vertex(point(n, rim[band + 1]), beyond),
                                r = vertex(point(n + 1, rim[band + 1]), beyond),
                                s = vertex(point(n + 1, rim[band]), in);
            // Both ways round, so that either side of the ring shows.
            for (const TerrainVertex& v : {p, q, r, p, r, s, p, r, q, p, s, r}) list.push_back(v);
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
    for (const Trail& t : effects.trails()) add_trail(out.add[kModelPages - 1], t, {eye.x, eye.y, eye.z});
    for (const Arc& a : effects.arcs()) add_arc(out.add[kModelPages - 1], a, {eye.x, eye.y, eye.z});
    const auto twice = [](std::uint32_t c) {  // the program shows a colour twice as bright
        std::uint32_t out = 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8) out |= std::min((c >> shift & 255) * 2, 255u) << shift;
        return out;
    };
    for (const Halo& h : effects.halos())
        add_flat_ring(out.add[kModelPages - 1], h.centre, h.radius, h.look->width,
                      h.look->angle[0] + h.ticks * h.look->turn[0] / 256.0f,
                      h.look->angle[1] + h.ticks * h.look->turn[1] / 256.0f, twice(h.look->from), twice(h.look->to),
                      {eye.x, eye.y, eye.z});
    for (const Particle& p : effects.particles()) {
        const auto sprite = effects.data().sprites.find(p.sprite);
        const bool textured = sprite != effects.data().sprites.end();
        float u = 0, v = 0;
        if (textured) {
            u = static_cast<float>(sprite->second.width) / sprite->second.side;
            v = static_cast<float>(sprite->second.height) / sprite->second.side;
        }
        const std::uint32_t color = mix(p.from, p.to, std::min(p.age / p.life, 1.0f));
        const float half = p.size / 2;
        if (p.sprite >= 0 && !textured) {
            // vermutet: a picture the data do not have (number 2 of the hits) is a plain glow.
            add_glow(out.add[kModelPages - 1], p.at, half, 0.3f, color, right, up);
            continue;
        }
        const auto corner = [&](float x, float y) {
            return TerrainVertex{p.at.x + (right.x * x + up.x * y) * half,
                                 p.at.y + (right.y * x + up.y * y) * half,
                                 p.at.z + (right.z * x + up.z * y) * half,
                                 color,
                                 x < 0 ? 0 : u,
                                 y > 0 ? 0 : v};
        };
        std::vector<TerrainVertex>& list = textured ? out.sprites[p.sprite] : out.add[kModelPages - 1];
        for (const TerrainVertex& corner_of :
             {corner(-1, 1), corner(1, 1), corner(1, -1), corner(-1, 1), corner(1, -1), corner(-1, -1)})
            list.push_back(corner_of);
    }
}

}  // namespace fcop

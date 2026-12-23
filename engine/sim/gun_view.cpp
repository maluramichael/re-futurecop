#include "sim/gun_view.h"

#include "sim/combat_math.h"
#include "sim/effects.h"

// Shapes and brightness are the engine's own, made after footage of the original. The colours are those of the program
// and the effect definitions (docs/kampf.md).
namespace fcop {

using namespace combat_math;

namespace {

using List = std::vector<TerrainVertex>;

constexpr float kCircle = 2 * 3.14159265f;
constexpr std::uint32_t kGreenBolt = 0x0CFF0C, kRedBolt = 0xFF0808, kLightning = 0x7F7FFF;
constexpr std::uint32_t kShieldColor = 0x404040, kShieldStruck = 0x603000;
constexpr std::uint32_t kPoweredColor = 0x404060, kPoweredStruck = 0x7F6000;

// The light of the beam overlaps itself: measured in footage, its middle is that much brighter than its colour.
constexpr float kRayLight = 2.3f;
constexpr float kShotGlow = 0.25f;  // cells, vermutet: the light that flies with a shell

std::uint32_t dim(std::uint32_t color, float by) {
    std::uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8)
        out |= static_cast<std::uint32_t>(std::clamp((color >> shift & 255) * by, 0.0f, 255.0f)) << shift;
    return out;
}

TerrainVertex vertex(const Vec3& at, std::uint32_t color) {
    return {at.x, at.y, at.z, color, 0, 0};
}

// A line of light with a bright middle, pointed: at both ends for a bolt, nowhere for a piece of lightning.
void ribbon(List& list, const Vec3& from, const Vec3& to, float half, std::uint32_t color, bool bolt, const Vec3& eye) {
    const Vec3 middle = (from + to) * 0.5f;
    const Vec3 side = unit(cross(to - from, eye - middle)) * half;
    const std::uint32_t black = 0xFF000000u;
    const Vec3 a = bolt ? middle : from, b = bolt ? middle : to;
    for (const TerrainVertex& v :
         {vertex(from, color), vertex(a + side, black), vertex(b + side, black), vertex(from, color),
          vertex(b + side, black), vertex(to, color), vertex(from, color), vertex(to, color), vertex(b - side, black),
          vertex(from, color), vertex(b - side, black), vertex(a - side, black)})
        list.push_back(v);
}

// Lightning: a jagged line that looks different every few steps.
void lightning(List& list, const Beam& beam, unsigned seed, const Vec3& eye, const Vec3& right, const Vec3& up) {
    const auto chance = [&seed] {
        seed = seed * 1103515245u + 12345u;
        return ((seed >> 16) & 0x7FFF) / 16383.5f - 1;
    };
    const float span = length(beam.to - beam.from);
    const int pieces = std::clamp(static_cast<int>(span * 2.5f), 3, 24);
    Vec3 last = beam.from;
    for (int n = 1; n <= pieces; ++n) {
        Vec3 next = beam.from + (beam.to - beam.from) * (static_cast<float>(n) / pieces);
        if (n < pieces) next = next + Vec3{chance(), chance(), chance()} * 0.15f;
        ribbon(list, last, next, 0.08f, dim(kLightning, 1), false, eye);
        ribbon(list, last, next, 0.025f, 0xFFFFFFFFu, false, eye);
        // Closes the gap where two pieces meet at an angle.
        if (n < pieces) add_glow(list, next, 0.06f, 0.3f, dim(kLightning, 0.7f), right, up);
        last = next;
    }
}

enum class Part { Whole, Front, Top };

// A thin shell: faint where one looks through it, bright at its rim. Its colour goes from the top to the lower edge.
void shell(List& list, const Vec3& middle, const Vec3& ahead, float radius, Part part, std::uint32_t top,
           std::uint32_t low, const Vec3& eye) {
    constexpr int kRound = 32, kRings = 16;
    const Vec3 up{0, 1, 0}, side = cross(up, ahead);
    const int rings = part == Part::Top ? kRings / 2 : kRings;
    const auto point = [&](int ring, int n) {
        const float a = kCircle * n / kRound, down = kCircle / 2 * ring / kRings;
        const Vec3 out = (ahead * std::cos(a) + side * std::sin(a)) * std::sin(down) + up * std::cos(down);
        const Vec3 at = middle + out * radius;
        const float facing = std::abs(dot(out, unit(eye - at)));
        return std::pair{out, vertex(at, dim(mix(top, low, static_cast<float>(ring) / rings),
                                             0.3f + 2.2f * std::pow(1 - facing, 3.0f)))};
    };
    const int quarter = kRound / 4;
    const bool front = part == Part::Front;
    const int first = front ? -quarter : 0, last = front ? quarter : kRound;
    for (int ring = 0; ring < rings; ++ring)
        for (int n = first; n < last; ++n) {
            const auto a = point(ring, n), b = point(ring, n + 1), c = point(ring + 1, n + 1), d = point(ring + 1, n);
            for (const auto& [p, q, r] : {std::array{a, b, c}, std::array{a, c, d}})
                // Both sides: the open half shows its inside.
                for (const TerrainVertex& v : {p.second, q.second, r.second, p.second, r.second, q.second})
                    list.push_back(v);
        }
}

void shield(List& list, const Shield& s, const Vec3& eye) {
    const std::uint32_t color = s.flash > 0 ? s.powered ? kPoweredStruck : kShieldStruck
                                : s.powered ? kPoweredColor
                                            : kShieldColor;
    shell(list, s.at, s.ahead, s.radius, s.powered ? Part::Whole : Part::Front, color, color, eye);
}

// The shockwave: half a ball in both of its colours. vermutet: the first one is on top.
void ring(List& list, const Ring& r, const Vec3& eye) {
    if (r.age < 0) return;
    const float left = std::max(0.0f, 1 - r.age / r.look.fade);
    shell(list, r.at, {1, 0, 0}, r.radius, Part::Top, dim(r.look.from, left), dim(r.look.to, left), eye);
}

// The concussion beam: it widens and changes its colour with the age of its light.
void ray(List& list, const Ray& r, const Vec3& eye) {
    constexpr int kPieces = 16;
    const float step = (r.far_end - r.near_end) / kPieces;
    for (int n = 0; n < kPieces; ++n) {
        const float from = r.near_end + step * n, middle = from + step / 2;
        const float old = std::min(middle / r.look.speed / r.look.life, 1.0f);
        ribbon(list, r.at + r.way * from, r.at + r.way * (from + step), r.radius(middle),
               dim(mix(r.look.from, r.look.to, old), kRayLight), false, eye);
    }
}

}  // namespace

void add_shots(SceneMesh& out, const Scene& scene, const Combat& combat, float time, const Camera& eye) {
    for (const Shot& shot : combat.shots()) {
        const auto found = scene.models.find(shot.stats.model);
        if (found == scene.models.end()) continue;
        const Model& model = found->second;
        if (shot.gravity > 0) {  // shells, mines and grenades stay level; a mine that jumps up turns
            const float turned = shot.armed ? shot.ticks / 40.0f : std::atan2(-shot.way.z, shot.way.x);
            add_frame(out, model, stand(shot.at, turned + kCircle / 4), 0, time, eye);
            continue;
        }
        // The front of the model points where the shot flies.
        const Vec3 ahead = unit(shot.way);
        Vec3 side = unit(cross({0, 1, 0}, ahead)), up = cross(ahead, side);
        if (shot.stats.flags & kSpins) {
            const float a = shot.ticks * (kCircle * 64 / 4096), s = std::sin(a), c = std::cos(a);  // 64 of 4096 a tick
            const Vec3 turned = side * c + up * s;
            up = up * c - side * s;
            side = turned;
        }
        const Transform place{{{side.x, up.x, ahead.x}, {side.y, up.y, ahead.y}, {side.z, up.z, ahead.z}}, shot.at};
        add_frame(out, model, place, frame_at(model, 0, time), time, eye);
    }
}

void add_recharge(SceneMesh& out, const EffectData& data, const Vec3& centre, int heading, int ticks,
                  const Camera& eye) {
    // Ticks per second of the definition's fade time, in which the strongest colour of a ring runs out. Read from the
    // program and met by the running original.
    constexpr int kFade = 320, kPieces = 32;
    constexpr float kBam = kCircle / 4096;
    constexpr float kNearer = 1;  // cells the rings are drawn towards the eye, vermutet
    const Vec3 from{eye.x, eye.y, eye.z};
    List& list = out.add[kModelPages - 1];
    for (const int id : {201, 202}) {
        const auto found = data.defs[1].find(id);
        if (found == data.defs[1].end() || found->second.kind != 92) continue;
        const EffectDef& look = found->second;
        const int most = static_cast<int>(std::max({look.to >> 16 & 255, look.to >> 8 & 255, look.to & 255}));
        const int gone = static_cast<int>(ticks * most / std::max(1.0f, look.fade * kFade));
        if (gone >= most) continue;
        // All channels lose the same, so the weak green goes first; the program shows a colour twice as bright.
        const auto left = [&look, gone](int shift) {
            return static_cast<std::uint32_t>(std::clamp(2 * (static_cast<int>(look.to >> shift & 255) - gone), 0, 255))
                   << shift;
        };
        const std::uint32_t color = 0xFF000000u | left(0) | left(8) | left(16), black = 0xFF000000u;
        // A flat ring, one axis level and turned about the vertical, the other one tipped.
        const float turned = (heading + look.angle[0] + ticks * look.turn[0] / 256.0f) * kBam,
                    tipped = (1024 - look.angle[1] - ticks * look.turn[1] / 256.0f) * kBam;
        const Vec3 level{-std::sin(turned), 0, -std::cos(turned)},
            other{std::cos(tipped) * std::cos(turned), -std::sin(tipped), -std::cos(tipped) * std::sin(turned)};
        const auto point = [&](int n, float radius) {
            const float a = kCircle * n / kPieces;
            const Vec3 at = centre + level * (std::cos(a) * radius) + other * (std::sin(a) * radius);
            // Same place in the picture, but in front of the wall the walker stands at, as the original draws it.
            return at + unit(from - at) * kNearer;
        };
        const float edge[3] = {look.start, look.start + look.width, look.start + 2 * look.width};
        for (int n = 0; n < kPieces; ++n)
            for (int band = 0; band < 2; ++band) {
                const std::uint32_t in = band ? color : black, beyond = band ? black : color;
                const TerrainVertex a = vertex(point(n, edge[band]), in), b = vertex(point(n, edge[band + 1]), beyond),
                                    c = vertex(point(n + 1, edge[band + 1]), beyond),
                                    d = vertex(point(n + 1, edge[band]), in);
                // Both ways round, so that either side of the ring shows.
                for (const TerrainVertex& v : {a, b, c, a, c, d, a, c, b, a, d, c}) list.push_back(v);
            }
    }
}

void add_guns(SceneMesh& out, const Combat& combat, int ticks, const Camera& eye) {
    List& list = out.add[kModelPages - 1];
    const float sy = std::sin(eye.yaw * kDegrees), cy = std::cos(eye.yaw * kDegrees);
    const float sp = std::sin(eye.pitch * kDegrees), cp = std::cos(eye.pitch * kDegrees);
    const Vec3 right{cy, 0, -sy}, up{-sy * sp, cp, -cy * sp}, from{eye.x, eye.y, eye.z};
    for (const Flame& f : combat.flames()) {
        const float left = std::max(0.0f, 1 - f.age / f.life);
        add_glow(list, f.at, f.radius, 0.5f, dim(f.color, f.spent ? left / 2 : left), right, up);
    }
    for (const Tracer& t : combat.tracers())
        ribbon(list, t.at, t.at + unit(t.way) * t.length, 0.09f, dim(t.powered ? kRedBolt : kGreenBolt, 1), true, from);
    for (const Ray& r : combat.rays()) ray(list, r, from);
    unsigned seed = static_cast<unsigned>(ticks);
    for (const Beam& b : combat.beams()) lightning(list, b, ++seed * 7919u, from, right, up);
    for (const Ring& r : combat.rings()) ring(list, r, from);
    for (const Shot& s : combat.shots())
        if (s.light.kind) add_glow(list, s.at, kShotGlow, 0.3f, dim(s.light.from, 2), right, up);
    for (const Arc& a : combat.flashes()) add_arc(list, a, from);
    if (combat.riot_shield().on) shield(list, combat.riot_shield(), from);
}

}  // namespace fcop

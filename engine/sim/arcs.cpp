#include "sim/arcs.h"

#include <algorithm>
#include <cmath>

#include "core/sim_math.h"
#include "sim/combat_math.h"
#include "sim/effects.h"

namespace fcop {

using namespace combat_math;

namespace {

constexpr float kCircle = 2 * 3.14159265f;
// The program draws a beam as if it were this many cells nearer, and never thinner than 3/4 of a pixel of its 640 to
// each side: that much of the distance.
constexpr float kNearer = 0.5f, kThinnest = 3 / 4096.0f;
constexpr float kDriftStep = 1 / 16.0f;  // of how far a point is off the line, times the drift, in one step
constexpr float kBody = 0.5f;            // half the height of what has no model, the program's own value

// One of n, each as likely.
int pick(const Chance& chance, int n) {
    return std::min(static_cast<int>(chance() * n), n - 1);
}

// Lays a strip in its full colour: two random walks across the line that goes this far, which come back to it towards
// the far end.
void lay(Arc::Strip& s, const EffectDef& d, const Vec3& from, const Vec3& way, float far_end, const Chance& chance) {
    const Vec3 across =
        std::abs(way.x) < 0.8f ? Vec3{0, -way.z, way.y} : Vec3{way.z, 0, -way.x};  // as the program picks it
    const Vec3 other = cross(way, across);
    const int pieces = d.beam.pieces;
    const Vec3 piece = way * (far_end / pieces);
    s.light = 1;
    s.at.assign(pieces + 1, from);
    s.way.assign(pieces + 1, {});
    s.at[pieces] = from + way * far_end;
    float a = 0, b = 0;
    for (int n = 1; n < pieces; ++n) {
        a += (pick(chance, 5) - 2) * 0.5f * d.spread;
        b += (pick(chance, 5) - 2) * 0.5f * d.spread;
        const Vec3 off = (across * a + other * b) * (1 - static_cast<float>(n - 1) / pieces);
        s.at[n] = from + piece * (n - 1 + (pick(chance, 3) + 1) * 0.5f) + off;
        s.way[n] = off * (d.beam.drift * kDriftStep);
    }
}

// Lays a strip anew. Program: it starts in the middle or at a vertex of the owner, and it ends at the player, on the
// floor below its start or at a point around the middle.
void lay(Arc::Strip& s, const Arc& arc, const Around& around, const Chance& chance) {
    const EffectDef& d = *arc.look;
    const Vec3 base = d.follows ? arc.centre : Vec3{};  // the strips are kept around it then
    Vec3 from = arc.centre, to;
    if (arc.shape && !arc.shape->empty()) from = from + (*arc.shape)[pick(chance, static_cast<int>(arc.shape->size()))];
    // Half of the lines go for a player who is within twice the range and half its height. The program would halve
    // that with look flag 0x40, which no definition has.
    if (d.beam.seeks && around.player && chance() < 0.5f &&
        length(around.at - arc.centre) < 2 * (arc.range + around.half)) {
        to = around.at;
    } else if (d.beam.grounded && around.ground) {
        // The highest or the lowest floor there, either as likely, and height 0 without one.
        const std::vector<float> floors = around.ground->heights(from.x, from.z);
        to = {from.x, floors.empty() ? 0 : chance() < 0.5f ? floors.front() : floors.back(), from.z};
    } else {
        const float up = chance() * kCircle, round = chance() * kCircle;
        to = arc.centre + Vec3{sim_math::sin(round) * sim_math::cos(up), -sim_math::sin(up),
                               sim_math::cos(round) * sim_math::cos(up)} *
                              arc.range;
    }
    lay(s, d, from - base, unit(to - from), length(to - from), chance);
}

}  // namespace

Arc strike(const EffectDef& look, const Vec3& at, std::uint32_t with, const Chance& chance, const Around& around,
           float half, Shape shape) {
    Arc arc;
    arc.range = look.beam.range > 0 ? look.beam.range : -look.beam.range * (half > 0 ? half : kBody);
    if (look.beam.rooted) arc.shape = std::move(shape);
    arc.look = &look;
    arc.with = with;
    arc.centre = at;
    // One without a time of its own lasts as long as what it goes with. vermutet: with nothing, until it has faded.
    arc.left = look.life > 0 ? look.life : with ? -1 : look.fade;
    arc.hold = look.beam.hold;
    arc.strips.resize(look.count);
    for (Arc::Strip& s : arc.strips) lay(s, arc, around, chance);
    return arc;
}

Arc flash(const EffectDef& look, const Vec3& from, const Vec3& to, const Chance& chance) {
    Arc arc;
    arc.look = &look;
    arc.centre = from;
    arc.left = arc.hold = look.fade;
    arc.strips.resize(1);
    lay(arc.strips[0], look, from, unit(to - from), length(to - from), chance);
    return arc;
}

bool step_arc(Arc& arc, const Chance& chance, const Around& around) {
    const EffectDef& d = *arc.look;
    if (arc.with && !arc.fed) {
        if (d.beam.ends || arc.left < 0) return false;
        arc.with = 0;  // it stays where that was last
    }
    arc.fed = false;
    if (arc.left >= 0) {
        arc.left -= kSeconds;
        if (arc.left <= 0) return false;
    }
    if (arc.fresh) {  // the program leaves a new beam alone for a step
        arc.fresh = false;
        return true;
    }
    arc.hold -= kSeconds;
    const bool due = arc.hold < 0;
    if (due) arc.hold = d.beam.hold;
    for (Arc::Strip& s : arc.strips) {
        if (d.fade > 0) s.light = std::max(0.0f, s.light - kSeconds / d.fade);
        if (due && chance() < 0.5f && !(d.beam.waits && s.light > 0)) lay(s, arc, around, chance);
        for (std::size_t n = 0; n < s.at.size(); ++n) s.at[n] = s.at[n] + s.way[n];
    }
    return true;
}

void add_arc(std::vector<TerrainVertex>& list, const Arc& arc, const Vec3& eye) {
    const EffectDef& d = *arc.look;
    const Vec3 base = d.follows ? arc.centre : Vec3{};
    struct Edge {
        TerrainVertex left, middle, right;
    };
    for (const Arc::Strip& s : arc.strips) {
        if (s.light <= 0) continue;
        // The program shows a colour twice as bright (128 is full).
        std::uint32_t color = 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8)
            color |= static_cast<std::uint32_t>(std::min((d.from >> shift & 255) * 2 * s.light, 255.0f)) << shift;
        const std::size_t last = s.at.size() - 1;
        // Bright along the middle, black at both edges, which lie across the line between a point's neighbours.
        const auto edge = [&](std::size_t n) {
            const Vec3 at = base + s.at[n];
            const float away = std::max(length(eye - at), 0.01f), part = static_cast<float>(n) / (last + 1);
            const float nearer = std::max(away - kNearer, away / 2);
            const float half = std::max(d.size / 2 * (d.beam.pointed ? 1 - part : 1), away * kThinnest);
            const Vec3 middle = eye + (at - eye) * (nearer / away);
            const Vec3 side =
                unit(cross(s.at[std::min(n + 1, last)] - s.at[n ? n - 1 : 0], eye - at)) * (half * nearer / away);
            const auto put = [](const Vec3& p, std::uint32_t c) { return TerrainVertex{p.x, p.y, p.z, c, 0, 0}; };
            return Edge{put(middle + side, 0xFF000000u), put(middle, color), put(middle - side, 0xFF000000u)};
        };
        Edge a = edge(0);
        for (std::size_t n = 1; n <= last; ++n) {
            const Edge b = edge(n);
            for (const TerrainVertex& v : {a.middle, a.left, b.left, a.middle, b.left, b.middle, a.middle, b.middle,
                                           b.right, a.middle, b.right, a.right})
                list.push_back(v);
            a = b;
        }
    }
}

}  // namespace fcop

#include <algorithm>
#include <cmath>
#include <numeric>

#include "data/scene_parts.h"
#include "sim/combat_math.h"
#include "sim/effects.h"
#include "sim/player.h"

// Class 90: what breaks flies apart as the faces of its own model, or tumbles away in one piece.
namespace fcop {
namespace {

constexpr float kSeconds = kStepTicks / 300.0f;
constexpr std::size_t kMostPieces = 200, kMostTrails = 64;  // the program's pools
constexpr float kTurnAround = 2 * 3.14159265f;
constexpr float kLongest = 10;  // of a piece that never comes down

// Program: a triangle's fourth corner is its first one once more, also for the middle.
Vec3 middle_of(const PosedFace& f) {
    const TerrainVertex &a = f.v[0], &b = f.v[1], &c = f.v[2], &d = f.v[f.face.corners == 4 ? 3 : 0];
    return {(a.x + b.x + c.x + d.x) / 4, (a.y + b.y + c.y + d.y) / 4, (a.z + b.z + c.z + d.z) / 4};
}

float away(const TerrainVertex& v, const Vec3& from) {
    return std::hypot(v.x - from.x, v.y - from.y, v.z - from.z);
}

// Program (AddPolygonCommand 0x427dd0): a flying face is lit by the normal of its first corner alone. One that takes a
// gray for each corner keeps in the others what the draw command held before: twice the texture in the second and the
// third (measured, left there by shadows and the HUD), anything in the fourth (assumption: as the first).
void light_piece(const ModelFace& face, TerrainVertex* v) {
    if (!face.smooth) return;
    for (int i = 1; i < face.corners; ++i) v[i].color = v[0].color;
    const bool gray = face.color == (face.color & 0xFF) * 0x010101;
    if (gray) v[1].color = v[2].color = scene_parts::vertex_color(face, 0xFFFFFF);
}

}  // namespace

std::vector<EffectEvent> by_part(const Scene& scene, EffectEvent event, double seconds) {
    const auto time = static_cast<float>(seconds);
    const auto found = std::find_if(scene.actors.begin(), scene.actors.end(),
                                    [&](const Actor& a) { return a.number == (event.actor & 0xFFFF); });
    const int kind = found != scene.actors.end() ? found->kind : 0;
    const bool path_turret = kind == 20;
    const bool in_parts = path_turret || kind == 8 || kind == 33 || kind == 36;
    if (event.column != 0 || !in_parts) {
        event.body = posed_body(scene, event.actor, time);
        return {event};
    }
    // Program (InitTurretActor 0x41bf90, CreateTurretPart 0x425fa0): two flags of a turret take the damage table from
    // its gun or from what stands below it, the gun of a path turret names its own.
    constexpr std::size_t kTurretFlags = 44, kGunTable = 57;
    constexpr int kSilentBase = 0x40, kSilentGun = 0x80;
    const int flags = path_turret ? 0 : found->u8(kTurretFlags);
    const auto shows = [](EffectEvent& e, int number) { (e.effect ? e.effect : e.table) = number; };
    std::vector<EffectEvent> out{event};
    for (const Instance& i : scene.instances) {
        if (i.actor != event.actor) continue;
        // The actor itself is the model of its first slot: the gun of a turret, the vehicle of a path turret.
        const bool itself = !found->slots.empty() && i.model == found->slots[0].number;
        EffectEvent part = event;
        if (!itself) part.kinds = 0, part.drops = 0;  // only what is hit remembers by what
        if (path_turret && !itself) shows(part, found->u8(kGunTable));
        if (flags & (itself ? kSilentGun : kSilentBase)) shows(part, 0);
        const Model& model = scene.models.at(i.model);
        if (!model.bounds.empty()) {
            part.at = apply(i.place, model.bounds[0].centre);
            part.radius = model.bounds[0].radius;
            part.half = model.bounds[0].half.y;
        }
        part.body = posed_body(scene, event.actor, time, &i);
        if (itself)
            out[0] = part;
        else
            out.push_back(part);
    }
    return out;
}

// Program (InitParticleVelocity 0x437b20).
Vec3 Effects::thrown(const EffectDef& look, const Vec3& out, const Vec3& away) {
    // What CheckActorDeath 0x41ba80 passes on for a soldier the player tears apart.
    constexpr float kAway = 50 * 8 * kDebrisSpeed;
    const float far = std::hypot(out.x, out.y, out.z);
    const float speed = far > 0 ? (look.speed + random() * look.debris.spread) / far : 0;
    // vermutet: angle[0] runs from east towards north.
    const float around = look.angle[0] * kTurnAround / 4096, up = look.angle[1] * kTurnAround / 4096;
    const float push = between(look.debris.push), with = look.debris.along * kAway;
    Vec3 way{out.x * speed, std::abs(out.y * speed), out.z * speed};
    way.x += std::cos(around) * std::cos(up) * push + away.x * with;
    way.y += std::sin(up) * push + away.y * with;
    way.z += std::sin(around) * std::cos(up) * push + away.z * with;
    if (look.debris.level) way.y = 0;
    return way;
}

void Effects::tear(const EffectDef& look, const Source& from, float floor) {
    if (limbs_.size() >= kMostLimbs) return;
    const auto units = [](float v, float unit) { return static_cast<int>(std::lround(v / unit)); };
    Limbs torn;
    torn.body = from.body;
    // Program (InitFragmentActor 0x429a40): from the middle of the model down to the floor, but in units half as long
    // as those of the limbs. So they sink through the floor before they count as landed.
    torn.floor = units(floor - from.body->origin.y - from.body->middle, kLimbUnit / 2);
    for (const PosedLimb& limb : from.body->limbs) {
        Limb l;
        const Vec3 way = thrown(look, apply(stand({}, kLimbHeading), limb.joint), from.away);
        // Back into the axes of the model.
        l.way = {units(-way.z, kDebrisSpeed), units(way.y, kDebrisSpeed), units(way.x, kDebrisSpeed)};
        l.spin = units(between(look.debris.spin), kDebrisSpin) >> 4;
        l.fall = units(between(look.debris.fall), kDebrisFall);
        torn.limbs.push_back(l);
    }
    limbs_.push_back(std::move(torn));
}

void Effects::shatter(int bank, const EffectDef& d, const Vec3& place, const Vec3& effect_offset, int depth,
                      const Source& from) {
    using combat_math::operator+;
    if (!from.body || from.body->faces.empty()) return;
    const PosedBody& body = *from.body;
    const std::size_t faces = body.faces.size();
    // Where the model stands, or what is left of it lies.
    const Vec3 origin = from.landed ? place : body.origin + effect_offset;
    float floor = origin.y;
    if (around_.ground) {
        float best = -1e9f;
        for (const float f : around_.ground->heights(origin.x, origin.z))
            if (f <= origin.y + 0.5f) best = std::max(best, f);
        if (best > -1e9f) floor = best;
    }
    if (d.debris.limbs && !from.landed && !body.limbs.empty()) return tear(d, from, floor);

    std::vector<std::size_t> picked(faces);
    std::iota(picked.begin(), picked.end(), std::size_t{0});
    std::size_t count = d.debris.whole ? 1 : d.count > 0 ? std::min<std::size_t>(d.count, faces) : faces;
    const EffectDef* const burn = look_up(bank, d.trail);
    for (std::size_t n = 0; n < count && pieces_.size() < kMostPieces; ++n) {
        Piece p;
        p.body = from.body;
        p.look = &d;
        p.bank = bank;
        p.depth = depth;
        Vec3 out{};
        if (d.debris.whole) {
            p.count = faces;
            p.origin = body.origin;
            p.at = origin;
        } else {
            std::swap(picked[n], picked[n + static_cast<std::size_t>(random() * (faces - n - 1))]);
            p.first = picked[n];
            p.count = 1;
            p.origin = middle_of(body.faces[p.first]);
            out = {p.origin.x - body.origin.x, p.origin.y - body.origin.y, p.origin.z - body.origin.z};
            p.at = {origin.x + out.x, origin.y + out.y, origin.z + out.z};
        }
        for (std::size_t f = p.first; f < p.first + p.count; ++f)
            for (int i = 0; i < body.faces[f].face.corners; ++i)
                p.radius = std::max(p.radius, away(body.faces[f].v[i], p.origin));
        p.way = thrown(d, out, from.away);
        p.turns = between(d.debris.spin);
        p.tips = between(d.debris.spin);
        p.fall = between(d.debris.fall);
        p.floor = floor;
        // Program: up to 255 ticks on top.
        p.life = d.life > 0 ? d.life + random() * 255 / 300 : kLongest;
        pieces_.push_back(p);
        if (!d.debris.whole && (d.trails < 0 || static_cast<int>(n) < d.trails) && burn && burn->kind == 87 &&
            burn->gap > 0 && trails_.size() < kMostTrails) {
            Trail t;
            t.look = burn;
            t.head = t.last = p.at;
            t.points.push_back({p.at, {}, 0, random() * kTurnAround});
            t.way = p.way;
            t.fall = p.fall;
            t.floor = p.floor;
            t.lasts = burn->lasts;
            trails_.push_back(t);
        }
    }
}

void Effects::step_pieces() {
    limbs_.erase(std::remove_if(limbs_.begin(), limbs_.end(), [](Limbs& l) { return !step_limbs(l); }), limbs_.end());
    std::vector<Piece> ended;
    std::size_t kept = 0;
    for (Piece& p : pieces_) {
        p.age += kSeconds;
        p.way.y -= p.fall * kSeconds;
        p.at = {p.at.x + p.way.x * kSeconds, p.at.y + p.way.y * kSeconds, p.at.z + p.way.z * kSeconds};
        p.turn += p.turns * kSeconds;
        p.tip += p.tips * kSeconds;
        if (p.at.y < p.floor || p.age >= p.life)
            ended.push_back(std::move(p));
        else
            pieces_[kept++] = std::move(p);
    }
    pieces_.resize(kept);
    // Program: every piece that is the whole model, and about half of the faces, end in an effect.
    for (const Piece& p : ended) {
        const int lands = p.look->debris.lands;
        if (!lands || (!p.look->debris.whole && random() < 0.5f)) continue;
        spawn(p.bank, lands, p.at, false, p.depth + 1, {0, false, 0, p.radius, {}, {}, false, 0, p.body, true});
    }
}

// Program: a piece is sorted half a cell nearer too (AddPolygonCommand 0x427dd0).
void add_pieces(SceneMesh& out, const std::vector<Piece>& pieces, const Camera& eye) {
    const ListSizes had = list_sizes(out);
    for (const Piece& p : pieces) {
        const float st = std::sin(p.turn), ct = std::cos(p.turn), sp = std::sin(p.tip), cp = std::cos(p.tip);
        for (std::size_t f = p.first; f < p.first + p.count; ++f) {
            const PosedFace& face = p.body->faces[f];
            TerrainVertex v[4] = {};
            for (int i = 0; i < face.face.corners; ++i) {
                v[i] = face.v[i];
                const float x = v[i].x - p.origin.x, y = v[i].y - p.origin.y, z = v[i].z - p.origin.z;
                const float high = y * cp - z * sp, deep = y * sp + z * cp;
                v[i].x = p.at.x + x * ct + deep * st;
                v[i].y = p.at.y + high;
                v[i].z = p.at.z - x * st + deep * ct;
            }
            if (!p.look->debris.whole) light_piece(face.face, v);
            add_face(out, face.face, v, true);
        }
    }
    sort_nearer(out, had, eye);
}

}  // namespace fcop

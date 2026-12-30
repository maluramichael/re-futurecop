#include <algorithm>
#include <cmath>

#include "data/mirror.h"
#include "data/scene.h"
#include "data/scene_parts.h"

namespace fcop {

using scene_parts::pose_at;
using scene_parts::pose_face;
using scene_parts::shift_texture;
using scene_parts::uv_of;
using scene_parts::vertex;
using scene_parts::vertex_color;

bool is_animated(const Model& model) {
    return model.frames > 1 || !model.uv_animations.empty() || !model.effects.empty() || model.mirrors;
}

void add_model(SceneMesh& out, const Model& model, const Transform& place, float time, const Camera& eye) {
    add_frame(out, model, place, frame_at(model, 0, time), time, eye);
}

void add_shadow(SceneMesh& out, const Model& model, const Transform& place, int frame, float ground) {
    // Program (DrawGroundShadow): 0x60 of each colour taken off in the middle (0x40 without a 3D card), less by the
    // height, nothing at the rim.
    const float height = place.t.y - ground, strength = 0x60 * (1 - height / 8);
    if (model.bounds.empty() || height < -1 / 32.0f || strength < 1) return;
    const FrameBound& box =
        model.bounds[std::min(static_cast<std::size_t>(std::max(frame, 0)), model.bounds.size() - 1)];
    const std::uint32_t dark = 0xFF000000u + static_cast<std::uint32_t>(strength) * 0x010101u;
    // The four tips a quarter past the box, the corners between them at three quarters of that.
    constexpr float kWay[8][2] = {{1, 0},  {0.75f, 0.75f},   {0, 1},  {-0.75f, 0.75f},
                                  {-1, 0}, {-0.75f, -0.75f}, {0, -1}, {0.75f, -0.75f}};
    const auto on_ground = [&](float x, float z, std::uint32_t color) {
        const Vec3 p = apply(place, {box.centre.x + x, 0, box.centre.z + z});
        // A hair above, or the ground shows through.
        return TerrainVertex{p.x, ground + 1 / 64.0f, p.z, color, 0, 0};
    };
    for (int i = 0; i < 8; ++i) {
        out.shadows.push_back(on_ground(0, 0, dark));
        for (const float* way : {kWay[i], kWay[(i + 1) % 8]})
            out.shadows.push_back(on_ground(way[0] * box.half.x * 1.25f, way[1] * box.half.z * 1.25f, 0xFF000000u));
    }
}

namespace {

std::vector<TerrainVertex>& list_of(SceneMesh& out, const ModelFace& face) {
    const int page = face.page < 0 || face.page >= kPages ? kPages : face.page;
    return face.blend == Blend::Add   ? out.add[page]
           : face.blend == Blend::Mix ? out.pages[page].translucent
                                      : out.pages[page].solid;
}

Vec3 along(const Vec3& p, const Vec3& a, float s, const Vec3& b = {}, float t = 0) {
    return {p.x + a.x * s + b.x * t, p.y + a.y * s + b.y * t, p.z + a.z * s + b.z * t};
}

// The middle colour of a glow with a colour animation, as the original steps it: a triangle wave, time in 1/300 s
// times speed, 4096 a round.
std::uint32_t swung(std::uint32_t from, std::uint32_t to, int speed, float time) {
    int u = static_cast<int>(static_cast<std::uint64_t>(time * 300) * speed & 0xFFF);
    if (u > 0x7FF) u = 0xFFF - u;
    std::uint32_t out = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const int a = (from >> shift) & 0xFF, b = (to >> shift) & 0xFF;
        out |= static_cast<std::uint32_t>(a + (b - a + 1) * u / 2048) << shift;
    }
    return out;
}

// ponytail: one size per effect and frame, no perspective thinning of small glows as the original does.
void add_effect(SceneMesh& out, const Model& model, const ModelEffect& effect, const std::vector<Vec3>& points,
                const std::vector<float>& radii, float time, const Camera& eye, const Shift& shift) {
    const ModelFace& face = effect.face;
    const float sy = std::sin(eye.yaw * kDegrees), cy = std::cos(eye.yaw * kDegrees);
    const float sp = std::sin(eye.pitch * kDegrees), cp = std::cos(eye.pitch * kDegrees);
    const Vec3 right{cy, 0, -sy}, up{-sy * sp, cp, -cy * sp};
    const Vec3 p = points[face.vertex[0]];
    const float r0 = radii[effect.radius[0]], r1 = radii[effect.radius[1]];
    std::vector<TerrainVertex>& list = list_of(out, face);

    if (effect.shape == ModelEffect::Shape::Glow) {
        // Twice the colour, as for other untextured faces; what goes past white comes out as a second glow.
        const std::uint8_t uv[2] = {};
        const auto channels = [](std::uint32_t rgb, int over) {
            std::uint32_t c = 0xFF000000;
            for (int shift = 0; shift < 24; shift += 8)
                c |= static_cast<std::uint32_t>(std::clamp(static_cast<int>((rgb >> shift) & 0xFF) * 2 - over, 0, 255))
                     << shift;
            return c;
        };
        const std::uint32_t inner =
            effect.speed ? swung(face.color, effect.swing_color, effect.speed, time) : face.color;
        for (const int over : {0, 255}) {
            const std::uint32_t middle = channels(inner, over), edge = channels(effect.edge_color, over);
            if (middle == 0xFF000000 && edge == 0xFF000000) continue;
            Vec3 last = along(p, right, r0);
            for (int i = 1; i <= effect.segments; ++i) {
                const float a = i * 2 * 3.14159265f / effect.segments;
                const Vec3 next = along(p, right, r0 * std::cos(a), up, r0 * std::sin(a));
                list.insert(list.end(), {vertex(p, middle, uv), vertex(next, edge, uv), vertex(last, edge, uv)});
                last = next;
            }
        }
        return;
    }

    // Corners in the order top left, top right, bottom right, bottom left of the texture.
    Vec3 corner[4];
    if (effect.shape == ModelEffect::Shape::Sprite) {
        corner[0] = along(p, right, -r0, up, r1);
        corner[1] = along(p, right, r0, up, r1);
        corner[2] = along(p, right, r0, up, -r1);
        corner[3] = along(p, right, -r0, up, -r1);
    } else {
        const Vec3 q = points[face.vertex[1]];
        const Vec3 line{q.x - p.x, q.y - p.y, q.z - p.z};
        const Vec3 view{(p.x + q.x) / 2 - eye.x, (p.y + q.y) / 2 - eye.y, (p.z + q.z) / 2 - eye.z};
        Vec3 side{line.y * view.z - line.z * view.y, line.z * view.x - line.x * view.z,
                  line.x * view.y - line.y * view.x};
        const float length = std::sqrt(side.x * side.x + side.y * side.y + side.z * side.z);
        side = length > 1e-6f ? Vec3{side.x / length, side.y / length, side.z / length} : right;
        corner[0] = along(p, side, r0);
        corner[1] = along(p, side, -r0);
        corner[2] = along(q, side, -r1);
        corner[3] = along(q, side, r1);
    }
    const std::uint8_t* uv = uv_of(model, face, time);
    TerrainVertex v[4];
    for (int i = 0; i < 4; ++i) v[i] = vertex(corner[i], vertex_color(face, face.color), uv + i * 2);
    shift_texture(v, 4, shift);
    list.insert(list.end(), {v[0], v[1], v[3], v[1], v[2], v[3]});
}

}  // namespace

// The corners go round the face.
void add_face(SceneMesh& out, const ModelFace& face, const TerrainVertex* v, bool two_sided) {
    std::vector<TerrainVertex>& list = list_of(out, face);
    const int last = face.corners - 1;
    list.insert(list.end(), {v[0], v[1], v[last]});
    if (face.corners == 4) list.insert(list.end(), {v[1], v[2], v[3]});
    if (!two_sided) return;
    list.insert(list.end(), {v[1], v[0], v[last]});
    if (face.corners == 4) list.insert(list.end(), {v[2], v[1], v[3]});
}

std::uint32_t lit_color(std::uint32_t rgb, const Vec3& normal) {
    // The direction to the light as the original has it: 1 east, 4 up, 2 south.
    const float dot = std::max(0.0f, (normal.x + normal.y * 4 - normal.z * 2) / std::sqrt(21.0f));
    std::uint32_t out = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const float c = 32 + dot * static_cast<float>((rgb >> shift) & 0xFF);
        out |= static_cast<std::uint32_t>(std::min(255.0f, c)) << shift;
    }
    return out;
}

Shift texture_shift(const Actor& a) {
    constexpr int kLastLiving = 38;  // definitions, effects, scenery and decals follow
    if (a.kind > kLastLiving || a.kind == 14 || a.kind == 34 || a.kind == 35 || a.fields.size() < 16) return {};
    return {a.u8(14), a.u8(15)};
}

namespace {

// Along the ray to the eye, so nothing moves on the screen.
TerrainVertex nearer(TerrainVertex v, const Camera& eye) {
    static constexpr float kNearer = 0.5f;  // cells, the bias 0x100 of 512 a cell
    const float x = eye.x - v.x, y = eye.y - v.y, z = eye.z - v.z;
    const float by = kNearer / std::max(kNearer, std::sqrt(x * x + y * y + z * z));
    v.x += x * by;
    v.y += y * by;
    v.z += z * by;
    return v;
}

void append_nearer(std::vector<TerrainVertex>& to, const std::vector<TerrainVertex>& from, std::size_t first,
                   const Camera& eye) {
    to.reserve(to.size() + from.size() - first);
    for (std::size_t i = first; i < from.size(); ++i) to.push_back(nearer(from[i], eye));
}

// Of the standing model added since had: a copy of its faces to sorted.cover, its light out of mesh into sorted.add.
void take_sorted(SceneMesh& mesh, const ListSizes& had, SceneMesh& sorted) {
    const auto copy = [](std::vector<TerrainVertex>& to, const std::vector<TerrainVertex>& from, std::size_t first) {
        to.insert(to.end(), from.begin() + first, from.end());
    };
    for (int page = 0; page < kModelPages; ++page) {
        copy(sorted.cover[page].solid, mesh.pages[page].solid, had[page][0]);
        copy(sorted.cover[page].translucent, mesh.pages[page].translucent, had[page][1]);
        copy(sorted.add[page], mesh.add[page], had[page][2]);
        mesh.add[page].resize(had[page][2]);
    }
}

}  // namespace

ListSizes list_sizes(const SceneMesh& mesh) {
    ListSizes sizes;
    for (int page = 0; page < kModelPages; ++page)
        sizes[page] = {mesh.pages[page].solid.size(), mesh.pages[page].translucent.size(), mesh.add[page].size()};
    return sizes;
}

void sort_nearer(SceneMesh& out, const ListSizes& had, const Camera& eye) {
    for (int page = 0; page < kModelPages; ++page) {
        append_nearer(out.cover[page].solid, out.pages[page].solid, had[page][0], eye);
        append_nearer(out.cover[page].translucent, out.pages[page].translucent, had[page][1], eye);
        std::vector<TerrainVertex>& added = out.add[page];
        for (std::size_t i = had[page][2]; i < added.size(); ++i) added[i] = nearer(added[i], eye);
    }
}

void cover_standing(SceneMesh& out, const SceneMesh& sorted, const Camera& eye) {
    for (int page = 0; page < kModelPages; ++page) {
        append_nearer(out.cover[page].solid, sorted.cover[page].solid, 0, eye);
        append_nearer(out.cover[page].translucent, sorted.cover[page].translucent, 0, eye);
        append_nearer(out.add[page], sorted.add[page], 0, eye);
    }
}

void add_frame(SceneMesh& out, const Model& model, const Transform& place, int frame, float time, const Camera& eye,
               const Shift& shift, bool sorted_nearer) {
    const ListSizes had = list_sizes(out);
    std::vector<Vec3> points, normals;
    pose_at(model, place, frame, points, normals);
    add_mirrors(out, model, {place, frame, points, normals}, eye);
    for (const ModelFace& face : model.faces) {
        if (face.group != 0) continue;
        TerrainVertex v[4] = {};
        pose_face(model, face, points, normals, time, shift, v);
        add_face(out, face, v);
    }
    if (!model.effects.empty()) {
        const std::vector<float>& radii =
            model.radii[std::min<std::size_t>(std::max(frame, 0), model.radii.size() - 1)];
        for (const ModelEffect& effect : model.effects)
            if (effect.face.group == 0) add_effect(out, model, effect, points, radii, time, eye, shift);
    }
    if (sorted_nearer) sort_nearer(out, had, eye);
}

namespace {

void add_screen(SceneMesh& out, const VideoScreen& s) {
    const int right = kVideoWidth - 1, bottom = kVideoHeight - 1;
    const int uv[4][2] = {{0, 0}, {right, 0}, {right, bottom}, {0, bottom}};
    ModelFace face;
    face.corners = 4;
    face.page = kVideoPage;
    TerrainVertex v[4];
    for (int i = 0; i < 4; ++i) {
        const std::uint8_t at[2] = {static_cast<std::uint8_t>(uv[i][0]), static_cast<std::uint8_t>(uv[i][1])};
        v[i] = vertex(s.corner[i], vertex_color(face, face.color), at);
    }
    add_face(out, face, v);
    if (!s.two_sided) return;
    std::swap(v[1], v[3]);
    add_face(out, face, v);
}

}  // namespace

void add_screens(SceneMesh& out, const Scene& scene) {
    for (const VideoScreen& s : scene.screens) add_screen(out, s);
}

SceneMesh scene_mesh(const Scene& scene, bool animated, float time, const Camera& eye, SceneMesh* sorted) {
    SceneMesh out;
    for (const Instance& i : scene.instances) {
        if (i.hidden) continue;
        const Model& model = scene.models.at(i.model);
        const Model* under = i.mount < 0 ? nullptr : &scene.models.at(i.parent);
        const bool rides = under && under->frames > 1;
        if ((is_animated(model) || rides || i.moves) != animated) continue;
        Transform place = i.place;
        if (rides) {
            // The parent is turned the same way, so only how far the mount has moved is left to add.
            const Vec3 from = apply(place, top_of(*under, i.mount, 0));
            const Vec3 to = apply(place, top_of(*under, i.mount, frame_at(*under, 0, time)));
            place.t = {place.t.x + to.x - from.x, place.t.y + to.y - from.y, place.t.z + to.z - from.z};
        }
        const ListSizes had = list_sizes(out);
        add_frame(out, model, place, shown_frame(i, model, time), time, eye, i.shift, animated && !i.flat);
        if (sorted && !animated && !i.flat) take_sorted(out, had, *sorted);
    }
    if (animated) return out;
    for (const Decal& d : scene.decals) {
        TerrainVertex v[4];
        for (int i = 0; i < 4; ++i) v[i] = vertex(d.corner[i], vertex_color(d.face, d.face.color), d.face.uv[i]);
        add_face(out, d.face, v);
    }
    return out;
}

}  // namespace fcop

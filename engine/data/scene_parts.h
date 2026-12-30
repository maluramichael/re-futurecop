#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

#include "data/scene.h"

// The corners of a posed model: what the drawn mesh and the body that flies apart have in common.
namespace fcop::scene_parts {

inline std::uint32_t shade(std::uint32_t rgb, bool doubled, std::uint32_t alpha) {
    std::uint32_t r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    if (doubled) {
        r = std::min(255u, r * 2);
        g = std::min(255u, g * 2);
        b = std::min(255u, b * 2);
    }
    return (alpha << 24) | (r << 16) | (g << 8) | b;
}

// The colour of a vertex. Untextured faces show twice the colour, as a white texel would; half blended ones half
// through.
inline std::uint32_t vertex_color(const ModelFace& face, std::uint32_t rgb) {
    const bool textured = face.page >= 0 && face.page < kPages;
    return shade(rgb, !textured, !textured && face.blend == Blend::Mix ? 0x80 : 0xFF);
}

// Program (RasterizePolygon 0x40d3d0): no channel of a corner goes below 7, so a disc with a black rim still has an
// edge.
inline std::uint32_t with_edge(std::uint32_t color) {
    constexpr std::uint32_t kLeast = 7;
    std::uint32_t out = color & 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) out |= std::max(color >> shift & 0xFF, kLeast) << shift;
    return out;
}

inline const std::uint8_t* uv_of(const Model& model, const ModelFace& face, float time) {
    if (face.uv_animation >= 0 && face.uv_animation < static_cast<int>(model.uv_animations.size())) {
        const UvAnimation& a = model.uv_animations[face.uv_animation];
        if (a.seconds > 0 && !a.frames.empty())
            return a.frames[static_cast<std::size_t>(time / a.seconds) % a.frames.size()].data();
    }
    return &face.uv[0][0];
}

// A model's texture coordinates are texel edges (a texel is hit at floor(u)), unlike the ground's texel centres. With
// the half pixel in projection_matrix this keeps the face above a seam from picking up its last, bright texel row
// (FUT-5477).
inline TerrainVertex vertex(const Vec3& p, std::uint32_t color, const std::uint8_t* uv) {
    return {p.x, p.y, p.z, color, uv[0] / static_cast<float>(kTextureSize), uv[1] / static_cast<float>(kTextureSize)};
}

// A face that leaves the page as a whole comes in again on the other side.
inline void shift_texture(TerrainVertex* v, int corners, const Shift& shift) {
    if (!shift.u && !shift.v) return;
    float least_u = 1, least_v = 1;
    for (int i = 0; i < corners; ++i) {
        v[i].u += shift.u / static_cast<float>(kTextureSize);
        v[i].v += shift.v / static_cast<float>(kTextureSize);
        least_u = std::min(least_u, v[i].u);
        least_v = std::min(least_v, v[i].v);
    }
    for (int i = 0; i < corners; ++i) {
        if (least_u >= 1) v[i].u -= 1;
        if (least_v >= 1) v[i].v -= 1;
    }
}

// A corner of a face of a model whose normal there points that way in the world.
inline std::uint32_t corner_color(const ModelFace& face, const Vec3& normal) {
    return vertex_color(face, face.lit ? lit_color(face.color, normal) : face.color);
}

// The corners of a face of a posed model, its points and normals in the world.
inline void pose_face(const Model& model, const ModelFace& face, const std::vector<Vec3>& points,
                      const std::vector<Vec3>& normals, float time, const Shift& shift, TerrainVertex* v) {
    const std::uint8_t* uv = uv_of(model, face, time);
    for (int i = 0; i < face.corners; ++i) {
        const std::size_t n = face.normal[face.smooth ? i : 0];
        v[i] = vertex(points[face.vertex[i]], corner_color(face, n < normals.size() ? normals[n] : Vec3{}), uv + i * 2);
    }
    shift_texture(v, face.corners, shift);
}

// The vertices and unit normals of one frame of a model standing at place.
inline void pose_at(const Model& model, const Transform& place, int frame, std::vector<Vec3>& points,
                    std::vector<Vec3>& normals) {
    points = pose(model, frame);
    normals = pose_normals(model, frame);
    for (Vec3& p : points) p = apply(place, p);
    Transform turn = place;
    turn.t = {};
    for (Vec3& n : normals) {
        n = apply(turn, n);
        const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
        if (length > 0) n = {n.x / length, n.y / length, n.z / length};  // scaled scenery
    }
}

}  // namespace fcop::scene_parts

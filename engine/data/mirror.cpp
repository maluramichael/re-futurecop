#include "data/mirror.h"

#include <algorithm>
#include <cmath>

namespace fcop {
namespace {

float dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Against the turn of the model: from the world to its axes.
Vec3 turned_back(const Transform& turn, const Vec3& v) {
    return {turn.m[0][0] * v.x + turn.m[1][0] * v.y + turn.m[2][0] * v.z,
            turn.m[0][1] * v.x + turn.m[1][1] * v.y + turn.m[2][1] * v.z,
            turn.m[0][2] * v.x + turn.m[1][2] * v.y + turn.m[2][2] * v.z};
}

// Right, up and ahead of the camera.
Vec3 seen_from(const Camera& eye, const Vec3& v) {
    const float sy = std::sin(eye.yaw * kDegrees), cy = std::cos(eye.yaw * kDegrees);
    const float sp = std::sin(eye.pitch * kDegrees), cp = std::cos(eye.pitch * kDegrees);
    return {v.x * cy - v.z * sy, -v.x * sy * sp + v.y * cp - v.z * cy * sp, v.x * sy * cp + v.y * sp + v.z * cy * cp};
}

}  // namespace

std::array<std::uint8_t, 2> mirror_texel(const Vec3& to_eye, const Vec3& normal, const Transform& turn) {
    const float twice = 2 * dot(to_eye, normal);
    Transform only_turn = turn;
    only_turn.t = {};
    const Vec3 ray =
        apply(only_turn, {twice * normal.x - to_eye.x, twice * normal.y - to_eye.y, twice * normal.z - to_eye.z});
    const float length = std::sqrt(dot(ray, ray));
    // 126 texels across, from the middle: to the south goes u, to the east v. Straight up and down look the same.
    const auto across = [length](float way) {
        const float at = length > 0 ? way / length : 0.0f;
        return static_cast<int>(std::clamp((at + 1) * 64, 0.0f, 125.0f));
    };
    return {static_cast<std::uint8_t>(across(-ray.z) + 1), static_cast<std::uint8_t>(across(ray.x) + 125)};
}

void add_mirrors(SceneMesh& out, const Model& model, const Transform& place, int frame, const std::vector<Vec3>& points,
                 const std::vector<Vec3>& normals, const Camera& eye) {
    if (!model.mirrors || normals.empty()) return;
    // Two oddities of the program: the eye counts at a quarter of its distance, and a model with a skeleton takes its
    // corners as they are before the bones move them, but its normals along the axes of the camera.
    Vec3 near_eye = turned_back(place, {eye.x - place.t.x, eye.y - place.t.y, eye.z - place.t.z});
    near_eye = {near_eye.x / 4, near_eye.y / 4, near_eye.z / 4};
    const bool skeleton = !model.bones.empty();
    const auto last_shape = static_cast<int>(model.shapes.size()) - 1;
    const std::vector<Vec3>& corners = model.shapes[skeleton ? 0 : std::clamp(frame, 0, last_shape)];
    for (const ModelFace& face : model.faces) {
        if (!face.mirrors || face.group != 0) continue;
        ModelFace picture;
        picture.corners = face.corners;
        picture.page = kMirrorPage;
        TerrainVertex v[4] = {};
        for (int i = 0; i < face.corners; ++i) {
            const Vec3 normal = face.normal[i] < normals.size() ? normals[face.normal[i]] : Vec3{};
            const Vec3 &corner = corners[face.vertex[i]], &at = points[face.vertex[i]];
            const std::array<std::uint8_t, 2> texel =
                mirror_texel({near_eye.x - corner.x, near_eye.y - corner.y, near_eye.z - corner.z},
                             skeleton ? seen_from(eye, normal) : turned_back(place, normal), place);
            v[i] = {at.x,
                    at.y,
                    at.z,
                    0xFF000000 | picture.color,
                    texel[0] / static_cast<float>(kTextureSize),
                    texel[1] / static_cast<float>(kTextureSize)};
        }
        if (!model.mirrors_mix) {
            add_face(out, picture, v);
            continue;
        }
        const int last = face.corners - 1;
        out.mirrors.insert(out.mirrors.end(), {v[0], v[1], v[last]});
        if (face.corners == 4) out.mirrors.insert(out.mirrors.end(), {v[1], v[2], v[3]});
    }
}

}  // namespace fcop

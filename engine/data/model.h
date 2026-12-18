#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "data/mission_file.h"

// A 3D model (Cobj): faces, textures, normals, skeleton or morph frames, animation tracks. Layout in docs/formate.md.
namespace fcop {

// Model space: cells (512 file units), x right, y up, z forward. A left-handed system like the world's.
struct Vec3 {
    float x = 0, y = 0, z = 0;
};

// Rotation (rows) and translation.
struct Transform {
    float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    Vec3 t;
};

Vec3 apply(const Transform& a, const Vec3& p);
Transform combine(const Transform& parent, const Transform& child);  // child first

enum class Blend { Solid, Mix, Add };

struct ModelFace {
    std::uint8_t vertex[4] = {}, normal[4] = {};
    std::uint8_t corners = 0;  // 3 or 4
    int page = -1;             // texture page (Cbmp number - 1), -1 untextured
    std::uint8_t uv[4][2] = {};
    std::uint32_t color = 0x808080;  // 0xRRGGBB, 0x80 neutral
    Blend blend = Blend::Solid;
    int uv_animation = -1;
};

struct UvAnimation {
    float seconds = 0;  // per frame
    std::vector<std::array<std::uint8_t, 8>> frames;
};

struct Bone {
    int parent = -1;
    std::uint8_t first_normal = 0, normals = 0, first_vertex = 0, vertices = 0;
    std::uint8_t constant = 0;   // bit 5..0: position x y z, rotation x y z hold their value
    std::int16_t value[6] = {};  // the value, or the start of its track in motion
};

struct Track {
    std::uint8_t next = 0, mode = 0, end = 0;
    std::uint16_t from = 0, to = 0;
    std::uint32_t frame_time = 0;  // 300 per second
};

struct Model {
    std::string error;                              // empty when the model was understood
    int frames = 1;                                 // of the skeleton or the morph animation
    std::vector<std::vector<Vec3>> shapes;          // vertices: one set, or one per morph frame
    std::vector<std::vector<Vec3>> normals;         // like shapes, unit length
    std::vector<ModelFace> faces;                   // triangles and quads
    std::size_t effects = 0;                        // stars, billboards and lines, not drawn
    std::vector<Bone> bones;                        // skeleton models: vertices are local to their bone
    std::vector<std::int16_t> motion;               // 3DMI
    std::array<int, 4> mounts = {-1, -1, -1, -1};   // vertex numbers where other models sit
    std::vector<std::array<Vec3, 4>> mount_tracks;  // 3DHS: the mounts per frame as the file has them
    std::vector<Track> tracks;
    std::vector<UvAnimation> uv_animations;
};

Model parse_model(const std::vector<std::uint8_t>& data);

// The transform of every bone in one frame.
std::vector<Transform> bone_transforms(const Model& model, int frame);
// The vertices in model space in one frame.
std::vector<Vec3> pose(const Model& model, int frame);
// Where a model mounted on slot sits in one frame.
Vec3 mount(const Model& model, int slot, int frame);
// The frame a model shows after time seconds, starting with this track. Without tracks all frames loop.
int frame_at(const Model& model, std::size_t track, float time);

}  // namespace fcop

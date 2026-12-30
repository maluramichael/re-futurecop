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
    std::uint8_t group = 0;    // actors show group 0; the others are parts they switch on
    int page = -1;             // texture page (Cbmp number - 1), -1 untextured
    std::uint8_t uv[4][2] = {};
    std::uint32_t color = 0x808080;  // 0xRRGGBB, 0x80 neutral
    bool lit = false;                // the colour is scaled by the angle to the light
    bool smooth = false;             // lit by the normal of each corner instead of the first one
    Blend blend = Blend::Solid;
    bool mirrors = false;     // the surroundings show behind it, see data/mirror.h
    std::uint16_t entry = 0;  // offset of the texture entry in 3DTL
    int uv_animation = -1;
};

// A face that always turns to the viewer: a textured rectangle on a vertex, a textured strip between two vertices,
// or a glow, a disc whose colour fades from the middle to the edge. Radii are indices into Model::radii.
struct ModelEffect {
    enum class Shape { Sprite, Line, Glow };
    Shape shape = Shape::Sprite;
    ModelFace face;                 // group, texture, colour and blending; vertex[0] and, for a line, vertex[1]
    std::uint8_t radius[2] = {};    // sprite: half width and half height, line: half width at either end, glow: radius
    std::uint8_t segments = 0;      // glow
    std::uint32_t edge_color = 0;   // glow
    std::uint32_t swing_color = 0;  // glow: with a speed, the middle colour swings between face.color and this one
    std::uint8_t speed = 0;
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
    std::uint32_t frame_time = 0;    // 300 per second
    std::uint8_t on_stop = 0;        // follows instead of next once the walker wants to do something else; 0 stands
    std::uint16_t signal_frame = 0;  // reaching this frame tells the actor signal, 0 nothing
    std::uint8_t signal = 0;
};

// One box of one frame (3DBB): its middle, its half sizes, the radius the trigger boxes are touched with and the
// one on the ground the contact between bodies looks at first.
struct FrameBound {
    Vec3 centre;
    float radius = 0;
    Vec3 half;
    float ground = 0;
};

struct Model {
    std::string error;                       // empty when the model was understood
    int frames = 1;                          // of the skeleton or the morph animation
    std::vector<std::vector<Vec3>> shapes;   // vertices: one set, or one per morph frame
    std::vector<std::vector<Vec3>> normals;  // like shapes, unit length
    std::vector<ModelFace> faces;            // triangles and quads
    std::vector<ModelEffect> effects;
    bool mirrors = false, mirrors_mix = false;      // has shiny faces; their picture is half blended itself
    std::vector<std::vector<float>> radii;          // 3DRL: the sizes of the effects in cells, like shapes
    std::vector<Bone> bones;                        // skeleton models: vertices are local to their bone
    std::vector<std::int16_t> motion;               // 3DMI
    std::array<int, 4> mounts = {-1, -1, -1, -1};   // vertex numbers where other models sit
    std::vector<std::array<Vec3, 4>> mount_tracks;  // 3DHS: the mounts per frame as the file has them
    std::vector<Track> tracks;
    // 3DBB: the box of every frame; with more than one box per frame the first holds the whole and the others its
    // parts, box k of frame f at k * layer + f, layer the number of boxes over `boxes`.
    std::vector<FrameBound> bounds;
    int boxes = 1;  // how many a frame has
    std::vector<UvAnimation> uv_animations;
};
// The box around the whole model in one frame, nullptr without any.
const FrameBound* frame_bound(const Model& model, int frame);

Model parse_model(const std::vector<std::uint8_t>& data);

// The turn by the three angles of a bone (4096 a turn), as the skeletons count them.
Transform bone_turn(float around_y, float around_x, float around_z);
// The transform of every bone in one frame.
std::vector<Transform> bone_transforms(const Model& model, int frame);
// The vertices in model space in one frame.
std::vector<Vec3> pose(const Model& model, int frame);
// The normals in model space in one frame, unit length.
std::vector<Vec3> pose_normals(const Model& model, int frame);
// Where a model mounted on slot sits in one frame.
Vec3 mount(const Model& model, int slot, int frame);
// The frame a model shows after time seconds, starting with this track. Without tracks all frames loop.
int frame_at(const Model& model, std::size_t track, float time);

}  // namespace fcop

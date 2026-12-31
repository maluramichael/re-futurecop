#include "data/model.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/sim_math.h"
#include "data/chunks.h"

namespace fcop {
namespace {

constexpr float kUnit = 1.0f / 512.0f;             // file units per cell
constexpr float kAngle = 3.14159265f / 2048.0f;    // 4096 per turn
constexpr float kUvSeconds = 0.001652018f;         // unit of the 3DTA frame time
constexpr float kClock = 300.0f;                   // AnmD time units per second
constexpr float kDefaultFrameSeconds = 1 / 10.0f;  // models with frames but no tracks
// A model holds a copy of its points for every frame: without limits a short file asks for gigabytes. Faces name
// their points with one byte, and no model of the CD has more than 30 frames.
constexpr std::size_t kMostPoints = 1024, kMostFrames = 1024;

int s16(const std::uint8_t* p) {
    return static_cast<std::int16_t>(le16(p));
}

// x, y, z and a padding word, in the axes of Vec3.
Vec3 from_file(const std::uint8_t* p) {
    return {s16(p) * kUnit, s16(p + 2) * kUnit, s16(p + 4) * kUnit};
}

// u32 frame number, u32 count, count x i16[4].
bool read_points(const Chunk& c, std::uint32_t& id, std::vector<Vec3>& out) {
    if (c.size < 8) return false;
    id = le32(c.data);
    const std::size_t count = le32(c.data + 4);
    if (count > kMostPoints || count > (c.size - 8) / 8) return false;
    out.resize(count);
    for (std::size_t i = 0; i < count; ++i) out[i] = from_file(c.data + 8 + i * 8);
    return true;
}

struct FaceType {
    std::size_t offset = 0;
    std::uint32_t color = 0;
    int page = -1;
    std::uint8_t uv[4][2] = {};
};

// u32 1, then entries of 4 bytes (untextured) or 16 bytes (textured).
bool read_face_types(const Chunk& c, std::vector<FaceType>& out) {
    for (std::size_t at = 4; at + 4 <= c.size;) {
        const std::uint8_t* e = c.data + at;
        FaceType type;
        type.offset = at - 4;
        type.color = (e[1] << 16) | (e[2] << 8) | e[3];
        if (e[0] == 1) {
            at += 4;
        } else if ((e[0] == 2 || e[0] == 3) && at + 16 <= c.size) {
            for (int i = 0; i < 4; ++i) {
                type.uv[i][0] = e[4 + i * 2];
                type.uv[i][1] = e[5 + i * 2];
            }
            type.page = static_cast<int>(le32(e + 12));
            at += 16;
        } else {
            return false;
        }
        out.push_back(type);
    }
    return true;
}

Blend blend_of(std::uint32_t mode, bool textured) {
    if (mode == 12 || mode == 13) return Blend::Add;
    if (mode == 11) return textured ? Blend::Solid : Blend::Mix;
    return (mode & 1) ? Blend::Mix : Blend::Solid;
}

// Texture, colour and lighting. The first byte of a face: bit 3 half transparent, bits 4..6 how it is coloured
// (0 flat gray, 1 flat, 2/3 lit per face, 4/5 lit per corner, even gray and odd coloured, 6 additive).
void shade_face(ModelFace& face, std::uint8_t flags, const FaceType& type) {
    face.entry = static_cast<std::uint16_t>(type.offset);
    face.page = type.page;
    std::copy(&type.uv[0][0], &type.uv[0][0] + 8, &face.uv[0][0]);
    const int shading = (flags >> 4) & 7;
    face.color = shading == 0 || shading == 2 || shading == 4 ? (type.color >> 16) * 0x010101 : type.color;
    if (shading == 7) face.color = 0;
    face.lit = shading >= 2 && shading <= 5;
    face.smooth = shading == 4 || shading == 5;
    face.blend = blend_of((flags >> 3) & 15, face.page >= 0);
}

// 3DAL (u32 count, then face number, speed and two colours) animates the middle colour of the glow with this number and
// overwrites the one in the face.
void swing_glow(ModelEffect& effect, ModelFace& face, const Chunk& swings, std::size_t number) {
    for (std::size_t at = 4; at + 8 <= swings.size; at += 8) {
        const std::uint8_t* s = swings.data + at;
        if (s[0] != number) continue;
        effect.speed = s[1];
        face.color = (s[2] << 16) | (s[3] << 8) | s[4];
        effect.swing_color = (s[5] << 16) | (s[6] << 8) | s[7];
    }
}

// 12 bytes: flags, kind and group (bit 7: shiny), u16 texture entry, 4 vertex numbers, 4 normal numbers. Effects reuse
// the last eight for their own values.
const char* read_faces(Model& model, const Chunk& c, const std::vector<FaceType>& types, const Chunk& swings) {
    if (c.size < 8 || le32(c.data + 4) > (c.size - 8) / 12) return "has a short face list";
    const std::size_t vertices = model.shapes.front().size();
    const std::size_t radii = model.radii.empty() ? 0 : model.radii.front().size();
    for (std::size_t i = 0; i < le32(c.data + 4); ++i) {
        const std::uint8_t* e = c.data + 8 + i * 12;
        const int kind = e[1] & 15;
        if (kind < 3 || kind > 8) return "has a face of unknown kind";
        ModelFace face;
        face.group = (e[1] >> 4) & 7;
        ModelEffect effect;
        if (kind == 8) {  // the entry offset is the number of segments, the normals are the colour of the edge
            effect.shape = ModelEffect::Shape::Glow;
            effect.segments = static_cast<std::uint8_t>(std::clamp<int>(le16(e + 2), 3, 16));
            effect.radius[0] = e[8];
            face.color = (e[5] << 16) | (e[6] << 8) | e[7];
            effect.edge_color = (e[9] << 16) | (e[10] << 8) | e[11];
            face.blend = Blend::Add;
            swing_glow(effect, face, swings, i);
        } else {
            const std::size_t offset = le16(e + 2);
            const auto type =
                std::find_if(types.begin(), types.end(), [offset](const FaceType& t) { return t.offset == offset; });
            if (type == types.end()) return "has a face without its texture entry";
            shade_face(face, e[0], *type);
        }
        if (kind <= 4) {
            face.corners = static_cast<std::uint8_t>(kind);
            for (int k = 0; k < 4; ++k) {
                face.vertex[k] = e[4 + k];
                face.normal[k] = e[8 + k];
            }
            face.mirrors = model.mirrors && (e[1] & 0x80);
            for (int k = 0; k < face.corners; ++k)
                if (face.vertex[k] >= vertices) return "has a face with a vertex it does not have";
            model.faces.push_back(face);
            continue;
        }
        face.vertex[0] = e[4];
        face.vertex[1] = kind == 7 ? e[5] : e[4];
        if (kind == 7) {
            effect.shape = ModelEffect::Shape::Line;
            effect.radius[0] = e[6];
            effect.radius[1] = e[7];
        } else if (kind != 8) {  // 5 is square, 6 has its own height
            effect.radius[0] = e[6];
            effect.radius[1] = kind == 5 ? e[6] : e[7];
        }
        if (kind == 8) effect.radius[1] = effect.radius[0];
        if (face.vertex[0] >= vertices || face.vertex[1] >= vertices) return "has an effect on a missing vertex";
        if (effect.radius[0] >= radii || effect.radius[1] >= radii) return "has an effect without its size";
        effect.face = face;
        model.effects.push_back(effect);
    }
    return nullptr;
}

const char* read_uv_animations(Model& model, const Chunk& c) {
    if (c.size < 4) return "has a short 3DTA";
    const std::size_t count = le32(c.data);
    if (count > (c.size - 4) / 16) return "has a short 3DTA";
    const std::size_t pool = 4 + count * 16;
    for (std::size_t i = 0; i < count; ++i) {
        const std::uint8_t* e = c.data + 4 + i * 16;
        const std::size_t frames = e[0], uvs = le32(e + 8), entry = le32(e + 12) - 4;
        // Not pool + uvs + ...: in 32 bit that sum wraps around.
        if (uvs > c.size - pool || frames * 8 > c.size - pool - uvs) return "has UV frames outside 3DTA";
        UvAnimation animation;
        animation.seconds = le16(e + 4) * kUvSeconds;
        animation.frames.resize(frames);
        for (std::size_t f = 0; f < frames; ++f)
            std::copy_n(c.data + pool + uvs + f * 8, 8, animation.frames[f].begin());
        // The faces that use this texture entry.
        for (ModelFace& face : model.faces)
            if (face.entry == entry) face.uv_animation = static_cast<int>(i);
        for (ModelEffect& effect : model.effects)
            if (effect.shape != ModelEffect::Shape::Glow && effect.face.entry == entry)
                effect.face.uv_animation = static_cast<int>(i);
        model.uv_animations.push_back(std::move(animation));
    }
    return nullptr;
}

// The vertex, normal and size lists of every frame, the bounding boxes, and in which order 3DRF names the frames.
struct FrameLists {
    std::vector<std::pair<std::uint32_t, std::vector<Vec3>>> vertex_sets, normal_sets;
    std::vector<std::pair<std::uint32_t, std::vector<float>>> radius_sets;
    std::vector<std::uint32_t> vertex_order, normal_order, radius_order;
};

// u32 boxes a frame, u32 count, count x 8 x i16: middle, half sizes, two radii.
void read_boxes(Model& model, const Chunk& c) {
    if (c.size < 8) return;
    model.boxes = std::max<int>(1, static_cast<int>(le32(c.data)));
    if (le32(c.data + 4) > (c.size - 8) / 16) return;
    for (std::uint32_t i = 0; i < le32(c.data + 4); ++i) {
        const std::uint8_t* p = c.data + 8 + i * 16;
        const auto cells = [p](int at) { return static_cast<std::int16_t>(le16(p + at)) / 512.0f; };
        model.bounds.push_back({{cells(0), cells(2), cells(4)}, cells(12), {cells(6), cells(8), cells(10)}, cells(14)});
    }
}

const char* read_frame_order(FrameLists& lists, const Chunk& c) {
    if (c.size < 12 || le32(c.data + 8) > (c.size - 12) / 4) return "has a short 3DRF";
    std::vector<std::uint32_t>* order = le32(c.data) == 1   ? &lists.vertex_order
                                        : le32(c.data) == 2 ? &lists.normal_order
                                        : le32(c.data) == 3 ? &lists.radius_order
                                                            : nullptr;
    if (!order) return nullptr;
    if (le32(c.data + 8) > kMostFrames - order->size()) return "names too many frames";
    for (std::size_t i = 0; i < le32(c.data + 8); ++i) order->push_back(le32(c.data + 12 + i * 4));
    return nullptr;
}

const char* read_frame_lists(Model& model, const std::vector<Chunk>& chunks, FrameLists& lists) {
    for (const Chunk& c : chunks) {
        if (c.tag == "4DVL" || c.tag == "4DNL") {
            std::uint32_t id = 0;
            std::vector<Vec3> points;
            if (!read_points(c, id, points)) return "has a damaged vertex or normal list";
            (c.tag == "4DVL" ? lists.vertex_sets : lists.normal_sets).emplace_back(id, std::move(points));
        } else if (c.tag == "3DRL") {  // u32 frame number, u32 count, count x u16
            if (c.size < 8 || le32(c.data + 4) > (c.size - 8) / 2) return "has a short 3DRL";
            std::vector<float> sizes(le32(c.data + 4));
            for (std::size_t i = 0; i < sizes.size(); ++i) sizes[i] = le16(c.data + 8 + i * 2) * kUnit;
            lists.radius_sets.emplace_back(le32(c.data), std::move(sizes));
        } else if (c.tag == "3DBB") {
            read_boxes(model, c);
        } else if (c.tag == "3DRF") {
            if (const char* bad = read_frame_order(lists, c)) return bad;
        }
    }
    return nullptr;
}

// The lists in the order of the frames.
const char* order_frames(Model& model, const FrameLists& lists) {
    const auto ordered = [](const auto& sets, const std::vector<std::uint32_t>& order, auto& out) {
        for (const std::uint32_t id : order) {
            const auto set = std::find_if(sets.begin(), sets.end(), [id](const auto& s) { return s.first == id; });
            if (set == sets.end() || set->second.size() != sets.front().second.size()) return false;
            out.push_back(set->second);
        }
        return !out.empty();
    };
    if (!ordered(lists.vertex_sets, lists.vertex_order, model.shapes)) return "has no vertices for a frame it names";
    if (!lists.normal_order.empty() && !ordered(lists.normal_sets, lists.normal_order, model.normals))
        return "has no normals for a frame it names";
    if (!lists.radius_order.empty() && !ordered(lists.radius_sets, lists.radius_order, model.radii))
        return "has no sizes for a frame it names";
    for (std::vector<Vec3>& set : model.normals)
        for (Vec3& n : set) {
            const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
            if (length > 0) n = {n.x / length, n.y / length, n.z / length};
        }
    return nullptr;
}

// 3DHY, 20 bytes a bone, and the motion of 3DMI.
const char* read_bones(Model& model, const Chunk& bones, const Chunk& motion) {
    if (bones.size < 4 || (bones.size - 4) % 20) return "has a damaged skeleton";
    std::vector<int> depth;
    for (std::size_t at = 4; at + 20 <= bones.size; at += 20) {
        const std::uint8_t* e = bones.data + at;
        Bone bone;
        bone.first_normal = e[1];
        bone.normals = e[2];
        bone.first_vertex = e[3];
        bone.vertices = e[4];
        bone.constant = e[7] & 0x3F;
        for (int i = 0; i < 6; ++i) bone.value[i] = static_cast<std::int16_t>(s16(e + 8 + i * 2));
        // The parent is the nearest bone before with one level less; level 1 is a root.
        for (std::size_t j = depth.size(); e[0] > 1 && j-- > 0;)
            if (depth[j] == e[0] - 1) {
                bone.parent = static_cast<int>(j);
                break;
            }
        if (std::size_t{bone.first_vertex} + bone.vertices > model.shapes.front().size())
            return "has a bone with vertices it does not have";
        depth.push_back(e[0]);
        model.bones.push_back(bone);
    }
    for (std::size_t at = 4; at + 2 <= motion.size; at += 2)
        model.motion.push_back(static_cast<std::int16_t>(s16(motion.data + at)));
    return nullptr;
}

bool motion_fits(const Model& model) {
    for (const Bone& bone : model.bones)
        for (int i = 0; i < 6; ++i)
            if (!(bone.constant & (32 >> i)) &&
                (bone.value[i] < 0 || static_cast<std::size_t>(bone.value[i]) + model.frames > model.motion.size()))
                return false;
    return true;
}

// The vertices of 4DGI where other models sit, and 3DHS, the mounts per frame.
const char* read_mounts(Model& model, const Chunk& info, const Chunk& mounts) {
    for (int i = 0; i < 4; ++i) {
        const std::uint8_t v = info.data[0x28 + i];
        if (v != 0xFF && v < model.shapes.front().size()) model.mounts[i] = v;
    }
    if (mounts.size < 4) return nullptr;
    const std::size_t channels = le32(mounts.data);
    if (!channels || channels > 4) return "has a damaged 3DHS";
    for (std::size_t at = 4; at + channels * 8 <= mounts.size; at += channels * 8) {
        std::array<Vec3, 4> frame = {};
        for (std::size_t c = 0; c < channels; ++c) frame[c] = from_file(mounts.data + at + c * 8);
        model.mount_tracks.push_back(frame);
    }
    return nullptr;
}

void read_tracks(Model& model, const Chunk& tracks) {
    for (std::size_t at = 4; at + 16 <= tracks.size; at += 16) {
        const std::uint8_t* e = tracks.data + at;
        model.tracks.push_back({e[0], e[1], e[2], static_cast<std::uint16_t>(le16(e + 4)),
                                static_cast<std::uint16_t>(le16(e + 6)), le32(e + 12), e[8],
                                static_cast<std::uint16_t>(le16(e + 10) & 0x3FF),
                                static_cast<std::uint8_t>((le16(e + 10) >> 10) & 0x3F)});
    }
}

const char* read_model(Model& model, const std::vector<Chunk>& chunks) {
    const Chunk info = find_chunk(chunks, "4DGI"), types_chunk = find_chunk(chunks, "3DTL"),
                faces = find_chunk(chunks, "3DQL"), bones = find_chunk(chunks, "3DHY"),
                motion = find_chunk(chunks, "3DMI"), mounts = find_chunk(chunks, "3DHS"),
                tracks = find_chunk(chunks, "AnmD"), uvs = find_chunk(chunks, "3DTA");
    if (info.size < 0x2C || !types_chunk.data || !faces.data) return "is missing 4DGI, 3DTL or 3DQL";

    FrameLists lists;
    if (const char* bad = read_frame_lists(model, chunks, lists)) return bad;
    if (const char* bad = order_frames(model, lists)) return bad;

    model.mirrors = le32(info.data + 4) & 0x40000000;
    model.mirrors_mix = le32(info.data + 4) & 0x20000000;
    std::vector<FaceType> types;
    if (!read_face_types(types_chunk, types)) return "has a texture entry of unknown kind";
    if (const char* bad = read_faces(model, faces, types, find_chunk(chunks, "3DAL"))) return bad;
    if (uvs.data)
        if (const char* bad = read_uv_animations(model, uvs)) return bad;
    if (bones.data)
        if (const char* bad = read_bones(model, bones, motion)) return bad;

    model.frames = std::max<int>(1, le16(info.data + 4));
    if (model.bones.empty()) model.frames = static_cast<int>(model.shapes.size());
    if (!motion_fits(model)) return "has a bone whose motion is outside 3DMI";
    if (const char* bad = read_mounts(model, info, mounts)) return bad;
    read_tracks(model, tracks);
    return nullptr;
}

Transform axis_turn(int axis, float angle) {
    Transform r;
    const float c = sim_math::cos(angle), s = sim_math::sin(angle);
    const int a = (axis + 1) % 3, b = (axis + 2) % 3;
    r.m[a][a] = c;
    r.m[a][b] = -s;
    r.m[b][a] = s;
    r.m[b][b] = c;
    return r;
}

}  // namespace

Vec3 apply(const Transform& a, const Vec3& p) {
    return {a.m[0][0] * p.x + a.m[0][1] * p.y + a.m[0][2] * p.z + a.t.x,
            a.m[1][0] * p.x + a.m[1][1] * p.y + a.m[1][2] * p.z + a.t.y,
            a.m[2][0] * p.x + a.m[2][1] * p.y + a.m[2][2] * p.z + a.t.z};
}

Transform combine(const Transform& parent, const Transform& child) {
    Transform out;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            out.m[i][j] =
                parent.m[i][0] * child.m[0][j] + parent.m[i][1] * child.m[1][j] + parent.m[i][2] * child.m[2][j];
    out.t = apply(parent, child.t);
    return out;
}

const FrameBound* frame_bound(const Model& model, int frame) {
    const int frames = static_cast<int>(model.bounds.size()) / std::max(model.boxes, 1);
    return frames ? &model.bounds[std::clamp(frame, 0, frames - 1)] : nullptr;
}

Model parse_model(const std::vector<std::uint8_t>& data) {
    Model model;
    const std::vector<Chunk> chunks = read_chunks(data);
    if (chunks.empty() || chunks.front().tag != "4DGI") {
        model.error = "does not start with 4DGI";
    } else if (const char* bad = read_model(model, chunks)) {
        model.error = bad;
    }
    return model;
}

// Turn about z, then y, then x, with x mirrored: the order and signs that reproduce the mounts in 3DHS.
Transform bone_turn(float around_y, float around_x, float around_z) {
    const Transform turn = combine(axis_turn(2, -around_z * kAngle),
                                   combine(axis_turn(1, -around_y * kAngle), axis_turn(0, around_x * kAngle)));
    Transform out;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) out.m[i][j] = ((i == 0) != (j == 0)) ? -turn.m[i][j] : turn.m[i][j];
    return out;
}

std::vector<Transform> bone_transforms(const Model& model, int frame) {
    std::vector<Transform> out;
    frame = std::clamp(frame, 0, std::max(model.frames, 1) - 1);  // the motion ends with the last frame
    for (const Bone& bone : model.bones) {
        float v[6];
        for (int i = 0; i < 6; ++i)
            v[i] = (bone.constant & (32 >> i)) ? bone.value[i] : model.motion[bone.value[i] + frame];
        Transform local = bone_turn(v[3], v[4], v[5]);
        local.t = {v[0] * kUnit, v[1] * kUnit, v[2] * kUnit};
        out.push_back(bone.parent < 0 ? local : combine(out[bone.parent], local));
    }
    return out;
}

std::vector<Vec3> pose(const Model& model, int frame) {
    if (model.shapes.empty()) return {};
    frame = std::clamp(frame, 0, model.frames - 1);
    if (model.bones.empty()) return model.shapes[frame];
    std::vector<Vec3> out = model.shapes.front();
    const std::vector<Transform> bones = bone_transforms(model, frame);
    for (std::size_t b = 0; b < model.bones.size(); ++b)
        for (std::size_t i = model.bones[b].first_vertex;
             i < std::size_t{model.bones[b].first_vertex} + model.bones[b].vertices; ++i)
            out[i] = apply(bones[b], model.shapes.front()[i]);
    return out;
}

std::vector<Vec3> pose_normals(const Model& model, int frame) {
    if (model.normals.empty()) return {};
    frame = std::clamp(frame, 0, model.frames - 1);
    if (model.bones.empty()) return model.normals[std::min<std::size_t>(frame, model.normals.size() - 1)];
    std::vector<Vec3> out = model.normals.front();
    const std::vector<Transform> bones = bone_transforms(model, frame);
    for (std::size_t b = 0; b < model.bones.size(); ++b)
        for (std::size_t i = model.bones[b].first_normal;
             i < std::min(out.size(), std::size_t{model.bones[b].first_normal} + model.bones[b].normals); ++i) {
            Transform turn = bones[b];
            turn.t = {};
            out[i] = apply(turn, model.normals.front()[i]);
        }
    return out;
}

Vec3 mount(const Model& model, int slot, int frame) {
    if (slot < 0 || slot > 3 || model.shapes.empty()) return {};
    if (!model.mount_tracks.empty())
        return model.mount_tracks[std::clamp<int>(frame, 0, static_cast<int>(model.mount_tracks.size()) - 1)][slot];
    if (model.mounts[slot] < 0) return {};
    return pose(model, frame)[model.mounts[slot]];
}

int frame_at(const Model& model, std::size_t track, float time) {
    if (model.frames < 2) return 0;
    if (model.tracks.empty()) return static_cast<int>(time / kDefaultFrameSeconds) % model.frames;
    const int last = model.frames - 1;
    // Follow the chain of tracks. A chain can run in a circle of several tracks (a walk); meeting the marked track
    // again takes the whole rounds out of the time. The mark moves on until it lies on the circle.
    std::size_t mark = track;
    float at_mark = time;
    int since = 0, reach = 1;
    for (int step = 0; step < 256; ++step) {
        if (track >= model.tracks.size()) return 0;
        const Track& t = model.tracks[track];
        const int count = std::abs(t.to - t.from) + 1, direction = t.to < t.from ? -1 : 1;
        const float per_frame = t.frame_time / kClock;
        if (t.mode == 0 || per_frame <= 0) return std::min<int>(t.from, last);
        float frames = time / per_frame;
        const bool again = t.end == 0 && t.next == track;
        if (again) frames = std::fmod(frames, static_cast<float>(count));
        if (t.end == 1) {  // back and forth
            frames = std::fmod(frames, static_cast<float>(std::max(1, 2 * count - 2)));
            if (frames >= count) frames = 2 * count - 2 - frames;
        }
        if (t.end == 2) frames = std::min(frames, static_cast<float>(count - 1));
        if (frames < count) return std::clamp(t.from + direction * static_cast<int>(frames), 0, last);
        time -= count * per_frame;
        track = t.next;
        if (track == mark) {
            time = std::fmod(time, at_mark - time);
            at_mark = time;
        } else if (++since == reach) {
            mark = track;
            at_mark = time;
            since = 0;
            reach *= 2;
        }
    }
    return 0;
}

}  // namespace fcop

#include "data/scene.h"

#include <algorithm>
#include <cmath>

#include "data/chunks.h"

namespace fcop {
namespace {

constexpr float kBam = 3.14159265f / 2048.0f;  // 4096 per turn
constexpr float kFx12Cells = 8.0f / 4096.0f;   // 4096 is one position unit of 8 cells

// Heading of a yaw field: 0 looks east, a quarter turn further south.
float heading_of(int bam) {
    return (1024 + bam) * kBam;
}

// Where the class keeps its yaw, height offset and floor choice. -1: it has none.
struct Layout {
    int yaw = -1, height = -1, floor = -1;
};

Layout layout_of(int kind) {
    switch (kind) {
        case 1:
            return {16, -1, 18};
        case 6:
        case 8:
        case 30:
        case 33:
        case 36:
            return {36, 38, 32};
        case 5:
        case 20:
        case 26:
        case 28:
            return {-1, 36, -1};
        case 10:
            return {34, -1, -1};
        case 11:
            return {18, -1, 16};  // height: 16.16 at 20, see place_height
        case 12:
            return {16, -1, -1};
        case 16:
        case 27:
            return {36, -1, -1};
        case 25:
            return {22, -1, -1};
        case 32:
            return {28, -1, 16};
        case 96:
            return {0, -1, -1};
        default:
            return {};
    }
}

// The floor the actor stands on: 1 picks the lowest, everything else the highest (vermutet, docs/formate.md).
float floor_height(const Ground& ground, const Actor& a, const Layout& l) {
    const std::vector<float> floors = ground.heights(a.east, -a.south);
    if (floors.empty()) return 0;
    return l.floor >= 0 && a.u8(l.floor) == 1 ? floors.front() : floors.back();
}

// The heading of a path follower: from its node towards the first linked one.
bool path_heading(const MissionFile& mission, const Actor& a, float& out) {
    for (const ActorSlot& slot : a.slots) {
        if (slot.type != "Cnet") continue;
        const Resource* r = find_resource(mission.resources, "Cnet", slot.number);
        if (!r) return false;
        const std::vector<Chunk> chunks = read_chunks(r->data);
        if (chunks.empty() || chunks.front().size < 8) return false;
        const Chunk& net = chunks.front();
        const std::size_t count = le16(net.data + 6);
        if (net.size < 8 + count * 12) return false;
        // Nodes: links, then east and south in 32nds of a cell.
        const auto at = [&net](std::size_t i, int offset) {
            return static_cast<std::int16_t>(le16(net.data + 8 + i * 12 + offset)) / 32.0f;
        };
        for (std::size_t i = 0; i < count; ++i) {
            if (std::abs(at(i, 6) - a.east) > 0.1f || std::abs(at(i, 8) - a.south) > 0.1f) continue;
            const std::size_t next = (le32(net.data + 8 + i * 12) >> 2) & 0x3FF;
            if (next >= count) return false;
            out = std::atan2(at(next, 6) - at(i, 6), at(i, 8) - at(next, 8));
            return true;
        }
    }
    return false;
}

// Where something sits on a model: its mount, or the top of the model when it has none.
Vec3 top_of(const Model& parent, int mount_slot, int frame) {
    if (parent.mounts[mount_slot] >= 0 || !parent.mount_tracks.empty()) return mount(parent, mount_slot, frame);
    Vec3 at;
    for (const Vec3& v : pose(parent, frame)) at.y = std::max(at.y, v.y);
    return at;
}

// ponytail: actors stand level and their parts sit where the parent's first frame puts them; tilting to the ground
// and following an animated parent come with the movement (S6, S8). Spawners that wait for a script are left out.
struct Builder {
    Scene& scene;
    std::uint32_t actor = 0;

    const Model* model(const Actor& a, std::size_t slot, std::uint32_t& number) const {
        if (slot >= a.slots.size() || a.slots[slot].type != "Cobj") return nullptr;
        number = a.slots[slot].number;
        const auto found = scene.models.find(number);
        return found == scene.models.end() ? nullptr : &found->second;
    }

    void put(std::uint32_t number, const Transform& place) { scene.instances.push_back({number, actor, place}); }

    // Puts the model of a slot on a mount of its parent, or on the top of the parent when it has none.
    const Model* stack(const Actor& a, std::size_t slot, const Model& parent, int mount_slot, const Transform& base,
                       float heading, Transform& place) {
        std::uint32_t number = 0;
        const Model* m = model(a, slot, number);
        if (!m) return nullptr;
        place = stand(apply(base, top_of(parent, mount_slot, 0)), heading);
        put(number, place);
        return m;
    }

    void place(const Actor& a, const MissionFile& mission, const Ground& ground) {
        const Layout l = layout_of(a.kind);
        float height = floor_height(ground, a, l);
        if (l.height >= 0) height += a.i16(l.height) * kFx12Cells;
        if (a.kind == 11) height += a.i32(20) / 65536.0f * 8;
        float heading = heading_of(l.yaw >= 0 ? a.i16(l.yaw) : 0);
        if (l.yaw < 0) path_heading(mission, a, heading);
        const Vec3 at{a.east, height, -a.south};
        const Transform here = stand(at, heading);
        actor = a.number;

        if (a.kind == 98 || a.kind == 99) return;  // their model is the projectile
        if (a.kind == 1) {
            for (const Part& part : walker_parts(scene, a, here, heading, 0, 0)) put(part.model, part.place);
            return;
        }

        std::uint32_t number = 0;
        if (a.kind == 8 || a.kind == 36 || a.kind == 33) {
            // Base below, then (class 33) the middle part, the gun on top; base and middle have their own yaw.
            const Model* base = model(a, 2, number);
            const Transform base_place = stand(at, base ? heading_of(a.i16(50)) : heading);
            if (base) put(number, base_place);
            Transform top = base_place, next;
            const Model* under = base;
            if (a.kind == 33 && under)
                if (const Model* middle = stack(a, 4, *under, 0, top, heading_of(a.i16(46)), next)) {
                    under = middle;
                    top = next;
                }
            if (under)
                stack(a, 0, *under, 0, top, heading, next);
            else if (model(a, 0, number))
                put(number, here);
            return;
        }
        const Model* body = model(a, 0, number);
        if (!body) return;
        put(number, here);
        const std::vector<std::size_t> extra = a.kind == 28   ? std::vector<std::size_t>{3, 4, 5, 6}
                                               : a.kind == 30 ? std::vector<std::size_t>{2, 3, 4}
                                               : a.kind == 20 ? std::vector<std::size_t>{3}
                                               : a.kind == 32 ? std::vector<std::size_t>{2}
                                                              : std::vector<std::size_t>{};
        for (std::size_t i = 0; i < extra.size(); ++i) {
            Transform unused;
            stack(a, extra[i], *body, static_cast<int>(i), here, heading, unused);
        }
    }
};

std::uint32_t shade(std::uint32_t rgb, bool doubled, std::uint32_t alpha) {
    std::uint32_t r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    if (doubled) {
        r = std::min(255u, r * 2);
        g = std::min(255u, g * 2);
        b = std::min(255u, b * 2);
    }
    return (alpha << 24) | (r << 16) | (g << 8) | b;
}

}  // namespace

Transform stand(const Vec3& at, float heading) {
    Transform out;
    const float s = std::sin(heading), c = std::cos(heading);
    out.m[0][0] = c;
    out.m[0][2] = s;
    out.m[2][0] = -s;
    out.m[2][2] = c;
    out.t = at;
    return out;
}

void enclose(Bounds& out, const Model& model, const Transform& place) {
    for (const Vec3& local : pose(model, 0)) {
        const Vec3 p = apply(place, local);
        out.low = {std::min(out.low.x, p.x), std::min(out.low.y, p.y), std::min(out.low.z, p.z)};
        out.high = {std::max(out.high.x, p.x), std::max(out.high.y, p.y), std::max(out.high.z, p.z)};
    }
}

Ground::Ground(const Terrain& terrain) {
    const auto add = [this](const std::vector<TerrainVertex>& list) {
        for (std::size_t i = 0; i + 2 < list.size(); i += 3) {
            const TerrainVertex &a = list[i], &b = list[i + 1], &c = list[i + 2];
            const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
            const float vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
            const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
            if (std::abs(ny) <= std::sqrt(nx * nx + nz * nz)) continue;  // a wall
            const int x = static_cast<int>(std::floor(std::min({a.x, b.x, c.x})));
            const int z = static_cast<int>(std::floor(std::min({a.z, b.z, c.z})));
            cells_[{x, z}].push_back({{a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z}});
        }
    };
    for (const TerrainMesh& mesh : terrain.meshes) {
        add(mesh.solid);
        add(mesh.translucent);
    }
}

std::vector<float> Ground::heights(float x, float z) const {
    std::vector<float> out;
    const auto found = cells_.find({static_cast<int>(std::floor(x)), static_cast<int>(std::floor(z))});
    if (found == cells_.end()) return out;
    for (const Triangle& t : found->second) {
        const float d = (t.b.z - t.c.z) * (t.a.x - t.c.x) + (t.c.x - t.b.x) * (t.a.z - t.c.z);
        if (std::abs(d) < 1e-6f) continue;
        const float u = ((t.b.z - t.c.z) * (x - t.c.x) + (t.c.x - t.b.x) * (z - t.c.z)) / d;
        const float v = ((t.c.z - t.a.z) * (x - t.c.x) + (t.a.x - t.c.x) * (z - t.c.z)) / d;
        if (u < -0.001f || v < -0.001f || u + v > 1.001f) continue;
        out.push_back(u * t.a.y + v * t.b.y + (1 - u - v) * t.c.y);
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<Part> walker_parts(const Scene& scene, const Actor& player, const Transform& legs, float heading,
                               int legs_frame, int cockpit_frame) {
    std::vector<Part> out;
    const auto find = [&](std::size_t slot, std::uint32_t& number) -> const Model* {
        if (slot >= player.slots.size() || player.slots[slot].type != "Cobj") return nullptr;
        number = player.slots[slot].number;
        const auto found = scene.models.find(number);
        return found == scene.models.end() ? nullptr : &found->second;
    };
    std::uint32_t number = 0;
    const Model* body = find(0, number);
    if (!body) return out;
    out.push_back({number, legs, legs_frame});
    const Model* cockpit = find(2, number);
    if (!cockpit) return out;
    const Transform on_legs = stand(apply(legs, top_of(*body, 0, legs_frame)), heading);
    out.push_back({number, on_legs, cockpit_frame});
    // Bones 2 and 4 of the cockpit carry no vertices of their own: the pods hang there.
    const std::vector<Transform> bones = bone_transforms(*cockpit, cockpit_frame);
    for (const std::size_t side : {2u, 4u})
        if (side < bones.size() && find(3, number)) out.push_back({number, combine(on_legs, bones[side]), 0});
    const Transform on_top = stand(apply(on_legs, top_of(*cockpit, 2, cockpit_frame)), heading);
    for (const std::size_t slot : {4u, 5u})
        if (find(slot, number)) out.push_back({number, on_top, 0});
    return out;
}

Scene build_scene(const MissionFile& mission, const Terrain& terrain) {
    Scene scene;
    for (const Resource& r : mission.resources) {
        if (r.type != "Cobj") continue;
        Model model = parse_model(r.data);
        if (!model.error.empty()) {
            scene.error = "Cobj " + std::to_string(r.number) + " " + model.error;
            return scene;
        }
        scene.models.emplace(r.number, std::move(model));
    }
    ActorList list = load_actors(mission);
    if (!list.error.empty()) {
        scene.error = list.error;
        return scene;
    }
    scene.actors = std::move(list.actors);
    const Ground ground(terrain);
    Builder builder{scene};
    for (const Actor& a : scene.actors)
        if (!a.disabled) builder.place(a, mission, ground);
    return scene;
}

bool is_animated(const Model& model) {
    return model.frames > 1 || !model.uv_animations.empty();
}

void add_model(SceneMesh& out, const Model& model, const Transform& place, float time) {
    add_frame(out, model, place, frame_at(model, 0, time), time);
}

void add_frame(SceneMesh& out, const Model& model, const Transform& place, int frame, float time) {
    std::vector<Vec3> points = pose(model, frame);
    for (Vec3& p : points) p = apply(place, p);
    for (const ModelFace& face : model.faces) {
        const int page = face.page < 0 || face.page >= kTexturePages ? kTexturePages : face.page;
        const bool textured = page < kTexturePages;
        // Untextured faces show twice the colour, as a white texel would; half blended ones half through.
        const std::uint32_t color = shade(face.color, !textured, !textured && face.blend == Blend::Mix ? 0x80 : 0xFF);
        const std::uint8_t* uv = &face.uv[0][0];
        if (face.uv_animation >= 0 && face.uv_animation < static_cast<int>(model.uv_animations.size())) {
            const UvAnimation& a = model.uv_animations[face.uv_animation];
            if (a.seconds > 0 && !a.frames.empty())
                uv = a.frames[static_cast<std::size_t>(time / a.seconds) % a.frames.size()].data();
        }
        TerrainVertex v[4] = {};
        for (int i = 0; i < face.corners; ++i) {
            const Vec3& p = points[face.vertex[i]];
            v[i] = {p.x, p.y, p.z, color, (uv[i * 2] + 0.5f) / kTextureSize, (uv[i * 2 + 1] + 0.5f) / kTextureSize};
        }
        std::vector<TerrainVertex>& list = face.blend == Blend::Add   ? out.add[page]
                                           : face.blend == Blend::Mix ? out.pages[page].translucent
                                                                      : out.pages[page].solid;
        list.insert(list.end(), {v[0], v[1], v[face.corners - 1]});
        if (face.corners == 4) list.insert(list.end(), {v[1], v[2], v[3]});
    }
}

SceneMesh scene_mesh(const Scene& scene, bool animated, float time) {
    SceneMesh out;
    for (const Instance& i : scene.instances) {
        const Model& model = scene.models.at(i.model);
        if (is_animated(model) == animated) add_model(out, model, i.place, time);
    }
    return out;
}

}  // namespace fcop

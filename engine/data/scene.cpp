#include "data/scene.h"

#include <algorithm>
#include <cmath>

#include "core/sim_math.h"
#include "data/chunks.h"
#include "data/mirror.h"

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
            return {22, 20, 18};
        case 32:
            return {28, -1, 16};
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

// The texture rectangles of the decals (Cdcs): a count, then per id u, v, width, height, page, two unknown bytes
// and the id.
std::map<int, std::array<std::uint8_t, 5>> decal_textures(const MissionFile& mission) {
    std::map<int, std::array<std::uint8_t, 5>> out;
    for (const Resource& r : mission.resources) {
        if (r.type != "Cdcs") continue;
        for (const Chunk& c : read_chunks(r.data)) {
            const std::size_t count = c.size < 4 ? 0 : le32(c.data);
            for (std::size_t i = 0; i < count && 12 + i * 8 <= c.size; ++i) {
                const std::uint8_t* e = c.data + 4 + i * 8;
                out[e[7]] = {e[0], e[1], e[2], e[3], e[4]};
            }
        }
    }
    return out;
}

// A point turned by the three angles of an actor as the original does it: around the east axis, then the south
// axis, then the vertical one. The point is in the original's axes (x south, y up, z east); a model's own axes
// are turned as they are, so a yaw of 0 looks east.
Vec3 turn_original(Vec3 v, int yaw, int tilt, int roll) {
    const auto turn = [](float& a, float& b, int angle) {
        const float r = angle * 360.0f / 4096 * kDegrees, s = sim_math::sin(r), c = sim_math::cos(r), x = a, y = b;
        a = x * c - y * s;
        b = x * s + y * c;
    };
    turn(v.x, v.y, roll);
    turn(v.y, v.z, tilt);
    turn(v.z, v.x, yaw);
    return v;
}

// The floor rule of the original: 0 takes the highest floor, 1 the lowest, 2 and more count from below, a
// negative mode none.
float floor_level(const Ground& ground, float x, float z, int mode) {
    const std::vector<float> floors = ground.heights(x, z);
    if (mode < 0 || floors.empty()) return 0;
    if (mode >= 2) return floors[std::min<std::size_t>(mode - 2, floors.size() - 1)];
    return mode == 1 ? floors.front() : floors.back();
}
float floor_level(const Ground& ground, const Actor& a, int mode) {
    return floor_level(ground, a.east, -a.south, mode);
}

// A count, then per node three links of ten bits from bit 2, a fourth one, east and south in 32nds of a cell and the
// height: the low four bits choose the floor, with 5 there the whole value is the height in 512ths of a cell.
std::vector<PathNode> path_nodes(const Resource& r, const Ground& ground) {
    std::vector<PathNode> out;
    const std::vector<Chunk> chunks = read_chunks(r.data);
    if (chunks.empty() || chunks.front().size < 8) return out;
    const Chunk& net = chunks.front();
    const std::size_t count = le16(net.data + 6);
    if (net.size < 8 + count * 12) return out;
    for (std::size_t i = 0; i < count; ++i) {
        const std::uint8_t* e = net.data + 8 + i * 12;
        const auto cells = [e](int offset) { return static_cast<std::int16_t>(le16(e + offset)) / 32.0f; };
        const std::uint32_t links = le32(e);
        const std::uint32_t link[4] = {(links >> 2) & 0x3FF, (links >> 12) & 0x3FF, links >> 22,
                                       static_cast<std::uint32_t>(le16(e + 4) >> 6)};
        PathNode n;
        n.at = {cells(6), 0, -cells(8)};
        const auto height = static_cast<std::int16_t>(le16(e + 10));
        const int mode = height & 0xF;
        n.at.y = mode == 5 ? height / 512.0f : floor_level(ground, n.at.x, n.at.z, mode);
        n.blocked = (e[0] & 2) != 0;
        for (int k = 0; k < 4; ++k) n.link[k] = link[k] < count ? static_cast<int>(link[k]) : -1;
        out.push_back(n);
    }
    return out;
}

// A path follower starts on a node of its path: the height of that node, and the heading towards the first linked one.
bool path_start(const Scene& scene, const Actor& a, float& heading, float& height) {
    for (const ActorSlot& slot : a.slots) {
        if (slot.type != "Cnet") continue;
        const auto found = scene.paths.find(slot.number);
        if (found == scene.paths.end()) return false;
        for (const PathNode& n : found->second) {
            if (std::abs(n.at.x - a.east) > 0.1f || std::abs(n.at.z + a.south) > 0.1f) continue;
            height = n.at.y;
            if (n.link[0] < 0) return true;
            const Vec3& to = found->second[n.link[0]].at;
            heading = sim_math::atan2(to.x - n.at.x, to.z - n.at.z);
            return true;
        }
    }
    return false;
}

// ponytail: actors stand level and their parts sit where the parent's first frame puts them; tilting to the ground
// and following an animated parent come with the movement (S6, S8). Spawners that wait for a script are left out.
struct Builder {
    Scene& scene;
    std::map<int, std::array<std::uint8_t, 5>> textures = {};  // of the decals
    std::uint32_t actor = 0;
    Shift shift = {};

    // Fields: flags, texture id, height over the floor, width, height, three angles, floor, colour.
    void decal(const Actor& a, const Ground& ground) {
        const auto found = textures.find(a.u8(1));
        const int width = a.i16(4), height = a.i16(6);
        if (found == textures.end() || found->second[4] >= kTexturePages || (width < 64 && height < 64)) return;
        const std::array<std::uint8_t, 5>& t = found->second;

        Decal d;
        d.actor = a.number;
        const int flags = a.u8(0);
        d.face.corners = 4;
        d.face.page = t[4];
        d.face.blend = flags & 0x10 ? Blend::Add : flags & 0x02 ? Blend::Mix : Blend::Solid;
        // Only the flag 0x10 takes the three bytes as a colour, the others the first one as gray.
        d.face.color = flags & 0x10 ? static_cast<std::uint32_t>(a.u8(15) << 16 | a.u8(16) << 8 | a.u8(17))
                                    : static_cast<std::uint32_t>(a.u8(15) * 0x010101);
        const int u = t[0], v = t[1], right = u + std::max(1, int{t[2]}) - 1, bottom = v + std::max(1, int{t[3]}) - 1;
        const int uv[4][2] = {{u, v}, {right, v}, {right, bottom}, {u, bottom}};
        // The texture runs to the right over the actor's height and down over its width, both in model units.
        const float across = height / 1024.0f, down = width / 1024.0f;
        const float corner[4][2] = {{-across, down}, {across, down}, {across, -down}, {-across, -down}};
        const int yaw = a.i16(8), tilt = a.i16(10), roll = a.i16(12);
        // A hair off the surface, or floor and wall show through.
        const Vec3 lift = turn_original({0, 1 / 256.0f, 0}, yaw, tilt, roll);
        const float level = floor_level(ground, a, static_cast<std::int8_t>(a.u8(14)));
        const Vec3 at{a.east, level + a.i16(2) / 512.0f, -a.south};
        for (int i = 0; i < 4; ++i) {
            const Vec3 p = turn_original({corner[i][0], 0, corner[i][1]}, yaw, tilt, roll);
            d.corner[i] = {at.x + p.z + lift.z, at.y + p.y + lift.y, at.z - p.x - lift.x};
            d.face.uv[i][0] = static_cast<std::uint8_t>(uv[i][0]);
            d.face.uv[i][1] = static_cast<std::uint8_t>(uv[i][1]);
        }
        scene.decals.push_back(d);
    }

    const Model* model(const Actor& a, std::size_t slot, std::uint32_t& number) const {
        if (slot >= a.slots.size() || a.slots[slot].type != "Cobj") return nullptr;
        number = a.slots[slot].number;
        const auto found = scene.models.find(number);
        return found == scene.models.end() ? nullptr : &found->second;
    }

    void put(std::uint32_t number, const Transform& place) {
        scene.instances.push_back({number, actor, place});
        scene.instances.back().shift = shift;
    }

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

    // Fields: 16 width and height in 1/512 cells, 20 yaw, tilt and roll, 26 height of the middle over the floor,
    // 28 flags (1 two sided).
    void screen(const Actor& a, const Ground& ground) {
        const float right = a.i16(16) / 1024.0f, up = a.i16(18) / 1024.0f;
        const Vec3 local[4] = {{right, up, 0}, {-right, up, 0}, {-right, -up, 0}, {right, -up, 0}};
        const Vec3 at{a.east, floor_level(ground, a, 1) + a.i16(26) / 512.0f, -a.south};
        VideoScreen s;
        s.actor = a.number;
        s.two_sided = a.u8(28) & 1;
        // A hair in front of the wall behind it, or the two show through each other.
        const Vec3 lift = turn_original({0, 0, 1 / 256.0f}, a.i16(20), a.i16(22), a.i16(24));
        for (int i = 0; i < 4; ++i) {
            const Vec3 p = turn_original(local[i], a.i16(20), a.i16(22), a.i16(24));
            s.corner[i] = {at.x + p.z + lift.z, at.y + p.y + lift.y, at.z - p.x - lift.x};
        }
        scene.screens.push_back(s);
    }

    // Fields: half sizes east, south and up in 1024ths of a cell, the floor, flags, whom it waits for.
    void trigger(const Actor& a, const Ground& ground) {
        const auto half = [&](std::size_t at) { return a.i16(at) / 1024.0f; };
        const float level = floor_level(ground, a, static_cast<std::int8_t>(a.u8(6)));
        // The game keeps the middle in 32nds of a cell, cut off.
        const auto cut = [](float v) { return std::floor(v * 32) / 32; };
        scene.triggers.push_back(
            {a.number, {cut(a.east), level, -cut(a.south)}, {half(0), half(4), half(2)}, a.u8(7), a.i16(8)});
    }

    // Fields behind the ones every actor has: radius, floor, flags, how it knows whom it waits for and that value.
    void contact(const Actor& a, const Ground& ground) {
        const float radius = a.i16(16) / 512.0f;
        const float level = floor_level(ground, a, a.i16(18));
        if (a.u8(21) == 0) return;  // waits for nobody
        scene.triggers.push_back(
            {a.number, {a.east, level, -a.south}, {radius, radius, radius}, a.u8(20), a.i16(22), a.u8(21)});
        TriggerBox& box = scene.triggers.back();
        box.hurts = a.i16(6);
        if (a.kind != 38) return;
        // Class 38: the actor it rides on, the part plus one, and its whole sizes along x, y and z of that model.
        box.rides = static_cast<std::uint32_t>(a.i16(24));
        box.part = static_cast<std::int8_t>(a.u8(26)) - 1;
        box.half = {a.i16(30) / 1024.0f, a.i16(32) / 1024.0f, a.i16(28) / 1024.0f};
    }

    // Fields: where to (east and south in 4096ths of a cell, height over the floor there, its floor), own floor, filter
    // type and value (who may use it: 1 an actor class, 2 an actor number), radius, own height over the floor. The
    // radius and the heights are 512ths of a cell. Read in the program, the destination measured in the original.
    void teleporter(const Actor& a, const Ground& ground) {
        const float radius = a.i16(32) / 512.0f;
        const float level = floor_level(ground, a, a.u8(27)) + a.i16(34) / 512.0f;
        scene.triggers.push_back({a.number,
                                  {a.east, level, -a.south},
                                  {radius, radius, radius},
                                  kBoxStays | (a.spawner && a.disabled ? kBoxOff : 0),
                                  a.i16(30),
                                  a.u8(29) == 2 ? kByActor : kByClass});
        TriggerBox& box = scene.triggers.back();
        const float east = a.i32(16) / 4096.0f, north = -a.i32(20) / 4096.0f;
        box.sends = true;
        box.to = {east, floor_level(ground, east, north, a.u8(26)) + a.i16(24) / 512.0f, north};
    }

    // Fields: yaw, roll, tilt, height over the floor, floor, flags, speed, size along x, y and z in 64ths.
    void scenery(const Actor& a, const Ground& ground) {
        std::uint32_t number = 0;
        if (!model(a, 0, number)) return;
        actor = a.number;
        // A negative angle means a random one; the engine takes 0. Flag 0x40 keeps the roll for the animation.
        const int yaw = std::max(0, a.i16(0)), tilt = std::max(0, a.i16(4));
        const int roll = a.u8(9) & 0x40 ? 0 : std::max(0, a.i16(2));
        Transform place;
        for (int axis = 0; axis < 3; ++axis) {
            const std::size_t at = 11 + static_cast<std::size_t>(axis);
            const float size = at < a.fields.size() ? static_cast<std::int8_t>(a.u8(at)) / 64.0f : 1.0f;
            const Vec3 v =
                turn_original({axis == 0 ? size : 0, axis == 1 ? size : 0, axis == 2 ? size : 0}, yaw, tilt, roll);
            place.m[0][axis] = v.z;
            place.m[1][axis] = v.y;
            place.m[2][axis] = -v.x;
        }
        const float level = floor_level(ground, a, static_cast<std::int8_t>(a.u8(8)));
        place.t = {a.east, level + a.i16(6) / 512.0f, -a.south};
        const std::size_t first = scene.instances.size();
        put(number, place);
        // Flag 0x10: out of sight until a script shows it.
        for (std::size_t i = first; i < scene.instances.size(); ++i) scene.instances[i].hidden = a.u8(9) & 0x10;
    }

    // Turrets with flag 1 and path movers with the flags 0x100 or 0x200 lean with the floor under them.
    // ponytail: 0x100 follows the slope of the path in the original, which is the floor's at its start.
    void place(const Actor& a, const Ground& ground) {
        const std::size_t first = scene.instances.size();
        shift = texture_shift(a);
        stand_actor(a, ground);
        const bool turret = a.kind == 8 || a.kind == 33 || a.kind == 36;
        const bool mover = a.kind == 5 || a.kind == 6 || a.kind == 9;
        if (!((turret && a.u8(48) & 1) || (mover && a.i16(32) & 0x300)) || first == scene.instances.size()) return;
        const Vec3 at = scene.instances[first].place.t;
        const Vec3 n = ground.normal(at.x, at.z, at.y);
        // The shortest turn from straight up to the normal, around the point on the floor.
        const float k = 1 / (1 + n.y);
        Transform lean;
        const float m[3][3] = {
            {1 - n.x * n.x * k, n.x, -n.x * n.z * k}, {-n.x, n.y, -n.z}, {-n.x * n.z * k, n.z, 1 - n.z * n.z * k}};
        std::copy(&m[0][0], &m[0][0] + 9, &lean.m[0][0]);
        const Vec3 turned = apply(lean, at);
        lean.t = {at.x - turned.x, at.y - turned.y, at.z - turned.z};
        for (std::size_t i = first; i < scene.instances.size(); ++i)
            scene.instances[i].place = combine(lean, scene.instances[i].place);
    }

    void stand_actor(const Actor& a, const Ground& ground) {
        if (a.kind == 95) return trigger(a, ground);
        if (a.kind == 14 || a.kind == 38) return contact(a, ground);
        if (a.kind == 29) return teleporter(a, ground);
        if (a.kind == 97) return decal(a, ground);
        if (a.kind == 96) return scenery(a, ground);
        if (a.kind == 34) return screen(a, ground);
        const Layout l = layout_of(a.kind);
        float height = floor_height(ground, a, l);
        float heading = heading_of(l.yaw >= 0 ? a.i16(l.yaw) : 0), node = 0;
        // Under a roof it stands on the floor its path is on, not on the roof (seen in the original at actor 71).
        if (l.yaw < 0 && path_start(scene, a, heading, node))
            for (const float floor : ground.heights(a.east, -a.south))
                if (std::abs(floor - node) < std::abs(height - node)) height = floor;
        if (l.height >= 0) height += a.i16(l.height) * kFx12Cells;
        if (a.kind == 11) height += a.i32(20) / 65536.0f * 8;
        const Vec3 at{a.east, height, -a.south};
        const Transform here = stand(at, heading);
        actor = a.number;

        if (a.kind == 98 || a.kind == 99) return;  // their model is the projectile
        if (a.kind == 1) {
            for (const Part& part : walker_parts(scene, a, here, heading, 0, 0)) {
                put(part.model, part.place);
                scene.instances.back().shift = part.shift;
            }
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
        // The further models of class 30 are not mounted on it, they replace the body (sim/messages.cpp).
        const std::vector<std::size_t> extra = a.kind == 28   ? std::vector<std::size_t>{3, 4, 5, 6}
                                               : a.kind == 20 ? std::vector<std::size_t>{3}
                                               : a.kind == 32 ? std::vector<std::size_t>{2}
                                                              : std::vector<std::size_t>{};
        for (std::size_t i = 0; i < extra.size(); ++i) {
            Transform unused;
            if (stack(a, extra[i], *body, static_cast<int>(i), here, heading, unused)) {
                scene.instances.back().parent = a.slots[0].number;
                scene.instances.back().mount = static_cast<int>(i);
            }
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

void leave_wreck(Scene& scene, std::uint32_t actor) {
    // A spawner's copy has its actor's number in the low half (sim/enemies_spawn.cpp).
    const auto a = std::find_if(scene.actors.begin(), scene.actors.end(),
                                [actor](const Actor& a) { return a.number == (actor & 0xFFFF); });
    if (a != scene.actors.end()) {
        // aRSL names what is left of a model in the slot behind it: slot 0 the body, and of a turret also 2 and 4.
        const std::size_t end = a->kind == 8 || a->kind == 33 || a->kind == 36 ? 6 : 2;
        for (Instance& i : scene.instances) {
            if (i.actor != actor) continue;
            for (std::size_t slot = 0; slot + 1 < std::min(end, a->slots.size()); slot += 2) {
                const ActorSlot &whole = a->slots[slot], &left = a->slots[slot + 1];
                if (whole.type == "Cobj" && whole.number == i.model && left.type == "Cobj" &&
                    scene.models.count(left.number)) {
                    i = {left.number, ~0u, i.place};
                    break;
                }
            }
        }
    }
    scene.instances.erase(std::remove_if(scene.instances.begin(), scene.instances.end(),
                                         [actor](const Instance& i) { return i.actor == actor; }),
                          scene.instances.end());
}

std::vector<Fall> falls(const Scene& scene, const Actor& a, bool shocked) {
    // Program: class 26 draws one of the ten tracks from 58 on, takes 68 for 67, which is empty in every model, and
    // leaves nothing after 64, 65, 66 and 68. Class 27 names its track in field 56, class 5 (vehicles) in field 54,
    // 255 none.
    constexpr int kFirst = 58, kEmpty = 67, kSpare = 68, kNoRest = 64, kOver = 3, kShocked = 42, kNone = 255;
    std::vector<Fall> out;
    if ((a.kind != 5 && a.kind != 26 && a.kind != 27) || a.slots.empty() || a.slots[0].type != "Cobj") return out;
    const auto model = scene.models.find(a.slots[0].number);
    if (model == scene.models.end()) return out;
    const auto add = [&](int track, bool rest) {
        if (track >= static_cast<int>(model->second.tracks.size())) return;
        const Track& t = model->second.tracks[track];
        if (t.signal == kOver)
            out.push_back({track, std::abs(t.signal_frame - t.from) * static_cast<int>(t.frame_time), rest});
    };
    if (a.kind == 5 || a.kind == 27) {
        const int track = a.u8(a.kind == 5 ? 54 : 56);
        if (track != kNone) add(track, true);
        return out;
    }
    if (shocked) {
        add(kShocked, true);
        return out;
    }
    for (int n = 0; n < 10; ++n) {
        const int track = kFirst + n == kEmpty ? kSpare : kFirst + n;
        add(track, track < kNoRest);
    }
    return out;
}

Vec3 top_of(const Model& parent, int mount_slot, int frame) {
    if (mount_slot < 0 || mount_slot > 3) return {};  // a part no model has, as mount() answers
    if (parent.mounts[mount_slot] >= 0 || !parent.mount_tracks.empty()) return mount(parent, mount_slot, frame);
    Vec3 at;
    for (const Vec3& v : pose(parent, frame)) at.y = std::max(at.y, v.y);
    return at;
}

Transform stand(const Vec3& at, float heading) {
    Transform out;
    const float s = sim_math::sin(heading), c = sim_math::cos(heading);
    out.m[0][0] = c;
    out.m[0][2] = s;
    out.m[2][0] = -s;
    out.m[2][2] = c;
    out.t = at;
    return out;
}

float model_radius(const Scene& scene, std::uint32_t model) {
    const auto found = scene.models.find(model);
    return found == scene.models.end() || found->second.bounds.empty() ? 0 : found->second.bounds[0].radius;
}

float model_radius(const Scene& scene, const std::vector<Instance>& instances, std::uint32_t actor) {
    for (const Instance& i : instances)
        if (i.actor == actor) return model_radius(scene, i.model);
    return 0;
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
            // Walls stand upright. A floor may be steeper than half a right angle: the banks of the canals of
            // mission 4.
            if (std::abs(ny) <= 0.001f * std::sqrt(nx * nx + nz * nz)) continue;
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

bool Ground::hit(const Triangle& t, float x, float z, float& y) {
    const float d = (t.b.z - t.c.z) * (t.a.x - t.c.x) + (t.c.x - t.b.x) * (t.a.z - t.c.z);
    if (std::abs(d) < 1e-6f) return false;
    const float u = ((t.b.z - t.c.z) * (x - t.c.x) + (t.c.x - t.b.x) * (z - t.c.z)) / d;
    const float v = ((t.c.z - t.a.z) * (x - t.c.x) + (t.a.x - t.c.x) * (z - t.c.z)) / d;
    y = u * t.a.y + v * t.b.y + (1 - u - v) * t.c.y;
    return u >= -0.001f && v >= -0.001f && u + v <= 1.001f;
}

std::vector<float> Ground::heights(float x, float z) const {
    std::vector<float> out;
    const auto found = cells_.find({static_cast<int>(std::floor(x)), static_cast<int>(std::floor(z))});
    if (found == cells_.end()) return out;
    float y = 0;
    for (const Triangle& t : found->second)
        if (hit(t, x, z, y)) out.push_back(y);
    std::sort(out.begin(), out.end());
    return out;
}

Vec3 Ground::normal(float x, float z, float y) const {
    Vec3 best{0, 1, 0};
    const auto found = cells_.find({static_cast<int>(std::floor(x)), static_cast<int>(std::floor(z))});
    if (found == cells_.end()) return best;
    float gap = 1e9f, here = 0;
    for (const Triangle& t : found->second) {
        if (!hit(t, x, z, here) || std::abs(here - y) >= gap) continue;
        gap = std::abs(here - y);
        const Vec3 u{t.b.x - t.a.x, t.b.y - t.a.y, t.b.z - t.a.z}, v{t.c.x - t.a.x, t.c.y - t.a.y, t.c.z - t.a.z};
        const Vec3 n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
        const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z) * (n.y < 0 ? -1 : 1);
        best = {n.x / length, n.y / length, n.z / length};
    }
    return best;
}

namespace {

Transform leaned(const Vec3& at, float heading, const Lean& lean) {
    constexpr float kRadian = 2 * 3.14159265f / 4096;
    const float pitch = lean.pitch * kRadian;
    Transform tip;
    tip.m[1][1] = tip.m[2][2] = sim_math::cos(pitch);
    tip.m[2][1] = sim_math::sin(pitch);
    tip.m[1][2] = -tip.m[2][1];
    return combine(stand(at, heading + lean.yaw * kRadian), tip);
}

}  // namespace

Vec3 lean_point(const Vec3& point, const Vec3& mount, float heading, const Lean& lean) {
    const Transform level = stand({}, heading);
    const float x = point.x - mount.x, z = point.z - mount.z;
    // A level frame only turns, so its transpose takes the point back into it.
    return apply(leaned(mount, heading, lean),
                 {level.m[0][0] * x + level.m[2][0] * z, point.y - mount.y, level.m[0][2] * x + level.m[2][2] * z});
}

std::vector<Part> walker_parts(const Scene& scene, const Actor& player, const Transform& legs, float heading,
                               int legs_frame, int cockpit_frame, const std::array<float, 2>& back, const Lean& lean) {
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
    const Transform on_legs = leaned(apply(legs, top_of(*body, 0, legs_frame)), heading, lean);
    out.push_back({number, on_legs, cockpit_frame});
    // Bones 2 and 4 of the cockpit carry no vertices of their own: the pods hang there.
    const std::vector<Transform> bones = bone_transforms(*cockpit, cockpit_frame);
    for (const std::size_t side : {2u, 4u})
        if (side < bones.size() && find(3, number)) {
            Transform pod = combine(on_legs, bones[side]);
            const float by = back[side == 4 ? 0 : 1];
            pod.t = {pod.t.x - pod.m[0][2] * by, pod.t.y - pod.m[1][2] * by, pod.t.z - pod.m[2][2] * by};
            out.push_back({number, pod, 0});
        }
    Transform on_top = on_legs;
    on_top.t = apply(on_legs, top_of(*cockpit, 2, cockpit_frame));
    // Program: all in the colours of the side but the light bar.
    for (Part& part : out) part.shift = texture_shift(player);
    if (find(4, number)) out.push_back({number, on_top, 0});
    return out;
}

std::optional<std::array<Vec3, 2>> walker_arms(const Scene& scene, const Actor& player,
                                               const std::vector<Part>& parts) {
    if (player.slots.size() <= 3 || player.slots[3].type != "Cobj") return std::nullopt;
    const std::uint32_t pod = player.slots[3].number;
    std::vector<Vec3> points;
    for (const Part& part : parts)
        if (part.model == pod) points.push_back(apply(part.place, mount(scene.models.at(pod), 0, part.frame)));
    if (points.size() != 2) return std::nullopt;
    return std::array<Vec3, 2>{points[1], points[0]};  // the pod on bone 4 is the right one
}

Scene build_scene(const MissionFile& mission, const Terrain& terrain) {
    Scene scene;
    const Ground ground(terrain);
    for (const Resource& r : mission.resources) {
        if (r.type == "Cnet" && scene.paths.emplace(r.number, path_nodes(r, ground)).second)
            scene.path_order.push_back(r.number);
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
    Builder builder{scene, decal_textures(mission)};
    for (const Actor& a : scene.actors) {
        const std::size_t first = scene.instances.size();
        builder.place(a, ground);
        if (a.kind < 87 && a.fields.size() > 3 && (vitals(a).flags & kShadow) && scene.instances.size() > first)
            scene.instances[first].shadow = true;
        if (a.fields.size() > 3 && (vitals(a).flags & kFlat))
            for (std::size_t i = first; i < scene.instances.size(); ++i) scene.instances[i].flat = true;
        // Scenery and effects keep other things where an actor has its flags.
        if (a.kind < 90 && a.fields.size() > 3 && (vitals(a).flags & kUnseen))
            for (std::size_t i = first; i < scene.instances.size(); ++i) scene.instances[i].hidden = true;
        if (!a.disabled) continue;
        scene.waiting.insert(scene.waiting.end(), scene.instances.begin() + first, scene.instances.end());
        scene.instances.erase(scene.instances.begin() + first, scene.instances.end());
    }
    return scene;
}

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

// The colour of a vertex. Untextured faces show twice the colour, as a white texel would; half blended ones half
// through.
std::uint32_t vertex_color(const ModelFace& face, std::uint32_t rgb) {
    const bool textured = face.page >= 0 && face.page < kPages;
    return shade(rgb, !textured, !textured && face.blend == Blend::Mix ? 0x80 : 0xFF);
}

const std::uint8_t* uv_of(const Model& model, const ModelFace& face, float time) {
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
TerrainVertex vertex(const Vec3& p, std::uint32_t color, const std::uint8_t* uv) {
    return {p.x, p.y, p.z, color, uv[0] / static_cast<float>(kTextureSize), uv[1] / static_cast<float>(kTextureSize)};
}

// A face that leaves the page as a whole comes in again on the other side.
void shift_texture(TerrainVertex* v, int corners, const Shift& shift) {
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

// The corners of a face of a posed model, its points and normals in the world.
void pose_face(const Model& model, const ModelFace& face, const std::vector<Vec3>& points,
               const std::vector<Vec3>& normals, float time, const Shift& shift, TerrainVertex* v) {
    const std::uint8_t* uv = uv_of(model, face, time);
    for (int i = 0; i < face.corners; ++i) {
        std::uint32_t rgb = face.color;
        const std::size_t n = face.normal[face.smooth ? i : 0];
        if (face.lit) rgb = lit_color(rgb, n < normals.size() ? normals[n] : Vec3{});
        v[i] = vertex(points[face.vertex[i]], vertex_color(face, rgb), uv + i * 2);
    }
    shift_texture(v, face.corners, shift);
}

// The vertices and unit normals of one frame of a model standing at place.
void pose_at(const Model& model, const Transform& place, int frame, std::vector<Vec3>& points,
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

std::shared_ptr<const PosedBody> posed_body(const Scene& scene, std::uint32_t actor, float time) {
    std::shared_ptr<PosedBody> body;
    for (const Instance& i : scene.instances) {
        const auto model = i.actor == actor && !i.hidden ? scene.models.find(i.model) : scene.models.end();
        if (model == scene.models.end()) continue;
        std::vector<Vec3> points, normals;
        pose_at(model->second, i.place, shown_frame(i, model->second, time), points, normals);
        // All models of the actor: of a turret the guns fly as well as the base.
        if (!body) body = std::make_shared<PosedBody>(), body->origin = i.place.t;
        for (const ModelFace& face : model->second.faces) {
            if (face.group != 0) continue;
            PosedFace posed{face, {}};
            pose_face(model->second, face, points, normals, time, i.shift, posed.v);
            body->faces.push_back(posed);
        }
    }
    return body;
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

int shown_frame(const Instance& i, const Model& model, float time) {
    return i.still >= 0 ? std::min(i.still, model.frames - 1) : frame_at(model, i.track, time - i.since);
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

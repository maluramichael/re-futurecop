#include "sim/world.h"

#include <algorithm>
#include <cmath>

namespace fcop {
namespace {

constexpr std::uint8_t kNotSolid = 0x40;

// Actor classes that stand in the way, and those one stands on.
// vermutet: the original decides this per actor, not only by class.
bool is_solid(int kind) {
    for (const int k : {6, 8, 11, 20, 28, 30, 31, 32, 33, 36})
        if (k == kind) return true;
    return false;
}

constexpr float kNowhere = -1e9f;  // the height of a floor that is gone

bool is_platform(int kind) {
    return kind == 10 || kind == 12;
}

// Of an actor that moves and has this flag the box stands in the way like a solid one.
constexpr std::uint32_t kStopsPlayer = 0x40;

Vec3 normal_of(const Vec3& a, const Vec3& b, const Vec3& c) {
    const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
    const float vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    Vec3 n{uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
    const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (length <= 0) return {0, 1, 0};
    const float sign = n.y < 0 ? -1.0f : 1.0f;  // floors point up
    return {sign * n.x / length, sign * n.y / length, sign * n.z / length};
}

}  // namespace

// A moving prop, a vehicle and a walker count as solid when they stop the player.
bool World::stands_in_the_way(const Actor& a) {
    const bool moving = a.kind == 5 || a.kind == 25 || a.kind == 26;
    return is_solid(a.kind) || (moving && (vitals(a).flags & kStopsPlayer));
}

void World::add_solid(std::uint32_t actor, const Bounds& b) {
    if (b.low.x <= b.high.x) add_box(upright(actor, b));
}

World::Box World::upright(std::uint32_t actor, const Bounds& b) {
    return {b.low.x,  b.low.z,
            b.high.x, b.high.z,
            b.low.y,  b.high.y,
            actor,    {{{b.low.x, b.low.z}, {b.high.x, b.low.z}, {b.high.x, b.high.z}, {b.low.x, b.high.z}}}};
}

World::World(const Terrain& terrain, const Scene& scene)
    : width_(terrain.width), depth_(terrain.depth), border_(terrain.border) {
    cells_.resize(static_cast<std::size_t>(width_) * depth_);
    for (const GroundFace& f : terrain.ground) {
        if (f.plane != 0) {
            add_wall(f);
        } else if (!(f.surface & kNotSolid)) {
            for (int i = 1; i + 1 < f.corners; ++i) add_floor(f.v[0], f.v[i], f.v[i + 1], f.surface);
        }
    }
    std::vector<std::pair<std::uint32_t, int>> kinds;
    kinds.reserve(scene.actors.size());
    for (const Actor& a : scene.actors) {
        if (a.disabled) continue;
        kinds.emplace_back(a.number, stands_in_the_way(a) ? 11 : a.kind);
    }
    std::sort(kinds.begin(), kinds.end());
    for (const Actor& a : scene.actors) {
        if (a.kind != 1 || a.slots.empty()) continue;
        const auto found = scene.models.find(a.slots[0].number);
        if (found != scene.models.end()) legs = found->second.tracks;
        break;
    }
    for (const Instance& i : scene.instances) {
        const auto found = std::lower_bound(kinds.begin(), kinds.end(), std::make_pair(i.actor, 0));
        if (found == kinds.end() || found->first != i.actor) continue;
        const Model& model = scene.models.at(i.model);
        if (is_platform(found->second)) {
            add_platform(i.actor, model, i.place);
        } else if (is_solid(found->second)) {
            add_solid(i.actor, model, i.place);
        }
    }
}

std::vector<World::Triangle> World::floors_of(std::uint32_t actor, const Model& model, const Transform& place) {
    std::vector<Triangle> out;
    std::vector<Vec3> points = pose(model, 0);
    for (Vec3& p : points) p = apply(place, p);
    for (const ModelFace& face : model.faces)
        for (int k = 1; k + 1 < face.corners; ++k) {
            const Vec3 &a = points[face.vertex[0]], &b = points[face.vertex[k]], &c = points[face.vertex[k + 1]];
            if (normal_of(a, b, c).y > 0.7f) out.push_back({a, b, c, 0, actor});
        }
    return out;
}

void World::add_platform(std::uint32_t actor, const Model& model, const Transform& place) {
    for (const Triangle& t : floors_of(actor, model, place)) add_floor(t.a, t.b, t.c, t.surface, actor);
}

void World::lay(std::uint32_t actor, const Model& model, const Transform& place) {
    const std::vector<Triangle> fresh = floors_of(actor, model, place);
    std::size_t next = 0;
    for (std::size_t n = 0; n < floors_.size(); ++n) {
        Triangle& t = floors_[n];
        if (t.actor != actor) continue;
        if (next == fresh.size()) {
            t.a.y = t.b.y = t.c.y = kNowhere;  // too steep to stand on by now
            continue;
        }
        t = fresh[next++];
        const std::uint32_t index = static_cast<std::uint32_t>(n);
        over(std::min({t.a.x, t.b.x, t.c.x}), std::min({t.a.z, t.b.z, t.c.z}), std::max({t.a.x, t.b.x, t.c.x}),
             std::max({t.a.z, t.b.z, t.c.z}), [index](Cell& cell) {
                 if (std::find(cell.floors.begin(), cell.floors.end(), index) == cell.floors.end())
                     cell.floors.push_back(index);
             });
    }
    for (; next < fresh.size(); ++next) add_floor(fresh[next].a, fresh[next].b, fresh[next].c, 0, actor);
}

std::vector<World::Box> World::boxes_of(std::uint32_t actor, const Model& model, const Transform& place) {
    const std::size_t layer = model.bounds.size() / static_cast<std::size_t>(model.boxes);
    if (model.boxes < 2 || layer == 0) {
        Bounds whole = kNothing;
        enclose(whole, model, place);
        if (whole.low.x > whole.high.x) return {};
        return {upright(actor, whole)};
    }
    // The first box is the whole model, the original goes on to the others and leaves it out.
    std::vector<Box> out;
    for (int n = 1; n < model.boxes; ++n) {
        const FrameBound& b = model.bounds[n * layer];
        Bounds around = kNothing;
        Box box{};
        for (int corner = 0; corner < 8; ++corner) {
            // Around the box, so that its corners 0 to 3 are its outline from above.
            const float x = corner % 4 == 1 || corner % 4 == 2 ? b.wide : -b.wide;
            const float z = corner % 4 >= 2 ? b.deep : -b.deep;
            const Vec3 at =
                apply(place, {b.centre.x + x, b.centre.y + (corner < 4 ? -b.half : b.half), b.centre.z + z});
            if (corner < 4) box.corner[corner] = {at.x, at.z};
            around.low = {std::min(around.low.x, at.x), std::min(around.low.y, at.y), std::min(around.low.z, at.z)};
            around.high = {std::max(around.high.x, at.x), std::max(around.high.y, at.y), std::max(around.high.z, at.z)};
        }
        const auto outline = box.corner;
        box = upright(actor, around);
        box.corner = outline;
        out.push_back(box);
    }
    return out;
}

void World::add_solid(std::uint32_t actor, const Model& model, const Transform& place) {
    for (const Box& box : boxes_of(actor, model, place)) add_box(box);
}

void World::place(std::uint32_t actor, const Model& model, const Transform& at) {
    const std::vector<Box> fresh = boxes_of(actor, model, at);
    std::size_t next = 0;
    for (std::size_t n = 0; n < boxes_.size() && next < fresh.size(); ++n) {
        if (boxes_[n].actor != actor) continue;
        boxes_[n] = fresh[next++];
        moved(n);
    }
}

World::Cell* World::cell(int x, int z) {
    const int row = -z - 1;
    if (x < 0 || x >= width_ || row < 0 || row >= depth_) return nullptr;
    return &cells_[static_cast<std::size_t>(row) * width_ + x];
}

const World::Cell* World::cell(float x, float z) const {
    return const_cast<World*>(this)->cell(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(z)));
}

template <class Fn>
void World::over(float west, float south, float east, float north, Fn fn) {
    for (int x = static_cast<int>(std::floor(west)); x <= static_cast<int>(std::floor(east)); ++x)
        for (int z = static_cast<int>(std::floor(south)); z <= static_cast<int>(std::floor(north)); ++z)
            if (Cell* c = cell(x, z)) fn(*c);
}

void World::add_floor(const Vec3& a, const Vec3& b, const Vec3& c, std::uint8_t surface, std::uint32_t actor) {
    const std::uint32_t index = static_cast<std::uint32_t>(floors_.size());
    floors_.push_back({a, b, c, surface, actor});
    over(std::min({a.x, b.x, c.x}), std::min({a.z, b.z, c.z}), std::max({a.x, b.x, c.x}) - 0.001f,
         std::max({a.z, b.z, c.z}) - 0.001f, [index](Cell& cell) { cell.floors.push_back(index); });
}

// A wall is a standing rectangle or trapezoid: its two ends are the corners farthest apart on the map.
void World::add_wall(const GroundFace& f) {
    int from = 0, to = 0;
    float far = 0;
    for (int i = 0; i < f.corners; ++i)
        for (int k = i + 1; k < f.corners; ++k) {
            const float d = std::hypot(f.v[i].x - f.v[k].x, f.v[i].z - f.v[k].z);
            if (d > far) {
                far = d;
                from = i;
                to = k;
            }
        }
    if (far <= 0) return;
    Wall w{f.v[from].x, f.v[from].z, f.v[to].x, f.v[to].z, 1e9f, -1e9f, 1e9f, -1e9f, f.plane};
    for (int i = 0; i < f.corners; ++i) {
        const bool near_a =
            std::hypot(f.v[i].x - w.ax, f.v[i].z - w.az) <= std::hypot(f.v[i].x - w.bx, f.v[i].z - w.bz);
        float &low = near_a ? w.a_low : w.b_low, &high = near_a ? w.a_high : w.b_high;
        low = std::min(low, f.v[i].y);
        high = std::max(high, f.v[i].y);
    }
    const std::uint32_t index = static_cast<std::uint32_t>(walls_.size());
    walls_.push_back(w);
    // One cell around, so a body next to the wall finds it.
    over(std::min(w.ax, w.bx) - 1, std::min(w.az, w.bz) - 1, std::max(w.ax, w.bx), std::max(w.az, w.bz),
         [index](Cell& cell) { cell.walls.push_back(index); });
}

void World::add_box(const Box& box) {
    const std::uint32_t index = static_cast<std::uint32_t>(boxes_.size());
    boxes_.push_back(box);
    over(box.west - 1, box.south - 1, box.east + 1, box.north + 1,
         [index](Cell& cell) { cell.boxes.push_back(index); });
}

bool World::floor(float x, float z, float top, Floor& out) const {
    const Cell* c = cell(x, z);
    if (!c) return false;
    bool found = false;
    for (const std::uint32_t i : c->floors) {
        const Triangle& t = floors_[i];
        const float d = (t.b.z - t.c.z) * (t.a.x - t.c.x) + (t.c.x - t.b.x) * (t.a.z - t.c.z);
        if (std::abs(d) < 1e-6f) continue;
        const float u = ((t.b.z - t.c.z) * (x - t.c.x) + (t.c.x - t.b.x) * (z - t.c.z)) / d;
        const float v = ((t.c.z - t.a.z) * (x - t.c.x) + (t.a.x - t.c.x) * (z - t.c.z)) / d;
        if (u < -0.001f || v < -0.001f || u + v > 1.001f) continue;
        const float height = u * t.a.y + v * t.b.y + (1 - u - v) * t.c.y;
        if (height > top || (found && height <= out.height)) continue;
        out = {height, t.surface, normal_of(t.a, t.b, t.c), t.actor};
        found = true;
    }
    return found;
}

bool World::touches(float x, float z, float y, float radius, float step, float tall) const {
    const Cell* c = cell(x, z);
    if (!c) return false;
    for (const std::uint32_t i : c->walls) {
        const Wall& w = walls_[i];
        const float dx = w.bx - w.ax, dz = w.bz - w.az;
        const float t = std::clamp(((x - w.ax) * dx + (z - w.az) * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
        const float low = w.a_low + (w.b_low - w.a_low) * t, high = w.a_high + (w.b_high - w.a_high) * t;
        if (high <= y + step || low >= y + tall) continue;
        if (std::hypot(x - (w.ax + dx * t), z - (w.az + dz * t)) < radius) return true;
    }
    for (const std::uint32_t i : c->boxes) {
        const Box& b = boxes_[i];
        if (b.high <= y + step || b.low >= y + tall) continue;
        // The nearest spot of the outline, along its two sides.
        const auto &a = b.corner[0], &side = b.corner[1], &other = b.corner[3];
        const auto along = [&](const std::array<float, 2>& to) {
            const float dx = to[0] - a[0], dz = to[1] - a[1], long2 = dx * dx + dz * dz;
            return long2 > 0 ? std::clamp(((x - a[0]) * dx + (z - a[1]) * dz) / long2, 0.0f, 1.0f) : 0.0f;
        };
        const float u = along(side), v = along(other);
        const float at_x = a[0] + (side[0] - a[0]) * u + (other[0] - a[0]) * v;
        const float at_z = a[1] + (side[1] - a[1]) * u + (other[1] - a[1]) * v;
        if (std::hypot(x - at_x, z - at_z) < radius) return true;
    }
    return false;
}

int World::crossed(const Vec3& a, const Vec3& b, Vec3& at) const {
    const float dx = b.x - a.x, dz = b.z - a.z;
    float first = 2;
    int plane = 0;
    const auto test = [&](const Wall& w) {
        const float wx = w.bx - w.ax, wz = w.bz - w.az, across = dx * wz - dz * wx;
        if (std::abs(across) < 1e-9f) return;
        const float s = ((w.ax - a.x) * wz - (w.az - a.z) * wx) / across;
        const float u = ((w.ax - a.x) * dz - (w.az - a.z) * dx) / across;
        if (s < 0 || s > 1 || u < 0 || u > 1 || s >= first) return;
        const float y = a.y + (b.y - a.y) * s;
        if (y >= w.a_high + (w.b_high - w.a_high) * u || y <= w.a_low + (w.b_low - w.a_low) * u) return;
        first = s;
        plane = w.plane;
        at = {a.x + dx * s, y, a.z + dz * s};
    };
    for (int x = static_cast<int>(std::floor(std::min(a.x, b.x))); x <= std::floor(std::max(a.x, b.x)); ++x)
        for (int z = static_cast<int>(std::floor(std::min(a.z, b.z))); z <= std::floor(std::max(a.z, b.z)); ++z) {
            const Cell* c = cell(x + 0.5f, z + 0.5f);
            if (!c) continue;
            for (const std::uint32_t i : c->walls) test(walls_[i]);
            // vermutet: the original tests actors on its own path; here their boxes count as four walls.
            for (const std::uint32_t i : c->boxes) {
                const Box& o = boxes_[i];
                for (int k = 0; k < 4; ++k) {
                    const auto &p = o.corner[k], &q = o.corner[(k + 1) % 4];
                    // Which of the four kinds of wall comes closest to how this side lies.
                    const float wide = std::abs(q[0] - p[0]), deep = std::abs(q[1] - p[1]);
                    const bool rising = (q[0] - p[0]) * (q[1] - p[1]) > 0;
                    const int lies = deep < wide * 0.4f ? 1 : wide < deep * 0.4f ? 2 : rising ? 3 : 4;
                    test({p[0], p[1], q[0], q[1], o.low, o.high, o.low, o.high, lies});
                }
            }
        }
    return plane;
}

World::Contact World::strike(const std::array<Vec3, 4>& from, const std::array<Vec3, 4>& to) const {
    float cx = 0, cz = 0;
    for (const Vec3& p : to) {
        cx += p.x / 4;
        cz += p.z / 4;
    }
    Contact out;
    unsigned seen = 0;
    // The sides first and the last one first, as the original goes through its hits: each kind of wall counts once.
    for (int i = 7; i >= 0; --i) {
        Vec3 at;
        const int plane = i >= 4 ? crossed(to[i - 4], to[(i - 3) % 4], at) : crossed(from[i], to[i], at);
        if (!plane || (seen & (1u << plane))) continue;
        seen |= 1u << plane;
        out.plane = plane;
        // Across the wall planes: east-west, north-south and the two diagonals.
        constexpr int kAcross[4][2] = {{0, 1}, {1, 0}, {1, -1}, {1, 1}};
        const int nx = kAcross[plane - 1][0], nz = kAcross[plane - 1][1];
        const float side = (cx - at.x) * nx + (cz - at.z) * nz;
        const int way = (side > 0) - (side < 0);
        out.x += way * nx;
        out.z += way * nz;
    }
    return out;
}

// Whether the way from last to at crosses a wall of the cell at a height between its edges.
bool World::crosses_wall(const Cell& c, const Vec3& last, const Vec3& at) const {
    for (const std::uint32_t k : c.walls) {
        const Wall& w = walls_[k];
        const float dx = at.x - last.x, dz = at.z - last.z, wx = w.bx - w.ax, wz = w.bz - w.az;
        const float across = dx * wz - dz * wx;
        if (std::abs(across) < 1e-9f) continue;
        const float s = ((w.ax - last.x) * wz - (w.az - last.z) * wx) / across;
        const float u = ((w.ax - last.x) * dz - (w.az - last.z) * dx) / across;
        if (s < 0 || s > 1 || u < 0 || u > 1) continue;
        if (at.y < w.a_high + (w.b_high - w.a_high) * u && at.y > w.a_low + (w.b_low - w.a_low) * u) return true;
    }
    return false;
}

bool World::hidden(const Vec3& from, const Vec3& to) const {
    constexpr int kSamples = 32;
    for (int i = 2; i <= kSamples; ++i) {
        const float t = static_cast<float>(i) / kSamples;
        const float y = from.y + (to.y - from.y) * t;
        Floor f;
        if (floor(from.x + (to.x - from.x) * t, from.z + (to.z - from.z) * t, 1e9f, f) && f.height > y) return true;
    }
    // Walls hide too.
    const float length = std::hypot(to.x - from.x, to.z - from.z);
    const int pieces = static_cast<int>(length / 0.1f) + 1;
    Vec3 last = from;
    for (int i = 1; i <= pieces; ++i) {
        const float t = static_cast<float>(i) / pieces;
        const Vec3 at{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t, from.z + (to.z - from.z) * t};
        const Cell* c = cell(at.x, at.z);
        if (c && crosses_wall(*c, last, at)) return true;
        last = at;
    }
    return false;
}

bool World::blocked(const Vec3& from, const Vec3& to, Vec3& at) const {
    const float length = std::hypot(to.x - from.x, to.z - from.z);
    const int pieces = static_cast<int>(length / 0.1f) + 1;
    Vec3 last = from;
    for (int i = 1; i <= pieces; ++i) {
        const float t = static_cast<float>(i) / pieces;
        at = {from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t, from.z + (to.z - from.z) * t};
        const Cell* c = cell(at.x, at.z);
        if (!c) return true;  // off the map
        // A floor between the height before and the one now; bridges further up do not count.
        Floor f;
        if (floor(at.x, at.z, last.y + 0.3f, f) && f.height > at.y) return true;
        if (crosses_wall(*c, last, at)) return true;
        last = at;
    }
    return false;
}

void World::remove(std::uint32_t actor) {
    for (Box& b : boxes_)
        if (b.actor == actor) b.high = -1e9f;
    for (Triangle& t : floors_)
        if (t.actor == actor) t.a.y = t.b.y = t.c.y = kNowhere;
}

// ponytail: a walk over all floors, for the handful of lifts of a mission.
void World::raise(std::uint32_t actor, float dy) {
    for (Triangle& t : floors_)
        if (t.actor == actor) {
            t.a.y += dy;
            t.b.y += dy;
            t.c.y += dy;
        }
}

bool World::runs_into(std::uint32_t actor, const Vec3& by, const Vec3& feet, float radius, float tall) const {
    for (const Box& b : boxes_) {
        if (b.actor != actor || b.high + by.y <= feet.y || b.low + by.y >= feet.y + tall) continue;
        const auto gap = [&](float dx, float dz) {
            return std::hypot(feet.x - std::clamp(feet.x, b.west + dx, b.east + dx),
                              feet.z - std::clamp(feet.z, b.south + dz, b.north + dz));
        };
        if (gap(by.x, by.z) < radius && gap(by.x, by.z) < gap(0, 0)) return true;
    }
    return false;
}

// The cells a box touches after it has moved know it from then on.
void World::moved(std::size_t n) {
    const Box& b = boxes_[n];
    const std::uint32_t index = static_cast<std::uint32_t>(n);
    over(b.west - 1, b.south - 1, b.east + 1, b.north + 1, [index](Cell& cell) {
        if (std::find(cell.boxes.begin(), cell.boxes.end(), index) == cell.boxes.end()) cell.boxes.push_back(index);
    });
}

void World::shift(std::uint32_t actor, const Vec3& by) {
    for (std::size_t n = 0; n < boxes_.size(); ++n) {
        Box& b = boxes_[n];
        if (b.actor != actor) continue;
        b.west += by.x;
        b.east += by.x;
        b.south += by.z;
        b.north += by.z;
        b.low += by.y;
        b.high += by.y;
        for (auto& c : b.corner) c = {c[0] + by.x, c[1] + by.z};
        moved(n);
    }
}

void World::reshape(std::uint32_t actor, const Bounds& to) {
    for (std::size_t n = 0; n < boxes_.size(); ++n) {
        if (boxes_[n].actor != actor) continue;
        boxes_[n] = upright(actor, to);
        moved(n);
    }
}

}  // namespace fcop

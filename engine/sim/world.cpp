#include "sim/world.h"

#include <algorithm>
#include <cmath>

namespace fcop {
namespace {

constexpr std::uint8_t kNotSolid = 0x40;

// Actor classes that stand in the way, and those one stands on. Moving ones stay out until they move (S7).
// vermutet: the original decides this per actor, not only by class.
bool is_solid(int kind) {
    for (const int k : {6, 8, 11, 20, 28, 30, 31, 32, 33, 36})
        if (k == kind) return true;
    return false;
}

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
        // A moving prop counts as solid when it stops the player.
        const bool door = a.kind == 25 && (vitals(a).flags & kStopsPlayer);
        kinds.emplace_back(a.number, door ? 11 : a.kind);
    }
    std::sort(kinds.begin(), kinds.end());
    for (const Instance& i : scene.instances) {
        const auto found = std::lower_bound(kinds.begin(), kinds.end(), std::make_pair(i.actor, 0));
        if (found == kinds.end() || found->first != i.actor) continue;
        const Model& model = scene.models.at(i.model);
        if (is_platform(found->second)) {
            std::vector<Vec3> points = pose(model, 0);
            for (Vec3& p : points) p = apply(i.place, p);
            for (const ModelFace& face : model.faces)
                for (int k = 1; k + 1 < face.corners; ++k) {
                    const Vec3 &a = points[face.vertex[0]], &b = points[face.vertex[k]],
                               &c = points[face.vertex[k + 1]];
                    if (normal_of(a, b, c).y > 0.7f) add_floor(a, b, c, 0, i.actor);
                }
        } else if (is_solid(found->second)) {
            Bounds b = kNothing;
            enclose(b, model, i.place);
            if (b.low.x <= b.high.x) add_box({b.low.x, b.low.z, b.high.x, b.high.z, b.low.y, b.high.y, i.actor});
        }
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
    Wall w{f.v[from].x, f.v[from].z, f.v[to].x, f.v[to].z, 1e9f, -1e9f, 1e9f, -1e9f};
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

bool World::push(float& x, float& z, float y, float radius, float step, float tall, float& vx, float& vz) const {
    bool touched = false;
    // Out along (nx, nz) by distance, and no more speed into the obstacle.
    const auto out = [&](float nx, float nz, float distance) {
        x += nx * distance;
        z += nz * distance;
        const float into = vx * nx + vz * nz;
        if (into < 0) {
            vx -= into * nx;
            vz -= into * nz;
        }
        touched = true;
    };
    // Twice, for corners.
    for (int pass = 0; pass < 2; ++pass) {
        const Cell* c = cell(x, z);
        if (!c) break;
        for (const std::uint32_t i : c->walls) {
            const Wall& w = walls_[i];
            const float dx = w.bx - w.ax, dz = w.bz - w.az;
            const float t = std::clamp(((x - w.ax) * dx + (z - w.az) * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
            const float low = w.a_low + (w.b_low - w.a_low) * t, high = w.a_high + (w.b_high - w.a_high) * t;
            if (high <= y + step || low >= y + tall) continue;
            const float ox = x - (w.ax + dx * t), oz = z - (w.az + dz * t), d = std::hypot(ox, oz);
            if (d >= radius || d <= 1e-5f) continue;
            out(ox / d, oz / d, radius - d);
        }
        for (const std::uint32_t i : c->boxes) {
            const Box& b = boxes_[i];
            if (b.high <= y + step || b.low >= y + tall) continue;
            const float ox = x - std::clamp(x, b.west, b.east), oz = z - std::clamp(z, b.south, b.north);
            const float d = std::hypot(ox, oz);
            if (d >= radius) continue;
            if (d > 1e-5f) {
                out(ox / d, oz / d, radius - d);
                continue;
            }
            // Inside: out through the nearest side.
            const float sides[4] = {x - b.west, b.east - x, z - b.south, b.north - z};
            const int side = static_cast<int>(std::min_element(sides, sides + 4) - sides);
            out(side == 0   ? -1.0f
                : side == 1 ? 1.0f
                            : 0,
                side == 2   ? -1.0f
                : side == 3 ? 1.0f
                            : 0,
                sides[side] + radius);
        }
    }
    return touched;
}

bool World::hidden(const Vec3& from, const Vec3& to) const {
    constexpr int kSamples = 32;
    for (int i = 2; i <= kSamples; ++i) {
        const float t = static_cast<float>(i) / kSamples;
        const float y = from.y + (to.y - from.y) * t;
        Floor f;
        if (floor(from.x + (to.x - from.x) * t, from.z + (to.z - from.z) * t, 1e9f, f) && f.height > y) return true;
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
        for (const std::uint32_t k : c->walls) {
            const Wall& w = walls_[k];
            const float dx = at.x - last.x, dz = at.z - last.z, wx = w.bx - w.ax, wz = w.bz - w.az;
            const float across = dx * wz - dz * wx;
            if (std::abs(across) < 1e-9f) continue;
            const float s = ((w.ax - last.x) * wz - (w.az - last.z) * wx) / across;
            const float u = ((w.ax - last.x) * dz - (w.az - last.z) * dx) / across;
            if (s < 0 || s > 1 || u < 0 || u > 1) continue;
            if (at.y < w.a_high + (w.b_high - w.a_high) * u && at.y > w.a_low + (w.b_low - w.a_low) * u) return true;
        }
        last = at;
    }
    return false;
}

void World::remove(std::uint32_t actor) {
    for (Box& b : boxes_)
        if (b.actor == actor) b.high = -1e9f;
    for (Triangle& t : floors_)
        if (t.actor == actor) t.a.y = t.b.y = t.c.y = -1e9f;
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

void World::shift(std::uint32_t actor, const Vec3& by) {
    for (std::size_t n = 0; n < boxes_.size(); ++n) {
        Box& b = boxes_[n];
        if (b.actor != actor) continue;
        b = {b.west + by.x, b.south + by.z, b.east + by.x, b.north + by.z, b.low + by.y, b.high + by.y, actor};
        const std::uint32_t index = static_cast<std::uint32_t>(n);
        over(b.west - 1, b.south - 1, b.east + 1, b.north + 1, [index](Cell& cell) {
            if (std::find(cell.boxes.begin(), cell.boxes.end(), index) == cell.boxes.end()) cell.boxes.push_back(index);
        });
    }
}

}  // namespace fcop

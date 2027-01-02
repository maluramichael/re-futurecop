#include "sim/world.h"
#include "core/octagonal.h"
#include "core/sim_math.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace fcop {
namespace {

constexpr std::uint8_t kNotSolid = 0x40;

constexpr float kNowhere = -1e9f;  // the height of a floor that is gone

bool is_platform(int kind) {
    return kind == 10 || kind == 12;
}

constexpr std::uint32_t kStopsPlayer = 0x40, kPushesHard = 0x400;
// Per axis; 2097152 is one cell per step.
constexpr float kPush = 0x24000, kHardPush = 0x40000;

Vec3 operator+(const Vec3& a, const Vec3& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
Vec3 operator-(const Vec3& a, const Vec3& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
// The transpose turns a direction back from world to model space.
Vec3 turned(const Transform& a, const Vec3& v) {
    return {a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z, a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z,
            a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z};
}
Vec3 back(const Transform& a, const Vec3& v) {
    return {a.m[0][0] * v.x + a.m[1][0] * v.y + a.m[2][0] * v.z, a.m[0][1] * v.x + a.m[1][1] * v.y + a.m[2][1] * v.z,
            a.m[0][2] * v.x + a.m[1][2] * v.y + a.m[2][2] * v.z};
}
// The half sizes of the upright box around a box turned by m.
Vec3 spread(const float (&m)[3][3], const Vec3& half) {
    const auto row = [&](int i) {
        return std::abs(m[i][0]) * half.x + std::abs(m[i][1]) * half.y + std::abs(m[i][2]) * half.z;
    };
    return {row(0), row(1), row(2)};
}
bool overlap(const Vec3& apart, const Vec3& a, const Vec3& b) {
    return std::abs(apart.x) < a.x + b.x && std::abs(apart.y) < a.y + b.y && std::abs(apart.z) < a.z + b.z;
}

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

// The classes that have a body. Effects, triggers, decals and definitions do not stop shots, lifts and walkable
// props are floors of the world.
bool World::has_body(int kind) {
    for (const int k : {5, 6, 8, 9, 11, 20, 25, 26, 27, 28, 30, 31, 32, 33, 36, 37})
        if (k == kind) return true;
    return false;
}

// Of those with a body the original lets one run into the ones with the flag.
bool World::stands_in_the_way(const Actor& a) {
    return has_body(a.kind) && (vitals(a).flags & kStopsPlayer);
}

void World::add_solid(const Actor& actor, const Model& model, const Transform& place, std::uint32_t number, int mount,
                      bool first) {
    const float push = (vitals(actor).flags & kPushesHard) ? kHardPush : kPush;
    Solid s{actor.number, number, mount, first && stands_in_the_way(actor), {}, push, {}};
    stand_at(s, model, place, 0);
    if (!s.boxes.empty()) solids_.push_back(std::move(s));
}

void World::stand_at(Solid& s, const Model& model, const Transform& place, int frame) {
    const std::size_t count = static_cast<std::size_t>(std::max(model.boxes, 1)), layer = model.bounds.size() / count;
    s.boxes.clear();
    if (layer == 0) return;
    const std::size_t f = std::min(static_cast<std::size_t>(std::max(frame, 0)), layer - 1);
    for (std::size_t k = 0; k < count; ++k) s.boxes.push_back(model.bounds[k * layer + f]);
    s.place = place;
    // The original holds heights in 1/512 cells: items 34 and 37 of M2C end exactly under the hover.
    s.place.t.y = std::floor(s.place.t.y * 512) / 512;
    s.find_middle();
}

void World::Solid::find_middle() {
    middle = apply(place, boxes[0].centre);
    ground = boxes[0].ground;
    tall = boxes[0].half.y;
}

World::World(const Terrain& terrain, const Scene& scene)
    : width_(terrain.width), depth_(terrain.depth), border_(terrain.border) {
    cells_.resize(static_cast<std::size_t>(width_) * depth_);
    for (const GroundFace& f : terrain.ground) {
        if (f.plane != 0) {
            add_wall(f);
        } else if (!(f.surface & kNotSolid)) {
            for (int i = 1; i + 1 < f.corners; ++i) add_floor({f.v[0], f.v[i], f.v[i + 1], f.surface});
        }
    }
    std::vector<std::pair<std::uint32_t, const Actor*>> actors;
    actors.reserve(scene.actors.size());
    for (const Actor& a : scene.actors)
        if (!a.disabled) actors.emplace_back(a.number, &a);
    std::sort(actors.begin(), actors.end());
    for (const Actor& a : scene.actors) {
        if (a.kind != 1 || a.slots.empty()) continue;
        const auto found = scene.models.find(a.slots[0].number);
        if (found != scene.models.end()) legs = found->second.tracks;
        break;
    }
    std::uint32_t solid = 0;  // the actor whose body was added last
    std::uint32_t decked = 0;
    for (const Instance& i : scene.instances) {
        const auto found =
            std::lower_bound(actors.begin(), actors.end(), std::make_pair(i.actor, static_cast<const Actor*>(nullptr)));
        if (found == actors.end() || found->first != i.actor) continue;
        const Actor& owner = *found->second;
        const Model& model = scene.models.at(i.model);
        if (is_deck(owner) && std::exchange(decked, i.actor) != i.actor) deck(i.actor, model, i.place);
        if (is_platform(owner.kind)) {
            add_platform(i.actor, model, i.place);
        } else if (has_body(owner.kind)) {
            // One runs into one object per actor, its first: of turret 217 the original checks the base, not the gun.
            add_solid(owner, model, i.place, i.model, i.mount, std::exchange(solid, i.actor) != i.actor);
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
    for (const Triangle& t : floors_of(actor, model, place)) add_floor(t);
}

void World::lay(std::uint32_t actor, const Model& model, const Transform& place) {
    set_floors(actor, floors_of(actor, model, place));
}

bool World::is_deck(const Actor& a) {
    if (a.kind == 5 || a.kind == 20 || a.kind == 26 || a.kind == 28) return (a.i16(32) & 0x4000) != 0;
    if (a.kind == 6 || a.kind == 8 || a.kind == 30 || a.kind == 33 || a.kind == 36) return (a.u8(44) & 0x10) != 0;
    return false;
}

// Program (FindFloorActorBelow 0x4542b0): an actor on the floor list carries the player on the top of the box he is in,
// of a model with several boxes without the first, which holds them all. The height counts in 32nds of a cell. A hover
// floats over it as over every floor (docs/kampf/floors.md).
void World::deck(std::uint32_t actor, const Model& model, const Transform& place) {
    const std::size_t count = static_cast<std::size_t>(std::max(model.boxes, 1)), layer = model.bounds.size() / count;
    if (layer == 0) return;
    std::vector<Triangle> out;
    for (std::size_t k = count > 1 ? 1 : 0; k < count; ++k) {
        // ponytail: the boxes of the first frame, that of the shown one if a deck ever animates.
        const FrameBound& b = model.bounds[k * layer];
        const float y = b.centre.y + b.half.y;
        const auto corner = [&](float x, float z) {
            return apply(place, {b.centre.x + x * b.half.x, y, b.centre.z + z * b.half.z});
        };
        const Vec3 a = corner(-1, -1), c = corner(1, 1);
        out.push_back({a, corner(1, -1), c, 0, actor, true});
        out.push_back({a, c, corner(-1, 1), 0, actor, true});
    }
    set_floors(actor, out);
}

void World::set_floors(std::uint32_t actor, const std::vector<Triangle>& fresh) {
    std::size_t next = 0;
    // A deck moves every step: only its own floors are walked, not the map's.
    if (const auto own = of_actor_.find(actor); own != of_actor_.end())
        for (const std::uint32_t index : own->second) {
            Triangle& t = floors_[index];
            if (next == fresh.size()) {
                t.a.y = t.b.y = t.c.y = kNowhere;  // too steep to stand on by now
                continue;
            }
            t = fresh[next++];
            over(std::min({t.a.x, t.b.x, t.c.x}), std::min({t.a.z, t.b.z, t.c.z}), std::max({t.a.x, t.b.x, t.c.x}),
                 std::max({t.a.z, t.b.z, t.c.z}), [index](Cell& cell) {
                     if (std::find(cell.floors.begin(), cell.floors.end(), index) == cell.floors.end())
                         cell.floors.push_back(index);
                 });
        }
    for (; next < fresh.size(); ++next) add_floor(fresh[next]);
}

const World::Cell* World::cell(int x, int z) const {
    const int row = -z - 1;
    if (x < 0 || x >= width_ || row < 0 || row >= depth_) return nullptr;
    return &cells_[static_cast<std::size_t>(row) * width_ + x];
}

World::Cell* World::cell(int x, int z) {
    return const_cast<Cell*>(std::as_const(*this).cell(x, z));
}

const World::Cell* World::cell(float x, float z) const {
    return cell(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(z)));
}

template <class Fn>
void World::over(float west, float south, float east, float north, Fn fn) {
    for (int x = static_cast<int>(std::floor(west)); x <= static_cast<int>(std::floor(east)); ++x)
        for (int z = static_cast<int>(std::floor(south)); z <= static_cast<int>(std::floor(north)); ++z)
            if (Cell* c = cell(x, z)) fn(*c);
}

void World::add_floor(const Triangle& t) {
    const std::uint32_t index = static_cast<std::uint32_t>(floors_.size());
    floors_.push_back(t);
    if (t.actor) of_actor_[t.actor].push_back(index);
    over(std::min({t.a.x, t.b.x, t.c.x}), std::min({t.a.z, t.b.z, t.c.z}), std::max({t.a.x, t.b.x, t.c.x}) - 0.001f,
         std::max({t.a.z, t.b.z, t.c.z}) - 0.001f, [index](Cell& cell) { cell.floors.push_back(index); });
}

// A wall is a standing rectangle or trapezoid: its two ends are the corners farthest apart on the map.
void World::add_wall(const GroundFace& f) {
    int from = 0, to = 0;
    float far = 0;
    for (int i = 0; i < f.corners; ++i)
        for (int k = i + 1; k < f.corners; ++k) {
            const float d = sim_math::hypot(f.v[i].x - f.v[k].x, f.v[i].z - f.v[k].z);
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
            sim_math::hypot(f.v[i].x - w.ax, f.v[i].z - w.az) <= sim_math::hypot(f.v[i].x - w.bx, f.v[i].z - w.bz);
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

// The height of a floor's triangle at x, z; nothing when the point is beside it.
std::optional<float> World::height_at(const Triangle& t, float x, float z) {
    const float d = (t.b.z - t.c.z) * (t.a.x - t.c.x) + (t.c.x - t.b.x) * (t.a.z - t.c.z);
    if (std::abs(d) < 1e-6f) return std::nullopt;
    const float u = ((t.b.z - t.c.z) * (x - t.c.x) + (t.c.x - t.b.x) * (z - t.c.z)) / d;
    const float v = ((t.c.z - t.a.z) * (x - t.c.x) + (t.a.x - t.c.x) * (z - t.c.z)) / d;
    if (u < -0.001f || v < -0.001f || u + v > 1.001f) return std::nullopt;
    return u * t.a.y + v * t.b.y + (1 - u - v) * t.c.y;
}

const World::Triangle* World::ground_below(const Vec3& at, float& height) const {
    const Cell* c = cell(at.x, at.z);
    if (!c) return nullptr;
    const Triangle* below = nullptr;
    const Triangle* lowest = nullptr;
    float below_y = 0, lowest_y = 0;
    for (const std::uint32_t i : c->floors) {
        const Triangle& t = floors_[i];
        if (t.actor) continue;  // lifts and decks are no ground
        const std::optional<float> y = height_at(t, at.x, at.z);
        if (!y) continue;
        if (!lowest || *y < lowest_y) {
            lowest = &t;
            lowest_y = *y;
        }
        if (*y < at.y + 1.0f / 16 && (!below || *y > below_y)) {
            below = &t;
            below_y = *y;
        }
    }
    height = below ? below_y : lowest_y;
    return below ? below : lowest;
}

bool World::under_ground(const Vec3& at) const {
    float height = at.y;
    ground_below(at, height);
    return at.y < height;
}

float World::ground_height(const Vec3& at) const {
    float height = 0;
    ground_below(at, height);
    return height;
}

Vec3 World::ground_normal(const Vec3& at) const {
    float height = 0;
    const Triangle* t = ground_below(at, height);
    return t ? normal_of(t->a, t->b, t->c) : Vec3{0, 1, 0};
}

bool World::floor(float x, float z, float top, Floor& out, Decks decks) const {
    // The map counts rows southward. At an exact edge the row starts there (M4A1, beach.txt, pit).
    const Cell* c = cell(static_cast<int>(std::floor(x)), static_cast<int>(std::ceil(z)) - 1);
    if (!c) return false;
    bool found = false;
    for (const std::uint32_t i : c->floors) {
        const Triangle& t = floors_[i];
        if (t.deck && decks == Decks::Skip) continue;
        std::optional<float> height = height_at(t, x, z);
        if (height && t.deck) *height = std::floor(*height * 32 + 0.5f) / 32;
        if (!height || *height > top || (found && *height <= out.height)) continue;
        out = {*height, t.surface, normal_of(t.a, t.b, t.c), t.actor};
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
        if (sim_math::hypot(x - (w.ax + dx * t), z - (w.az + dz * t)) < radius) return true;
    }
    for (const Solid& s : solids_) {
        if (!s.blocks) continue;
        const Vec3 mid = apply(s.place, s.boxes[0].centre), half = spread(s.place.m, s.boxes[0].half);
        if (mid.y + half.y <= y + step || mid.y - half.y >= y + tall) continue;
        if (sim_math::hypot(x - std::clamp(x, mid.x - half.x, mid.x + half.x),
                            z - std::clamp(z, mid.z - half.z, mid.z + half.z)) < radius)
            return true;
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
    // floor() once per bound, not in every test of the loops and every cell: the path search runs through here eight
    // times a step.
    const int west = static_cast<int>(std::floor(std::min(a.x, b.x))),
              east = static_cast<int>(std::floor(std::max(a.x, b.x)));
    const int south = static_cast<int>(std::floor(std::min(a.z, b.z))),
              north = static_cast<int>(std::floor(std::max(a.z, b.z)));
    for (int x = west; x <= east; ++x)
        for (int z = south; z <= north; ++z) {
            const Cell* c = cell(x, z);
            if (!c) continue;
            for (const std::uint32_t i : c->walls) test(walls_[i]);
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

// A rough test of radius and height, then the boxes: each of the two, turned into the other's frame, has to
// overlap it. The program uses this one test between any two bodies (TestActorPair 0x450190, TestBodyOverlap
// 0x44f640).
template <class Fn>
void World::meet(const Solid& s, const Body& body, Fn hit) {
    const Vec3 middle = body.middle, mid = s.middle;
    if (std::abs(middle.y - mid.y) >= body.tall + s.tall) return;  // the cheaper test first
    if (octagonal(middle.x - mid.x, middle.z - mid.z) >= body.ground + s.ground) return;
    const Vec3 box = apply(body.place, body.centre);  // only past the rough test: the path search runs through here
    float both[3][3];                                 // body model space to actor model space
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            both[i][j] = s.place.m[0][i] * body.place.m[0][j] + s.place.m[1][i] * body.place.m[1][j] +
                         s.place.m[2][i] * body.place.m[2][j];
    const Vec3 body_in_actor = spread(both, body.half);
    const float across[3][3] = {{both[0][0], both[1][0], both[2][0]},
                                {both[0][1], both[1][1], both[2][1]},
                                {both[0][2], both[1][2], both[2][2]}};
    for (std::size_t k = s.boxes.size() > 1 ? 1 : 0; k < s.boxes.size(); ++k) {
        const FrameBound& part = s.boxes[k];
        if (!overlap(back(s.place, box - s.place.t) - part.centre, body_in_actor, part.half)) continue;
        if (!overlap(back(body.place, apply(s.place, part.centre) - box), body.half, spread(across, part.half)))
            continue;
        hit(part);
    }
}

// Every part box the body is in pushes it out along the axes of the actor.
// ponytail: walks every solid once a step, a grid when a mission makes that show.
void World::push(const Body& body, Contact& out) const {
    for (const Solid& s : solids_) {
        if (!s.blocks) continue;
        bool hit = false;
        meet(s, body, [&](const FrameBound& part) {
            hit = true;
            const Vec3 local = back(s.place, body.middle - s.place.t) - part.centre;
            const auto away = [&](float d) { return d < 0 ? -s.push : s.push; };
            Vec3 f{away(local.x), away(local.y), away(local.z)};
            // Level with the box only the sides push: the one the middle is beyond, both at half inside it.
            if (std::abs(local.y) < part.half.y) {
                f.y = 0;
                const bool in_x = std::abs(local.x) < part.half.x, in_z = std::abs(local.z) < part.half.z;
                if (in_x && in_z) {
                    f.x /= 2;
                    f.z /= 2;
                } else if (in_x) {
                    f.x = 0;
                } else if (in_z) {
                    f.z = 0;
                }
            }
            const Vec3 way = turned(s.place, f);
            out.px += way.x;
            out.pz += way.z;
        });
        if (hit) out.actors.push_back(s.actor);
    }
}

bool World::meets(const FrameBound& box, const Transform& place, const Body& body) {
    Solid s{0, 0, -1, false, place, 0, {box}};
    s.find_middle();
    bool hit = false;
    meet(s, body, [&](const FrameBound&) { hit = true; });
    return hit;
}

std::optional<int> World::in_solid(std::uint32_t actor, const Body& body, int mount, unsigned apart) const {
    std::optional<int> in;
    for (const Solid& s : solids_) {
        if (s.actor != actor || (mount >= 0 && s.mount != mount) || (s.mount >= 0 && (apart >> s.mount & 1))) continue;
        bool hit = false;
        meet(s, body, [&](const FrameBound&) { hit = true; });
        in = in.value_or(0) + hit;
    }
    return in;
}

// How far along the way from last to at the first wall of the cell stands, at a height between its edges.
// Above 1: none.
float World::wall_on_the_way(const Cell& c, const Vec3& last, const Vec3& at) const {
    float first = 2;
    for (const std::uint32_t k : c.walls) {
        const Wall& w = walls_[k];
        const float dx = at.x - last.x, dz = at.z - last.z, wx = w.bx - w.ax, wz = w.bz - w.az;
        const float across = dx * wz - dz * wx;
        if (std::abs(across) < 1e-9f) continue;
        const float s = ((w.ax - last.x) * wz - (w.az - last.z) * wx) / across;
        const float u = ((w.ax - last.x) * dz - (w.az - last.z) * dx) / across;
        if (s < 0 || s > 1 || s >= first || u < 0 || u > 1) continue;
        const float y = last.y + (at.y - last.y) * s;
        if (y < w.a_high + (w.b_high - w.a_high) * u && y > w.a_low + (w.b_low - w.a_low) * u) first = s;
    }
    return first;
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
    const float length = sim_math::hypot(to.x - from.x, to.z - from.z);
    const int pieces = static_cast<int>(length / 0.1f) + 1;
    Vec3 last = from;
    for (int i = 1; i <= pieces; ++i) {
        const float t = static_cast<float>(i) / pieces;
        const Vec3 at{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t, from.z + (to.z - from.z) * t};
        const Cell* c = cell(at.x, at.z);
        if (c && wall_on_the_way(*c, last, at) <= 1) return true;
        last = at;
    }
    return false;
}

bool World::blocked(const Vec3& from, const Vec3& to, Vec3& at, bool floors) const {
    const float length = sim_math::hypot(to.x - from.x, to.z - from.z);
    const int pieces = static_cast<int>(length / 0.1f) + 1;
    Vec3 last = from;
    for (int i = 1; i <= pieces; ++i) {
        const float t = static_cast<float>(i) / pieces;
        at = {from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t, from.z + (to.z - from.z) * t};
        const Cell* c = cell(at.x, at.z);
        if (!c) return true;  // off the map
        // The wall first: the floor behind it may be a raised one.
        const float wall = wall_on_the_way(*c, last, at);
        if (wall <= 1) {
            // The program stops a shot right at the wall (RaycastWorld 0x454790).
            at = {last.x + (at.x - last.x) * wall, last.y + (at.y - last.y) * wall, last.z + (at.z - last.z) * wall};
            return true;
        }
        // A floor between the height before and the one now; bridges further up do not count. Nor does a deck: the
        // program tests a shot against the map (RaycastWorld 0x454790) and then against the bodies of the others.
        Floor f;
        if (floors && floor(at.x, at.z, last.y + 0.3f, f, Decks::Skip) && f.height > at.y) return true;
        last = at;
    }
    return false;
}

void World::remove(std::uint32_t actor) {
    solids_.erase(std::remove_if(solids_.begin(), solids_.end(), [&](const Solid& s) { return s.actor == actor; }),
                  solids_.end());
    for (Triangle& t : floors_)
        if (t.actor == actor) t.a.y = t.b.y = t.c.y = kNowhere;
}

// Through the actor's own floors, not all of the map's: a lift moves every step. Actor 0 is the ground, which has no
// index and never rises.
void World::raise(std::uint32_t actor, float dy) {
    const auto own = of_actor_.find(actor);
    if (own == of_actor_.end()) return;
    for (const std::uint32_t index : own->second) {
        Triangle& t = floors_[index];
        t.a.y += dy;
        t.b.y += dy;
        t.c.y += dy;
    }
}

void World::shift(std::uint32_t actor, const Vec3& by) {
    for (Solid& s : solids_)
        if (s.actor == actor) {
            s.place.t = s.place.t + by;
            s.find_middle();
        }
}

void World::remove_part(std::uint32_t actor, int mount) {
    const auto lost = [&](const Solid& s) { return s.actor == actor && s.mount == mount; };
    solids_.erase(std::remove_if(solids_.begin(), solids_.end(), lost), solids_.end());
}

void World::put(std::uint32_t actor, std::uint32_t number, int mount, const Model& model, const Transform& place,
                int frame) {
    for (Solid& s : solids_)
        if (s.actor == actor && s.model == number && s.mount == mount) stand_at(s, model, place, frame);
}

void World::exchange(std::uint32_t actor, std::uint32_t from, std::uint32_t to, const Model& model,
                     const Transform& place) {
    if (model.bounds.empty()) return;
    for (Solid& s : solids_) {
        if (s.actor != actor || s.model != from) continue;
        s.model = to;
        stand_at(s, model, place, 0);
    }
}

}  // namespace fcop

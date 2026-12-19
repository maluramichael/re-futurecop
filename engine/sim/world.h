#pragma once
#include <cstdint>
#include <vector>

#include "data/scene.h"
#include "data/terrain.h"

// What the player can stand on and walk into: the faces of the ground, walkable props as floors and solid actors as
// boxes. Coordinates as in Terrain: cells, x east, y up, z north.
namespace fcop {

class World {
public:
    World(const Terrain& terrain, const Scene& scene);

    struct Floor {
        float height = 0;
        std::uint8_t surface = 0;
        Vec3 normal{0, 1, 0};
        std::uint32_t actor = 0;  // whose floor, 0 the ground's
    };
    // The highest floor at (x, z) that is not above top. false when there is none.
    bool floor(float x, float z, float top, Floor& out) const;
    // Pushes an upright cylinder (feet at y) out of walls and solid actors and takes the speed into them away.
    // Edges lower than step do not count. true when it touched something.
    bool push(float& x, float& z, float y, float radius, float step, float tall, float& vx, float& vz) const;
    // Whether the ground hides to from from (for the camera).
    bool hidden(const Vec3& from, const Vec3& to) const;
    // Whether ground or a wall is in the way of a shot from from to to; at is where it hits.
    bool blocked(const Vec3& from, const Vec3& to, Vec3& at) const;
    // Takes a destroyed actor out: it stands in nobody's way any more.
    void remove(std::uint32_t actor);
    // An actor's floors and boxes go along: up by dy, or anywhere with its box.
    void raise(std::uint32_t actor, float dy);
    void shift(std::uint32_t actor, const Vec3& by);

    float width() const { return static_cast<float>(width_); }
    float depth() const { return static_cast<float>(depth_); }
    float border() const { return static_cast<float>(border_); }

private:
    struct Triangle {
        Vec3 a, b, c;
        std::uint8_t surface;
        std::uint32_t actor;
    };
    struct Wall {
        float ax, az, bx, bz, a_low, a_high, b_low, b_high;
    };
    struct Box {
        float west, south, east, north, low, high;
        std::uint32_t actor;
    };
    struct Cell {
        std::vector<std::uint32_t> floors, walls, boxes;
    };
    Cell* cell(int x, int z);
    const Cell* cell(float x, float z) const;
    void add_floor(const Vec3& a, const Vec3& b, const Vec3& c, std::uint8_t surface, std::uint32_t actor = 0);
    void add_wall(const GroundFace& face);
    void add_box(const Box& box);
    // The cells a rectangle touches.
    template <class Fn>
    void over(float west, float south, float east, float north, Fn fn);

    int width_ = 0, depth_ = 0, border_ = 0;
    std::vector<Cell> cells_;  // row 0 holds z -1 to 0
    std::vector<Triangle> floors_;
    std::vector<Wall> walls_;
    std::vector<Box> boxes_;
};

}  // namespace fcop

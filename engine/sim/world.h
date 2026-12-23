#pragma once
#include <array>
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
    // Whether this actor's box is one of those one runs into.
    static bool stands_in_the_way(const Actor& actor);
    // The box of an actor that came into the world later.
    void add_solid(std::uint32_t actor, const Bounds& box);
    // The boxes of a model that stands there: its parts when it has some, so one can go inside, else the whole.
    void add_solid(std::uint32_t actor, const Model& model, const Transform& place);
    // What one can stand on of a model that came into the world later.
    void add_platform(std::uint32_t actor, const Model& model, const Transform& place);
    // The same for one that has moved or turned: its floors lie where the model is now.
    void lay(std::uint32_t actor, const Model& model, const Transform& place);
    // They go along with a model that turns.
    void place(std::uint32_t actor, const Model& model, const Transform& at);
    // The highest floor at (x, z) that is not above top. false when there is none.
    bool floor(float x, float z, float top, Floor& out) const;
    // Whether an upright cylinder (feet at y) touches a wall or a solid actor. Edges lower than step do not count.
    bool touches(float x, float z, float y, float radius, float step, float tall) const;
    // What the body's box ran into. x, z: which way it is thrown back, plane: how the last wall found lies (as
    // GroundFace::plane), 0 touched nothing.
    struct Contact {
        int x = 0, z = 0, plane = 0;
    };
    // The box of four corners moving from from to to, as the original tests it: the way of each corner and the four
    // sides against walls and solid actors. A corner's y is the height that is tested.
    Contact strike(const std::array<Vec3, 4>& from, const std::array<Vec3, 4>& to) const;
    // Whether the ground hides to from from (for the camera).
    bool hidden(const Vec3& from, const Vec3& to) const;
    // Whether ground or a wall is in the way of a shot from from to to; at is where it hits.
    bool blocked(const Vec3& from, const Vec3& to, Vec3& at) const;
    // Takes a destroyed actor out: it stands in nobody's way any more.
    void remove(std::uint32_t actor);
    // An actor's floors and boxes go along: up by dy, or anywhere with its box.
    void raise(std::uint32_t actor, float dy);
    void shift(std::uint32_t actor, const Vec3& by);
    // Another box for an actor that has one.
    void reshape(std::uint32_t actor, const Bounds& box);
    // Whether moving this actor's box by `by` brings it nearer than `radius` to whoever stands at `feet`.
    bool runs_into(std::uint32_t actor, const Vec3& by, const Vec3& feet, float radius, float tall) const;

    float width() const { return static_cast<float>(width_); }
    float depth() const { return static_cast<float>(depth_); }
    float border() const { return static_cast<float>(border_); }

    // The animation tracks of the player's legs: the walker finishes the running one before it changes its step.
    std::vector<Track> legs;

private:
    struct Triangle {
        Vec3 a, b, c;
        std::uint8_t surface;
        std::uint32_t actor;
    };
    static std::vector<Triangle> floors_of(std::uint32_t actor, const Model& model, const Transform& place);
    struct Wall {
        float ax, az, bx, bz, a_low, a_high, b_low, b_high;
        int plane;
    };
    struct Box {
        float west, south, east, north, low, high;
        std::uint32_t actor;
        std::array<std::array<float, 2>, 4> corner;  // its outline from above, it may be turned
    };
    static Box upright(std::uint32_t actor, const Bounds& box);
    static std::vector<Box> boxes_of(std::uint32_t actor, const Model& model, const Transform& place);
    struct Cell {
        std::vector<std::uint32_t> floors, walls, boxes;
    };
    Cell* cell(int x, int z);
    const Cell* cell(float x, float z) const;
    void add_floor(const Vec3& a, const Vec3& b, const Vec3& c, std::uint8_t surface, std::uint32_t actor = 0);
    void add_wall(const GroundFace& face);
    void add_box(const Box& box);
    void moved(std::size_t box);
    bool crosses_wall(const Cell& cell, const Vec3& last, const Vec3& at) const;
    // The plane of the first wall the way from a to b crosses, at is where; 0 none.
    int crossed(const Vec3& a, const Vec3& b, Vec3& at) const;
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

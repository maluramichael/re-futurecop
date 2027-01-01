#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include "data/scene.h"
#include "data/terrain.h"

// What the player can stand on and walk into: the faces of the ground, walkable props as floors and the actors that
// stand in the way with the boxes of their models. Coordinates as in Terrain: cells, x east, y up, z north.
namespace fcop {

class World {
public:
    // ponytail: "tough" of the route tests, no actor pushes the body. Goes with Combat::spares.
    bool ghost = false;
    World(const Terrain& terrain, const Scene& scene);

    struct Floor {
        float height = 0;
        std::uint8_t surface = 0;
        Vec3 normal{0, 1, 0};
        std::uint32_t actor = 0;  // whose floor, 0 the ground's
    };
    // Whether this actor's boxes are among those one runs into.
    static bool stands_in_the_way(const Actor& actor);
    // Whether this class has a body: what a shot can meet, and with a flag one runs into.
    static bool has_body(int kind);
    // A part of an actor with a body: the World keeps those of the mission, the others come as they are made. Shots
    // meet every part, one runs into the first one only, and only if the actor stands in the way.
    void add_solid(const Actor& actor, const Model& model, const Transform& place, std::uint32_t number, int mount,
                   bool first);
    // What one can stand on of a model that came into the world later.
    void add_platform(std::uint32_t actor, const Model& model, const Transform& place);
    // The same for one that has moved or turned: its floors lie where the model is now.
    void lay(std::uint32_t actor, const Model& model, const Transform& place);
    // Whether one can stand on this actor: a path mover (classes 5, 20, 26, 28) with 0x4000 in its path flags, a
    // turret (6, 8, 30, 33, 36) with 0x10 in its own.
    static bool is_deck(const Actor& actor);
    // Its floors, the tops of its model's boxes, where the model is now.
    void deck(std::uint32_t actor, const Model& model, const Transform& place);
    // The highest floor at (x, z) that is not above top. false when there is none.
    bool floor(float x, float z, float top, Floor& out) const;
    Vec3 ground_normal(const Vec3& at) const;
    // Whether an upright cylinder (feet at y) touches a wall or a solid actor. Edges lower than step do not count.
    bool touches(float x, float z, float y, float radius, float step, float tall) const;
    // What the body's box ran into. x, z: which way the walls throw it back, plane: how the last wall found lies (as
    // GroundFace::plane), 0 touched no wall. px, pz: how actors push it, in the units of a speed, and which ones.
    struct Contact {
        int x = 0, z = 0, plane = 0;
        float px = 0, pz = 0;
        std::vector<std::uint32_t> actors;
        bool any() const { return plane || !actors.empty(); }
    };
    // The player as actors see it, in cells.
    struct Body {
        Transform place;             // the feet, turned as the model is
        Vec3 middle;                 // of the legs' box, cells, as it was before this step's move
        Vec3 centre, half;           // the box it collides with, model space
        float ground = 0, tall = 0;  // radius and half height of the rough test before the boxes
    };
    // Whether the body overlaps this one model box, as two actors are tested.
    static bool meets(const FrameBound& box, const Transform& place, const Body& body);
    // Adds the actors the body is in to out, and their push.
    void push(const Body& body, Contact& out) const;
    // Whether the body is in a solid of this actor, nothing when the actor has none. A flying shot is a body too.
    // mount: only the part on that mount, below 0 any.
    std::optional<int> in_solid(std::uint32_t actor, const Body& body, int mount = -1, unsigned apart = 0) const;
    // The box of four corners moving from from to to, as the original tests it: the way of each corner and the four
    // sides against walls. A corner's y is the height that is tested.
    Contact strike(const std::array<Vec3, 4>& from, const std::array<Vec3, 4>& to) const;
    // Whether the ground hides to from from (for the camera).
    bool hidden(const Vec3& from, const Vec3& to) const;
    // Whether ground or a wall is in the way of a shot from from to to; at is where it hits. Without floors only walls
    // and the edge of the map.
    bool blocked(const Vec3& from, const Vec3& to, Vec3& at, bool floors = true) const;
    // The original's ground test of a flying shot, made where a step ends: below the map's face there, which is the
    // highest one up to 1/16 over the shot, else the lowest, else height 0 (UpdateProjectile 0x4231d0,
    // GroundHeightBelow 0x453ef0). A raised floor over the shot does not count while there is one under it.
    bool under_ground(const Vec3& at) const;
    // That height itself.
    float ground_height(const Vec3& at) const;
    // Takes a destroyed actor out: it stands in nobody's way any more.
    void remove(std::uint32_t actor);
    // The same for one part that was shot off.
    void remove_part(std::uint32_t actor, int mount);
    // An actor's floors and boxes go along: up by dy, or anywhere with its box.
    void raise(std::uint32_t actor, float dy);
    void shift(std::uint32_t actor, const Vec3& by);
    // The part with this model and mount stands elsewhere now or shows another frame: a swinging door, a tipping box.
    void put(std::uint32_t actor, std::uint32_t number, int mount, const Model& model, const Transform& place,
             int frame = 0);
    // The part added with model `from` shows model `to` from now on and has its boxes: a laser fence that goes out.
    void exchange(std::uint32_t actor, std::uint32_t from, std::uint32_t to, const Model& model,
                  const Transform& place);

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
    static std::optional<float> height_at(const Triangle& t, float x, float z);
    const Triangle* ground_below(const Vec3& at, float& height) const;
    static std::vector<Triangle> floors_of(std::uint32_t actor, const Model& model, const Transform& place);
    // The floors of this actor are these now.
    void set_floors(std::uint32_t actor, const std::vector<Triangle>& fresh);
    struct Wall {
        float ax, az, bx, bz, a_low, a_high, b_low, b_high;
        int plane;
    };
    struct Solid {
        std::uint32_t actor, model;
        int mount;
        bool blocks;  // one runs into it, else only shots meet it
        Transform place;
        float push;                     // per axis, in the units of a speed
        std::vector<FrameBound> boxes;  // of the frame it shows: the whole, then its parts
        // The whole box in the world, kept here for the rough test: the path search spends most of its time in it.
        Vec3 middle{};
        float ground = 0, tall = 0;
        void find_middle();  // after place or boxes changed
    };
    static void stand_at(Solid& solid, const Model& model, const Transform& place, int frame);
    // Calls hit(part) for every part box of the solid that the body is in.
    template <class Fn>
    static void meet(const Solid& solid, const Body& body, Fn hit);
    struct Cell {
        std::vector<std::uint32_t> floors, walls;
    };
    Cell* cell(int x, int z);
    const Cell* cell(int x, int z) const;
    const Cell* cell(float x, float z) const;
    void add_floor(const Vec3& a, const Vec3& b, const Vec3& c, std::uint8_t surface, std::uint32_t actor = 0);
    void add_wall(const GroundFace& face);
    float wall_on_the_way(const Cell& cell, const Vec3& last, const Vec3& at) const;
    // The plane of the first wall the way from a to b crosses, at is where; 0 none.
    int crossed(const Vec3& a, const Vec3& b, Vec3& at) const;
    // The cells a rectangle touches.
    template <class Fn>
    void over(float west, float south, float east, float north, Fn fn);

    int width_ = 0, depth_ = 0, border_ = 0;
    std::vector<Cell> cells_;  // row 0 holds z -1 to 0
    std::vector<Triangle> floors_;
    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> of_actor_;  // where in floors_ an actor's lie
    std::vector<Wall> walls_;
    std::vector<Solid> solids_;
};

}  // namespace fcop

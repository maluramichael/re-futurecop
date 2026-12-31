#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "data/actors.h"
#include "data/model.h"
#include "data/terrain.h"
#include "gfx/camera.h"

// The actors of a mission standing on its ground, and their triangles.
namespace fcop {

// The heights of the floors of a terrain.
class Ground {
public:
    explicit Ground(const Terrain& terrain);
    // Every floor above or below the point, lowest first. x to the east, z to the north, as in Terrain.
    std::vector<float> heights(float x, float z) const;
    // Which way the floor closest to the height y looks; straight up where there is none.
    Vec3 normal(float x, float z, float y) const;

private:
    struct Triangle {
        Vec3 a, b, c;
    };
    static bool hit(const Triangle& t, float x, float z, float& y);
    std::map<std::pair<int, int>, std::vector<Triangle>> cells_;
};

// Added to the texture coordinates of a whole model, in texels: the same actor in the colours of the other side
// (fields 14 and 15 of what lives in the world).
struct Shift {
    int u = 0, v = 0;
};

// One model at its place in the world.
struct Instance {
    std::uint32_t model = 0;   // Cobj number
    std::uint32_t actor = 0;   // number of the actor it belongs to
    Transform place;           // model space to world
    std::uint32_t parent = 0;  // the model it is mounted on, and the mount: it rides along when that one moves
    int mount = -1;
    int moves = 0;   // of an enemy, built again every picture: 1 goes with its body, 2 also turns with its guns
    Transform home;  // place as it started, for those
    int track = 0;   // the animation it plays, and the second of the mission it started
    float since = 0;
    int still = -1;       // the frame a script has stopped it at, -1 it runs
    bool hidden = false;  // there, but not drawn (actor flag 0x20)
    bool shadow = false;  // the actor's main model, its flags ask for a shadow
    bool flat = false;    // sorted where it is, not nearer (see add_frame)
    Shift shift;
};
// The frame an instance shows at this second of the mission.
int shown_frame(const Instance& instance, const Model& model, float time);

// A textured rectangle laid on the ground or a wall (class 97), its corners in the world.
struct Decal {
    std::uint32_t actor = 0;
    ModelFace face;  // texture, colour and blending
    Vec3 corner[4];  // as the four uv of the face: top left, top right, bottom right, bottom left
};

// A screen of class 34 that shows the picture of the running radio message, its corners like those of a decal.
struct VideoScreen {
    std::uint32_t actor = 0;
    bool two_sided = false;
    Vec3 corner[4];  // top left, top right, bottom right, bottom left
};

// A node of a path (Cnet): where it is in cells, x east, y up, z north, and up to four nodes it leads to.
struct PathNode {
    Vec3 at;
    int link[4] = {-1, -1, -1, -1};
    bool blocked = false;  // nobody drives to it until a script opens it
};

// How a contact trigger knows whom it waits for; a box has none of these.
constexpr int kByClass = 1, kByActor = 2;
// Flags of a trigger box, the others are in sim/triggers.h.
constexpr int kBoxStays = 0x02;  // fires every step while somebody is in, else only once
constexpr int kBoxOff = 0x10;    // until a script switches it on

// The box of a trigger: whoever it waits for runs its script on stepping in (class 95) or on touching it (class 14).
struct TriggerBox {
    std::uint32_t actor = 0;
    Vec3 centre, half;  // cells
    int flags = 0;      // of the actor's flag byte, sim/triggers.h
    int who = -1;       // of a box -1 the player, else the actors with this number; of a contact what match says
    int match = 0;      // of a contact trigger kByClass, kByActor or one the engine does not know, 0 a box
    // A contact trigger that goes along with a part of another actor (class 38): that actor, 0 none, and the part,
    // below 0 its origin. Its half sizes lie along the axes of that actor's model.
    std::uint32_t rides = 0;
    int part = -1;
    int hurts = 0;       // hit points it takes from the player in every step of the touch
    bool sends = false;  // a teleporter (class 29): the player who touches it is set down at `to`
    Vec3 to;
};

// Middle, radius and half height of a model as its first frame has them (3DBB). The middle counts from its origin.
struct Extent {
    Vec3 centre;
    float radius = 0, half = 0;
};

struct Scene {
    std::string error;
    std::map<std::uint32_t, Model> models;                 // every Cobj of the mission
    std::map<std::uint32_t, std::vector<PathNode>> paths;  // every Cnet
    std::vector<std::uint32_t> path_order;                 // their numbers in the order of the file
    // Scripts name a net by its place in the file, from 0. Null when there is none.
    std::vector<PathNode>* net(int place) {
        return place >= 0 && place < static_cast<int>(path_order.size()) ? &paths.at(path_order[place]) : nullptr;
    }
    std::vector<Actor> actors;
    std::vector<Instance> instances;
    std::vector<Instance> waiting;  // of the spawners that wait for a script: not in the world
    std::vector<TriggerBox> triggers;
    std::vector<Decal> decals;
    std::vector<VideoScreen> screens;
};

Scene build_scene(const MissionFile& mission, const Terrain& terrain);

// An actor is destroyed: each of its models gives way to what is left of it, or goes. What is left stays where it is
// and belongs to no actor any more.
void leave_wreck(Scene& scene, std::uint32_t actor);

// A way a foot soldier dies: the animation, how long until it says that it is over, and whether a rest stays.
struct Fall {
    int track = 0;
    int ticks = 0;  // of 1/300 s
    bool rest = true;
};
// All ways of an actor of class 5, 26 or 27, each as likely as the others; empty for one that is gone at once. Class 26
// has one way of its own for the electric weapons.
std::vector<Fall> falls(const Scene& scene, const Actor& actor, bool shocked = false);

// Turned so that the model's front (z) points to heading (radians from north to east), moved to at.
Transform stand(const Vec3& at, float heading);

struct Bounds {
    Vec3 low, high;
};
// The radius of a model (3DBB, first frame), 0 without one, and of the first model an actor shows.
float model_radius(const Scene& scene, std::uint32_t model);
float model_radius(const Scene& scene, const std::vector<Instance>& instances, std::uint32_t actor);
// Grows out around the model at place, as its first frame shows it.
void enclose(Bounds& out, const Model& model, const Transform& place);
constexpr Bounds kNothing{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};

// The player's parts standing at legs, as the two animation frames show them: legs, cockpit, a gun pod on either
// side and light bar. The pilot in slot 5 is only seen when he is thrown out (sim/ejection.h).
struct Part {
    std::uint32_t model = 0;
    Transform place;
    int frame = 0;
    Shift shift;
};
// How the walker's cockpit, with all that hangs on it, leans from its mount, in 4096 a turn: pitch tips the front down,
// yaw turns it as the heading does.
struct Lean {
    int pitch = 0, yaw = 0;
};
// Where a point of the level cockpit goes with the lean. mount: where the cockpit sits, heading as of stand().
Vec3 lean_point(const Vec3& point, const Vec3& mount, float heading, const Lean& lean);

// back: how far each gun pod stands back along its axis, in cells, the right one first.
std::vector<Part> walker_parts(const Scene& scene, const Actor& player, const Transform& legs, float heading,
                               int legs_frame, int cockpit_frame, const std::array<float, 2>& back = {},
                               const Lean& lean = {});
// Point 0 of the guns of the two arm pods among these parts of the walker, the right one first. nullopt without pods.
std::optional<std::array<Vec3, 2>> walker_arms(const Scene& scene, const Actor& player, const std::vector<Part>& parts);

// Where something sits on a model: its mount, or the top of the model when it has none.
Vec3 top_of(const Model& parent, int mount_slot, int frame);

constexpr int kModelPages = kPages + 1;  // the last one holds the untextured faces

// Triangle lists by texture page, clockwise on the screen where they show.
struct SceneMesh {
    std::array<TerrainMesh, kModelPages> pages;  // solid and half blended
    std::array<std::vector<TerrainVertex>, kModelPages> add;
    std::vector<TerrainVertex> mirrors;                 // half blended pictures behind shiny faces, see data/mirror.h
    std::map<int, std::vector<TerrainVertex>> sprites;  // added light, by Cpyr sprite id
    // Both are taken off what lies behind: untextured shadows, and dark smoke by Cpyr sprite id.
    std::vector<TerrainVertex> shadows;
    std::map<int, std::vector<TerrainVertex>> dark;
    // Written to the depth only, before dark smoke and what adds: see add_frame. Of the translucent faces only the
    // solid texels count.
    std::array<TerrainMesh, kModelPages> cover;
};

// A colour (0x80 neutral) as the light leaves it on a surface with this normal in world space.
std::uint32_t lit_color(std::uint32_t rgb, const Vec3& normal);

// Only the first animation track plays, the state at rest. Effects and mirrors go by the eye, so models that
// have some count as animated.
bool is_animated(const Model& model);
void add_model(SceneMesh& out, const Model& model, const Transform& place, float time, const Camera& eye);
// The shadow of a model standing at place, on the ground at this height: an octagon from the box of the frame, darkest
// in the middle, gone 8 cells up.
void add_shadow(SceneMesh& out, const Model& model, const Transform& place, int frame, float ground);
// What the model lists of a mesh hold, and then: sorts what came in since half a cell nearer, as add_frame does.
using ListSizes = std::array<std::array<std::size_t, 3>, kModelPages>;
ListSizes list_sizes(const SceneMesh& mesh);
void sort_nearer(SceneMesh& out, const ListSizes& had, const Camera& eye);
// A model that moves. The program sorts a model's faces half a cell nearer than they are (EmitModelFace 0x428690), so
// it covers the glows and the smoke just before it: the faces stay where they are and go into cover that much nearer,
// the added light of the model itself moves there. sorted_nearer false for Instance::flat, and for what stands still
// (cover_standing).
void add_frame(SceneMesh& out, const Model& model, const Transform& place, int frame, float time, const Camera& eye,
               const Shift& shift = {}, bool sorted_nearer = true);
// The shift of an actor's own record, none for the classes that keep something else there.
Shift texture_shift(const Actor& actor);
// Clockwise on the screen it shows, two_sided from behind as well.
void add_face(SceneMesh& out, const ModelFace& face, const TerrainVertex* v, bool two_sided = false);

// A face of a posed model in the world, coloured and textured as add_frame draws it.
struct PosedFace {
    ModelFace face;
    TerrainVertex v[4] = {};
};
// What hangs on one bone of a skeleton, in model space.
struct PosedLimb {
    struct Face {
        PosedFace posed;
        Vec3 normal[4];  // one a corner
    };
    Vec3 joint;
    std::vector<Face> faces;  // of all groups, but none that reaches over to another bone
};
struct PosedBody {
    Vec3 origin;  // of the model, where it stands
    std::vector<PosedFace> faces;
    std::vector<PosedLimb> limbs;  // of the actor's main model when that has a skeleton
    float middle = 0;              // how far the middle of that model's box is above its origin
};
// What the actor shows after time seconds, face by face: that flies when it breaks. Null without a model. With only it
// is that one of its models.
std::shared_ptr<const PosedBody> posed_body(const Scene& scene, std::uint32_t actor, float time,
                                            const Instance* only = nullptr);
// The video screens, only for the time a radio picture is on show (TerrainView::set_video).
void add_screens(SceneMesh& out, const Scene& scene);
// The instances that move (animated) or the ones that stand still, as they look from eye after time seconds. The
// standing ones are built once: sorted gets their faces and their own light where they are, for cover_standing.
SceneMesh scene_mesh(const Scene& scene, bool animated, float time, const Camera& eye, SceneMesh* sorted = nullptr);
// Every picture: what add_frame does for a model that moves, for the standing ones in sorted, towards this eye.
void cover_standing(SceneMesh& out, const SceneMesh& sorted, const Camera& eye);

}  // namespace fcop

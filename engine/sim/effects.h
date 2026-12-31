#pragma once
#include <cstdint>
#include <vector>

#include "data/effects.h"
#include "data/scene.h"
#include "sim/arcs.h"
#include "sim/limbs.h"

// The effects of a mission as time goes on: particles to draw and sounds to start. The same events give the same
// pictures. Which definition a weapon or an actor uses is from the data, how a particle moves is the engine's own.
namespace fcop {

// Of EffectEvent::shot: not a shot but the actor of that number, and the player while a supply station serves.
constexpr std::uint32_t kCarried = 0x80000000u, kServed = 0xFFFFFFFFu;

constexpr std::size_t kMostParticles = 700;  // program: points of showers
constexpr float kShortest = 0.1f;            // seconds a particle shows at least
constexpr float kHalfBody = 0.5f;            // of what has no model, the program's own value

// What an event names besides the four columns of a damage table.
constexpr int kTorn = 4, kFalls = 5, kShocked = 6;

// The model an effect is made on, for the point its definition names (GetEffectAnchor 0x42c4d0).
struct ModelPoints {
    std::array<Vec3, 4> mounts{};  // in model space, zero where the model has none
    Vec3 middle{};                 // of its box in the frame it shows
    Transform turn{};              // how it stands, without the place
};

// Something that shows or sounds, as the combat reports it.
struct EffectEvent {
    Vec3 at;
    int effect = 0;  // definition, 0 none
    int bank = 0;
    int sound = 0;        // sound code, 0 none
    bool player = false;  // the sound is the player's side's
    // Of an actor: its damage table and the column instead of an effect, or effect if it has one instead of a table.
    // column -1: not an actor.
    int table = 0, column = -1;
    std::uint32_t shot = 0;   // what the effect goes with: a shot or kCarried and an actor, 0 nothing
    bool alone = false;       // without its sound and its chain
    int kinds = 0;            // with a column: the kinds of damage the actor took, they pick the groups of its table
    Vec3 way{};               // where what made it faces, zero none
    ModelPoints points{};     // of the model at `at`: all but glows show at one of them
    float half = 0;           // half the height of the actor it is about, 0 unknown
    float radius = 0;         // of its model: the sizes a definition takes from its source count from it, 0 unknown
    std::uint32_t drops = 0;  // kCarried and an actor: what an earlier damage band of it still repeats ends
    std::uint32_t actor = 0;  // with a column: that actor
    std::shared_ptr<const PosedBody> body{};  // its faces, what a debris effect of the event throws
    Vec3 away{};  // unit length: from whoever tore it, its pieces fly that way too; zero nobody did
};

// A piece of something that broke as it flies: a face of its model, or the model as a whole.
struct Piece {
    std::shared_ptr<const PosedBody> body;
    const EffectDef* look = nullptr;
    int bank = 0, depth = 0;
    std::size_t first = 0, count = 0;              // its faces in the body
    Vec3 origin;                                   // the point of those that is at `at` now
    Vec3 at, way;                                  // way in cells per second
    float turn = 0, tip = 0, turns = 0, tips = 0;  // radians about the vertical and the level axis, and per second
    float fall = 0, floor = 0, age = 0, life = 0, radius = 0;
};

struct Particle {
    Vec3 at, way;  // way in cells per second
    float age = 0, life = 0, size = 0;
    std::uint32_t from = 0, to = 0;
    int sprite = -1;
    float fade = 0;  // from -> to within so long
    float lift = 0, grow = 0, angle = 0, spin = 0;
    float floor = -1e9f;               // it comes to rest there, a point of a shower without a map ends there
    bool dark = false, level = false;  // as its definition
    float drag = 0, drift = 0;         // of a point of a shower, as its definition
    float pull = 0;                    // likewise, towards the middle of the shower
    Vec3 middle{};
    int dots = 0;        // above 0: a point of a shower so many pixels of 480 lines across
    int colours = 0;     // of such a point: shape of its definition
    bool glows = false;  // and whether it adds its colour
};

// The ribbon a glow (class 87) draws behind the shot it goes with: a point every gap, each fading on its own.
struct Trail {
    struct Point {
        Vec3 at, way;
        float age = 0, turned = 0;  // turned: of the flame picture on it
    };
    std::uint32_t shot = 0;  // 0 the shot has ended
    const EffectDef* look = nullptr;
    Vec3 head, last;            // where the shot is, and where the newest point was made
    Vec3 jet{};                 // of a resting emitter: the way its points fly
    bool fed = false;           // follow() was called since the last step
    std::vector<Point> points;  // oldest first
    // Of one that goes by itself (debris, a resting emitter): where it flies, and how long it burns.
    Vec3 way{};
    float fall = 0, floor = 0, age = 0, lasts = 0;
};

// A ring (class 92) that neither grows nor fades: it turns around the actor it hangs on.
struct Halo {
    const EffectDef* look = nullptr;
    std::uint32_t with = 0;
    Vec3 centre;
    Vec3 off{};  // from what it goes with to where it shows
    float radius = 0;
    int ticks = 0;
    bool fed = true;  // the actor was still there in this step
};

// A disc of light (class 89).
struct Disc {
    const EffectDef* look = nullptr;
    std::uint32_t with = 0;
    Vec3 centre;
    float radius = 0;           // at the start
    float age = 0, turned = 0;  // turned: radians
    bool fed = true;            // what it goes with was still there in this step
    Vec3 off{};                 // from what it goes with to where it shows
};

// A ring or a ball (class 92) that grows and fades.
struct Ripple {
    const EffectDef* look = nullptr;
    std::uint32_t with = 0;
    Vec3 centre;
    float radius = 0, swell = 0;
    float turned = 0, tipped = 1024;  // of a flat one, as add_flat_ring takes them
    int ticks = 0;
    bool fed = true;
    Vec3 off{};  // as of a disc
};

struct SoundStart {
    int code = 0, wave = 0, most = 1;
    Vec3 at;
};

class Effects {
public:
    // The data has to outlive the effects.
    explicit Effects(const EffectData& data) : data_(data) {}
    void play(const EffectEvent& event);
    // Where a shot is now and which way it flies (unit length), after the step and its events. A shot that is not
    // followed any more has ended, its trail fades out. The same for whatever else an effect goes with.
    void follow(std::uint32_t shot, const Vec3& at, const Vec3& way);
    // Hangs an effect on an actor, the radius of its model given: it goes along, repeats as its definition says and
    // ends with the actor (not followed any more) or with take_down(). The shape is the actor's vertices around at, for
    // the beams that start at one.
    void hang(std::uint32_t actor, int effect, const Vec3& at, float size, Shape shape = {}, const Vec3& own = {});
    // The floors and the player, for the beams that go for them.
    void surroundings(const Around& around) { around_ = around; }
    void take_down(std::uint32_t actor, int effect);
    // One step of 8 ticks of 1/300 s.
    void step();

    const std::vector<Particle>& particles() const { return particles_; }
    const std::vector<Piece>& pieces() const { return pieces_; }
    const std::vector<Limbs>& limbs() const { return limbs_; }
    const std::vector<Trail>& trails() const { return trails_; }
    const std::vector<Arc>& arcs() const { return arcs_; }
    const std::vector<Halo>& halos() const { return halos_; }
    const std::vector<Disc>& discs() const { return discs_; }
    const std::vector<Ripple>& ripples() const { return ripples_; }
    const EffectData& data() const { return data_; }
    // The sounds started since the last call.
    std::vector<SoundStart> take_sounds();

private:
    // What an effect goes with, handed on to its chain.
    struct Source {
        std::uint32_t shot = 0;
        bool alone = false;
        int hung = 0;    // the effect that hangs on the actor and led to this one, 0 none
        float size = 0;  // what a size of 0 in a definition stands for, 0 unknown
        Vec3 way{};
        Shape shape{};
        bool copy = false;  // one of the repeats: with its sound, without a chain or repeats of its own
        float below = 0;    // how far under the place the floor is when the map has none, 0 as far as size
        std::shared_ptr<const PosedBody> body{};  // what debris is thrown off
        bool landed = false;                      // where a piece of it ended, not where it stood
        ModelPoints points{};                     // see EffectEvent
        int point = 255;                          // the point the effect before it named
        Vec3 away{};                              // see EffectEvent, the program hands it to no chain
        Vec3 own{};                               // from the middle of the actor to its own place
        std::uint32_t seed = 0;                   // of the points a shower throws again and again, 0 not yet drawn
    };
    // A chain that waits, or the repeats of an effect.
    struct Later {
        Vec3 at;
        int effect = 0, bank = 0, left = 1;
        float wait = 0, every = 0;
        Source from;
        bool ends = false;  // with what it goes with
        bool fed = true;    // that was still there in this step
    };
    void show_table(const EffectEvent& event);
    // The definition of that number, in the other bank when this one does not have it, or null.
    const EffectDef* look_up(int bank, int effect) const;
    // Whether the chain of that effect comes round to it again.
    bool looped(int bank, int effect) const;
    void spawn(int bank, int effect, const Vec3& at, bool player, int depth, const Source& from);
    static Source chained(const Source& from, int point);
    static Source repeated(const Source& from, int point, std::uint32_t seed);
    // What spawn() starts of classes 87, 89, 92 and 93.
    void start_trail(const EffectDef& d, const Vec3& at, std::uint32_t shot, const Vec3& way);
    void start_disc(const EffectDef& d, const Vec3& at, const Vec3& off, const Source& from);
    void start_ripple(const EffectDef& d, const Vec3& at, const Vec3& off, const Source& from);
    Particle particle(const EffectDef& d, const Vec3& at, float size);
    // Class 94 (sim/showers.cpp): throws the points of a shower around at, for what stands at place.
    void shower(const EffectDef& d, const Vec3& place, const Vec3& at, const Source& from);
    void step_shower_points();
    // Class 90: throws the pieces of the body. Nothing without one, as in the program.
    void shatter(int bank, const EffectDef& look, const Vec3& place, const Vec3& effect_offset, int depth,
                 const Source& from);
    // How a piece leaves that lies that far from the middle of what broke, cells a second.
    Vec3 thrown(const EffectDef& look, const Vec3& out, const Vec3& away);
    void tear(const EffectDef& look, const Source& from, float floor);  // limb by limb
    void step_particles();
    void step_pieces();
    void step_trails();
    void step_rings();
    void run_later();  // the chains that wait and the repeats
    void later(const Later& next);
    void sound(int code, const Vec3& at, bool player);
    float random();  // 0 to 1
    float between(const float (&range)[2]) { return range[0] + random() * (range[1] - range[0]); }

    const EffectData& data_;
    Around around_;
    std::vector<Particle> particles_;
    std::vector<Piece> pieces_;
    std::vector<Limbs> limbs_;
    std::vector<Trail> trails_;
    std::vector<Arc> arcs_;
    std::vector<Halo> halos_;
    std::vector<Disc> discs_;
    std::vector<Ripple> ripples_;
    std::vector<Later> later_;
    std::vector<SoundStart> sounds_;
    std::uint32_t seed_ = 1;
    std::size_t steps_ = 0;  // of the showers
};

// The colour t (0 to 1) of the way from one to the other, opaque.
std::uint32_t mix(std::uint32_t from, std::uint32_t to, float t);

struct Glow {
    std::uint32_t color;
    bool over;
};

// The colour of a point of a glow (class 87) at this age in seconds, and whether it has run out.
Glow glow_at(const EffectDef& look, float age);

// How a flat ring is cut.
struct RingCut {
    int pieces = 32;
    bool one_band = false;  // only from radius to radius + width
    bool dashed = false;    // the half of every eighth that lies along an axis
};
// A flat ring of light: as bright as color between two bands of the width that end in edge, or one of them from edge to
// color. Its plane is turned by two angles (4096 a turn) about the vertical and the level axis.
void add_flat_ring(std::vector<TerrainVertex>& list, const Vec3& centre, float radius, float width, float turned,
                   float tipped, std::uint32_t edge, std::uint32_t color, const Vec3& eye, const RingCut& cut = {});
// A thin shell, its colour goes from the top to the lower edge. With rim it is faint where one looks through it and
// bright at its rim.
enum class ShellPart { Whole, Front, Top };
void add_shell(std::vector<TerrainVertex>& list, const Vec3& middle, const Vec3& ahead, float radius, ShellPart part,
               std::uint32_t top, std::uint32_t low, const Vec3& eye, bool rim = true);
// A round glow turned to the eye, whose right and up these are: as bright up to core of its radius, black at its edge.
void add_glow(std::vector<TerrainVertex>& list, const Vec3& at, float radius, float core, std::uint32_t color,
              const Vec3& right, const Vec3& up);
// What an actor's event shows, with the faces that fly: the event itself, and when a turret breaks one more for each of
// its other models. Those are actors of their own in the original, with their own size, place and draw.
std::vector<EffectEvent> by_part(const Scene& scene, EffectEvent event, double seconds);
// The pieces of what broke, textured as they were.
void add_pieces(SceneMesh& out, const std::vector<Piece>& pieces, const Camera& eye);
// The particles as they look from eye: sprites into out.sprites, points into the untextured light.
void add_particles(SceneMesh& out, const Effects& effects, const Camera& eye);

}  // namespace fcop

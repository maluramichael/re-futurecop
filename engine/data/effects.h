#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "data/actors.h"
#include "data/mission_file.h"

// What weapons and destroyed actors show and sound: the effect definitions (Csfx, and actors of classes 87 to 94),
// the damage tables (class 91), the sound table (Cshd), the sounds (Cwav) and the particle sprites (Cpyr).
// docs/formate.md says which of this is proven.
namespace fcop {

// One effect definition, as far as the engine reads it. Lengths in cells, times in seconds, colours 0xRRGGBB.
struct EffectDef {
    int kind = 0;              // class 87, 88, 89, 90, 92, 93 or 94
    int chain = 0;             // the effect made after delay along with this one, 0 none
    int offset_angle[2] = {};  // words 0x18 and 0x1a; below 0 is random up to its negation
    float offset_length = 0;   // word 0x1c, cells
    int sound = 0;             // sound code, 0 none
    float delay = 0;           // of the chain
    int sprite = -1;           // Cpyr sprite id (class 93), else flat points
    int count = 1;             // particles, lines of a beam (class 88)
    int again = 1;             // how often it shows in all, 0 as long as what it was made at
    float pause = 0;           // seconds in between
    // Which point of the model it is made on (byte 0x1E): 0 to 3 a mount, 255 whatever made it named, else the middle.
    int point = 255;
    bool point_turns = false;  // that point turns with the model (flags 0x4 and 0x100), else it keeps the map's axes
    bool closes = false;       // its chain follows the last of them instead of the delay
    bool stops = false;        // the repeats end with what it was made at
    float spread = 0;          // class 88: how far a line strays with every piece
    float size = 0;            // across
    float life = 0;
    float speed = 0, rise = 0;  // cells per second; rise: class 94, the fastest
    float lift = 0;             // classes 87 and 93: upward, cells per second each second
    float spin = 0;             // class 93: radians per second
    bool dark = false;          // class 93: taken off what is behind instead of added
    bool level = false;         // class 93: the picture lies level in the world instead of facing the eye
    bool puffs = false;         // class 87: a flame picture on every point of the ribbon
    bool rests = false;         // class 87: bit 4 of word 0x56, the emitter stays where it started
    bool smoke = false;         // class 87: the ribbon is a strip of smoke of Cbmp 10, else a plain gradient
    float lasts = 0;            // class 87 on a piece of debris or resting: how long its emitter burns
    int trail = 0, trails = 0;  // class 90: the effect so many of the pieces drag along, below 0 all
    // Class 87 as the flame of a weapon: its radius at the start and what that gains per second, and how far the last
    // one has to be away for the next.
    float radius = 0, grow = 0, gap = 0;
    // Class 92 as the shockwave of a weapon: from start (below 0: that many times half the height of whoever makes it)
    // to end, swell cells a second, width beyond it still hurts, it fades within fade seconds.
    float start = 0, end = 0, swell = 0, width = 0, fade = 0;
    std::uint32_t from = 0, to = 0;
    // Of classes 88, 89, 92 and 93: it goes along with what it was made at, else it stays where that was.
    bool follows = false;
    // Class 87 changes from -> to -> last -> black, each over its own time; life is their sum.
    std::uint32_t last = 0;
    float stages[3] = {};
    // Class 89, a disc of light: its middle goes from -> to within stages[0], its rim rim_from -> rim_to within
    // stages[1], radius (as start of class 92, 0 and below from the source) and grow as above, life 0 as long as what
    // it was made at. Flags: 1 the colours swing back and forth, 2 the first wedge is spike + 1 sides wide, 4 a star of
    // thin spikes (their width is the radius >> spike). Class 92, a ring or a ball. Flags: 0x10 a second band, 0x40 a
    // ball, 0x80 its upper half only, 0x200 dashed.
    std::uint32_t rim_from = 0, rim_to = 0;
    int shape = 0, sides = 0, spike = 0;
    // Class 94, a shower of points: they leave at speed to rise cells a second, angle[0] to angle[1] off its axis,
    // start radius from the middle (below 0 anywhere up to that), fall by lift and near drift (upward) by drag of the
    // difference each second. axis: turned about the vertical and tipped (1024 straight up), below 0 any up to that.
    // pull: instead of falling they are drawn to the middle, by so much of the way there each second, each second.
    // jitter adds up to that much to the way and to the place. dots: their size in pixels of 480 lines, below 0 any
    // from 1 up to that. from -> to within fade; shape 1: the sum of the colour runs out, blue first, shape 2: there
    // and back. glows: added to what is behind instead of covering it.
    float drag = 0, drift = 0, pull = 0;
    int axis[2] = {0, 1024};
    float jitter[2] = {};
    int dots = 0;
    bool glows = false;
    int turned = 0;      // class 89: the first corner, class 93: the picture, 4096 a turn, below 0 any up to that
    float accel = 0;     // class 92: cells per second the growth loses each second
    bool ends = false;   // classes 89 and 92: with what it was made at
    bool faces = false;  // class 92: the angles count from the direction of what it was made at
    // Class 88, a beam: jagged lines from a middle to points around it. life 0: as long as what it was made at. fade is
    // the time until a line is black.
    struct Beam {
        int pieces = 0;         // of a line
        float range = 0;        // to the far ends, below 0 that many times half the height of the owner
        float drift = 0;        // the way of the points, below 0 back to the straight line
        float hold = 0;         // seconds after which half of the lines strike anew, 0 in every step
        bool waits = false;     // but only those that are black
        bool pointed = false;   // thin at the far end
        bool ends = false;      // with what it was made at, whatever is left of its life
        bool rooted = false;    // a line starts at a random vertex of the owner
        bool grounded = false;  // and ends on the floor below its start
        bool seeks = false;     // half of the lines strike a player nearby
    } beam;
    // Class 92 as a flat ring: angle[0] turns its plane about the vertical, angle[1] tips it (1024 level, 0 upright),
    // below 0 any up to that (4096 a turn); turn is what they gain per tick, in 256ths.
    int angle[2] = {}, turn[2] = {};
    // Class 90, what flies when something breaks: the faces of its model one by one (count of them, 0 all), or the
    // model in one piece. A face leaves away from where the model stands at speed to speed + spread; every piece gets
    // push on top, towards angle[0] around and angle[1] above the level (4096 a turn), spins about two axes at spin[0]
    // to spin[1] radians a second and falls by fall[0] to fall[1] cells a second each second (below 0 it rises).
    struct Debris {
        float spread = 0, push[2] = {}, spin[2] = {}, fall[2] = {};
        int lands = 0;  // the effect where a piece ends
        bool whole = false;
        bool level = false;  // no upward speed of its own
        bool limbs = false;  // a model with a skeleton comes apart at its joints instead, see sim/limbs.h
        int along = 1;       // the way whoever tore it gives the pieces: 1 with it, -1 against it, 0 without
    } debris;
};

// What one unit of the program is in the speed, spin and gravity of debris (UpdateParticleMotion 0x437e30: velocity
// * 218 / 4096 a tick, in 8192ths of a cell).
constexpr float kDebrisSpeed = 218.0f * 300.0f / (4096.0f * 8192.0f);
constexpr float kDebrisSpin = 300.0f / 256 * 2 * 3.14159265f / 4096;
constexpr float kDebrisFall = kDebrisSpeed * (218.0f * 300 / 65536);

// Which effects an actor with this table shows, per group [0] destroyed, [1] to [3] below 3/4, 1/2 and 1/4 of its hit
// points. Group 0 is for any damage, group n for the kind with the value 1 << n.
constexpr int kDamageGroups = 5;
struct DamageTable {
    int effect[kDamageGroups][4] = {};
    // Of a foot soldier: torn apart at once, or as it starts to fall. With either, half of those group 0 destroys show
    // the effect of falling instead.
    int torn = 0, falls = 0;
    int first = 0;  // hangs on the actor from the start
    bool either = false;
};

// One entry of the sound table: code plays Cwav number wave, at most `most` times at once.
struct SoundEntry {
    int code = 0;
    bool player = false;  // the bank of the player's side
    int wave = 0;
    int most = 1;
};

struct Sprite {
    int width = 0, height = 0;          // used part
    int side = 0;                       // of the square texture, a power of two
    std::vector<std::uint32_t> pixels;  // ARGB, side * side
};

constexpr int kEffectBanks = 2;  // 0 the world's definitions, 1 those the player's and the enemies' weapons use

struct EffectData {
    std::string error;
    std::map<int, EffectDef> defs[kEffectBanks];
    std::map<int, DamageTable> damage;
    std::vector<SoundEntry> sounds;
    std::map<int, std::vector<std::uint8_t>> waves;  // Cwav, RIFF WAV
    std::map<int, Sprite> sprites;                   // by sprite id

    // The first entry of this code, in the given bank if it has one. nullptr for a code nobody has.
    const SoundEntry* sound(int code, bool player) const;
};

// The definition an actor or a tACT of Csfx holds. false for any other class.
bool effect_def(const Actor& actor, int& id, EffectDef& out);
// The entries of one Cshd resource. false when it is damaged.
bool read_sound_table(const std::vector<std::uint8_t>& data, std::vector<SoundEntry>& out);

// From GlblData and then the mission, which wins where both define a number.
EffectData load_effects(const MissionFile& global, const MissionFile& mission);

}  // namespace fcop

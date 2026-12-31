#pragma once
#include "sim/world.h"

// The X1-Alpha as walker and hover, in steps of 8/300 s as the original runs it. The numbers are read from the
// original program; docs/steuerung.md says which parts are the engine's own.
namespace fcop {

enum Button : unsigned {
    kForward = 1,
    kBack = 2,
    kRight = 4,  // turn
    kLeft = 8,
    kJump = 16,  // brakes as hover
    kAction = 32,
    kJinkRight = 64,
    kJinkLeft = 128,
    kTransform = 256,  // action and change target together
    kView = 512,       // next camera
    kGun = 1024,       // the three weapons fire while held (sim/combat.h)
    kHeavy = 2048,
    kSpecial = 4096,
    kTarget = 8192,   // lock on the next target
    kMapKey = 16384,  // opens and closes the map, which pauses the mission
};

constexpr int kStepTicks = 8;         // of 1/300 s
constexpr int kNormal = 1;            // difficulty: 0 hard, 1 normal, 2 easy, as the menu counts
constexpr int kTurn = 4096;           // a full turn of the heading
constexpr float kHoverHeight = 0.5f;  // cells above the ground
// The bounding radius of the walker in the original, 4528 of 8192 position units a cell.
constexpr float kWalkerRadius = 4528 / 8192.0f;
// The sphere around the box the walker and the hover collide with: a station is used within it.
constexpr float kWalkerSphere = 361 / 512.0f, kHoverSphere = 394 / 512.0f;

enum class Form { Walker, Hover };
enum class State { Ground, Air, Windup, Duck, Landing, Dead };

// Health a landing costs as a share of the whole, by the speed downwards in units of the original.
float fall_damage(float impact, int difficulty = kNormal);

// The one sound channel of the walker, kept per player as the original does: the signals of the legs and the hover
// share it. docs/kampf.md says which code is which.
struct WalkerSound {
    std::vector<int> once;  // codes started since the caller cleared it, from the world's table
    int loop = 0;           // code of the sound that goes on, from the player's table, 0 none
    // Of an animation track: 0x20 marks a sound, the low three bits name the state, 7 stands.
    void signal(unsigned marker);
    // 40 idle, 41 moving, 42 braking.
    void hover(int code) { loop = state_ = code; }

private:
    int state_ = 0;
};

struct Player {
    float x = 0, y = 0, z = 0;
    // Speed as the original counts it: 2097152 is one cell per step.
    float vx = 0, vy = 0, vz = 0;
    int heading = 0;  // 0 east, a quarter turn further south
    Form form = Form::Walker;
    State state = State::Ground;
    float transform = 0;           // 0 walker, 1 hover
    float radius = kWalkerRadius;  // of the model in this frame, what the trigger boxes are touched with
    // The model boxes of the legs and of the cockpit in the frame shown, from the player's feet, model space: what a
    // shot meets. The values here are those of the standing walker.
    FrameBound legs{{0, 189 / 512.0f, 16 / 512.0f}, 0, {132 / 512.0f, 189 / 512.0f, 164 / 512.0f}, 211 / 512.0f};
    FrameBound cockpit{{0, 389 / 512.0f, 64 / 512.0f}, 0, {102 / 512.0f, 85 / 512.0f, 198 / 512.0f}, 223 / 512.0f};
    bool transforming = false;
    float health = 1;
    int anim = 0;              // animation track of the legs
    int anim_ticks = 0;        // within it
    int scorched = 0;          // hit points the ground takes in this step
    int stealth = 0;           // ticks of 1/300 s it stays hidden from homing shots
    int shield = 0;            // ticks nothing hurts it
    bool unhurt = false;       // cheat: no damage, no round used up
    bool super_jump = false;   // cheat: every jump a third higher
    int difficulty = kNormal;  // 0 hard, 1 normal, 2 easy, as the menu counts; place() keeps it
    WalkerSound sound;
    std::uint32_t on = 0;  // whose floor it stood on last, 0 the ground's

    // Standing on the highest floor at (x, z).
    void place(float east, float north, int towards, const World& world);
    // The actor it stands on has gone from from to to and turned by turned radians: it goes and turns with it.
    void ride(const Vec3& from, const Vec3& to, float turned);
    // As if it had transformed already.
    void start_as_hover();
    // Whether this body, a shot, overlaps the walker or the hover.
    bool met_by(const World::Body& shot) const;
    // The box actors and the map see: the one of the walls (body) with a height.
    World::Body contact_body() const;
    // The program's actor +0x5c, the middle of the legs' box in the world: actors aim and home there.
    Vec3 model_middle() const { return contact_body().middle; }
    // The middle of that one of its two actors that touches the other: the legs, or the cockpit where only that
    // reaches.
    Vec3 touching_middle(const World::Body& other) const;
    // One step. turn: extra heading change asked for by the mouse or a stick.
    void step(unsigned buttons, const World& world, int turn = 0);
    // In water on hard: it sinks until it dies.
    bool drowning() const { return sunk_ > 0; }
    // The actors it was in at the end of the last step.
    const std::vector<std::uint32_t>& touching() const { return contact_.actors; }

private:
    // The track the legs are asked for in this step.
    int wanted_track(unsigned buttons, int turned) const;
    void move_walker(unsigned buttons, const World& world, unsigned pressed, int turn);
    // Of the walker on the ground: true when the windup of a jump begins.
    bool duck_or_jump(unsigned buttons, unsigned pressed, const World& world);
    // How hard the legs drive in this step, and the start of a jump's flight.
    void push(unsigned buttons, bool run_jump, float& forward, float& right);
    void move_hover(unsigned buttons, int turn);
    void collide(unsigned buttons, const World& world, const std::array<Vec3, 4>& before);
    void animate(unsigned buttons, int turned, const World& world);
    // The signal of the legs' track when it reaches its frame between two tick counts, before below 0: just begun.
    void hear(const Track& track, int before, int now);
    // The buttons the walker's legs act on: a new step only begins when the running one is over.
    unsigned walking(unsigned buttons, int turn);
    // The box it collides with.
    std::array<Vec3, 4> body() const;
    // Turns after a wall or actor touched in the last step and takes the speed into it away.
    void strike();

    World::Contact contact_;  // of the last step
    unsigned held_ = 0;       // the direction and pace the legs are walking
    bool stopping_ = false;   // they finish their step
    int base_ = 0;            // the track asked for, anim follows its chain
    unsigned last_ = 0;
    int timer_ = 0;
    bool leap_ = false, boost_ = false, run_jump_ = false;
    int hover_turn_ = 0, idle_ = 0;
    std::uint8_t surface_ = 0;
    float sunk_ = 0;  // under water, drowning on hard
    Vec3 normal_{0, 1, 0};
};

}  // namespace fcop

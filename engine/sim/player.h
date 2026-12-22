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
constexpr int kTurn = 4096;           // a full turn of the heading
constexpr float kHoverHeight = 0.5f;  // cells above the ground
// The bounding radius of the walker in the original, 4528 of 8192 position units a cell.
constexpr float kWalkerRadius = 4528 / 8192.0f;

enum class Form { Walker, Hover };
enum class State { Ground, Air, Windup, Duck, Landing, Dead };

// Health a landing costs as a share of the whole, by the speed downwards in units of the original.
float fall_damage(float impact);

struct Player {
    float x = 0, y = 0, z = 0;
    // Speed as the original counts it: 2097152 is one cell per step.
    float vx = 0, vy = 0, vz = 0;
    int heading = 0;  // 0 east, a quarter turn further south
    Form form = Form::Walker;
    State state = State::Ground;
    float transform = 0;           // 0 walker, 1 hover
    float radius = kWalkerRadius;  // of the model in this frame, what the trigger boxes are touched with
    bool transforming = false;
    float health = 1;
    int anim = 0;        // animation track of the legs
    int anim_ticks = 0;  // within it

    // Standing on the highest floor at (x, z).
    void place(float east, float north, int towards, const World& world);
    // As if it had transformed already.
    void start_as_hover();
    // One step. turn: extra heading change asked for by the mouse or a stick.
    void step(unsigned buttons, const World& world, int turn = 0);

private:
    void move_walker(unsigned buttons, const World& world, unsigned pressed, int turn);
    void move_hover(unsigned buttons, int turn);
    void collide(unsigned buttons, const World& world, const std::array<Vec3, 4>& before);
    void animate(unsigned buttons, int turned, const World& world);
    // The buttons the walker's legs act on: a new step only begins when the running one is over.
    unsigned walking(unsigned buttons, int turn);
    // The box it collides with.
    std::array<Vec3, 4> body() const;
    // Turns along a wall touched in the last step and takes the speed into it away.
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
    Vec3 normal_{0, 1, 0};
};

}  // namespace fcop

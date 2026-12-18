#include "sim/player.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace fcop {
namespace {

constexpr float kCells = 1.0f / 2097152.0f;  // cells per unit of speed
constexpr float kRadian = 2 * 3.14159265f / kTurn;

// Lengths, in cells (the original: 8192 to a cell).
constexpr float kStepUp = (0xCCC + 0x200) / 8192.0f;  // edges up to here are walked up
constexpr float kStick = 0x333 / 8192.0f;             // the walker stays on ground that drops less than this
constexpr float kHoverStick = 0xCC / 8192.0f;
constexpr float kHead = 0x24C0 / 8192.0f;  // height of the walker
constexpr float kDuckHead = 0.9f, kHoverHead = 0.8f;
constexpr float kRadius = 0.3f, kHoverRadius = 0.4f;  // from the model's box of 0.52 x 0.64 cells

// Speeds and forces, per step.
constexpr float kRun = 0x18000, kWalk = 0xA000, kJink = 0x10000;
constexpr float kGravity = 0x9800, kFallLimit = 0xC0000;
constexpr float kGrip = 0x6000 / 65536.0f, kAirGrip = 0x666 / 65536.0f;
constexpr float kStopped = 0x8000;
constexpr float kJumpUp = 0x78000, kRunJumpUp = 0x64000, kLeapUp = 0x58000;
constexpr float kLeap = 0x40000, kBoost = 0x1CCCC;
constexpr float kLandingSpeed = 0x50000;  // faster than this and the walker has to catch itself
constexpr float kHoverAccel = 0x6666, kHoverSlowAccel = 0x3333, kHoverJink = 0x2000, kHoverSlowJink = 0x1000;
constexpr float kHoverGrip = 0xCCC / 65536.0f, kHoverBrake = 0x2666 / 65536.0f;
constexpr float kHoverLimit = 0x92147;
constexpr float kDiagonal = 0xB5 / 256.0f;

constexpr float kTransformStep = 0x500 / 65536.0f;  // 0xA0 per tick
constexpr int kJumpWindup = 15, kLeapWindup = 8;    // steps, from the animation tracks of the legs
constexpr int kLandingSteps = 17;
constexpr int kBoostAfter = 9;  // steps into a jump

constexpr std::uint8_t kWater = 1, kDeadly = 2;

// Animation tracks of the legs (Cobj 18 of the first mission).
enum Anim {
    kIdle = 0,
    kSlowJinkLeft = 1,
    kSlowJinkRight = 2,
    kDuckAnim = 3,
    kJumpAnim = 4,
    kLandingAnim = 5,
    kSlowForward = 6,
    kSlowBack = 7,
    kRunForward = 8,
    kRunBack = 9,
    kJinkLeftAnim = 10,
    kJinkRightAnim = 11,
    kHoverAnim = 13,
    kTurnLeftAnim = 14,
    kTurnRightAnim = 15,
    kLeapAnim = 17,
    // The original takes 55 when the other foot leads.
    kRunJumpAnim = 54
};

int axis(unsigned buttons, Button plus, Button minus) {
    return ((buttons & plus) != 0) - ((buttons & minus) != 0);
}

}  // namespace

float fall_damage(float impact) {
    if (impact < 0x93334) return 0;
    const float u = (std::min(impact, 3145728.0f) - 0x93333) / 0x2CCCD;
    const float share = u <= 0.5f ? u * 0.6124f : u <= 0.75f ? std::sqrt(u) * u * 0.866f : u * u;
    return share * 0.8f;  // the middle difficulty (1); 0 takes it all, 2 two thirds, 3 nothing
}

void Player::place(float east, float north, int towards, const World& world) {
    *this = {};
    x = east;
    z = north;
    heading = towards & (kTurn - 1);
    World::Floor f;
    if (world.floor(x, z, 1e9f, f)) y = f.height;
}

void Player::step(unsigned buttons, const World& world, int turn) {
    if (state == State::Dead) return;
    const unsigned pressed = buttons & ~last_;
    last_ = buttons;
    const int before = heading;

    if (transforming) {
        transform = std::clamp(transform + (form == Form::Walker ? kTransformStep : -kTransformStep), 0.0f, 1.0f);
        if (transform <= 0 || transform >= 1) {
            transforming = false;
            form = transform >= 1 ? Form::Hover : Form::Walker;
            idle_ = hover_turn_ = 0;
        }
        buttons &= kView;
        turn = 0;
    } else if ((buttons & kTransform) && (state == State::Ground || state == State::Duck) &&
               !(form == Form::Hover && surface_ == kWater)) {
        transforming = true;
        state = State::Ground;
    }

    if (form == Form::Walker)
        move_walker(buttons, world, transforming ? 0 : pressed, turn);
    else
        move_hover(buttons, turn);
    heading &= kTurn - 1;
    collide(buttons, world);
    animate(buttons, ((heading - before + kTurn * 3 / 2) % kTurn) - kTurn / 2);
}

void Player::move_walker(unsigned buttons, const World& world, unsigned pressed, int turn) {
    const bool action = (buttons & kAction) != 0;
    const int ahead = axis(buttons, kForward, kBack), side = axis(buttons, kJinkRight, kJinkLeft);
    const bool grounded = state != State::Air;

    if (state == State::Landing && --timer_ <= 0) state = State::Ground;
    if (state == State::Duck && !(action && (buttons & kJump))) state = State::Ground;

    // Turning, on the ground only; faster runs turn a little slower.
    if (grounded) {
        const int speed = static_cast<int>(std::hypot(vx, vz)) >> 11;
        const int most = 32 - ((speed * 32) >> 9);
        heading += axis(buttons, kRight, kLeft) * most + std::clamp(turn, -most, most);
    }

    const bool run_jump = std::exchange(run_jump_, false) && state == State::Ground;
    if (!run_jump && state == State::Ground && !transforming) {
        if (action && (buttons & kJump)) {
            state = State::Duck;
        } else if (pressed & kJump) {
            if (anim == kRunForward && !action) {  // the run goes on for this step
                run_jump_ = true;
            } else {
                // Onto something higher a cell ahead: straight up and then forward, else a leap forward.
                World::Floor f;
                const float px = x + std::cos(heading * kRadian), pz = z - std::sin(heading * kRadian);
                const float rise = world.floor(px, pz, y + 8, f) ? f.height - y : 0;
                leap_ = rise < 0xAE2 / 8192.0f;
                boost_ = !leap_ && rise <= 0x2333 / 8192.0f;
                state = State::Windup;
                timer_ = leap_ ? kLeapWindup : kJumpWindup;
                return;  // the windup starts with this step
            }
        }
    }

    float forward = 0, right = 0;
    if (run_jump) {
        forward = kRun;
        vy = kRunJumpUp;
        state = State::Air;
        boost_ = false;
        timer_ = 0;
    } else if (state == State::Windup && --timer_ <= 0) {
        if (leap_) forward = kLeap;
        vy = leap_ ? kLeapUp + kGravity : kJumpUp;  // a leap loses nothing to gravity in its first step
        state = State::Air;
        timer_ = 0;
    } else if (state == State::Air) {
        if (++timer_ == kBoostAfter && boost_) forward = kBoost;
    } else if (state == State::Ground && !transforming) {
        forward = static_cast<float>(ahead) * (action ? kWalk : kRun);
        right = static_cast<float>(side) * (action ? kWalk : kJink);
        if (ahead && side) {
            forward *= kDiagonal;
            right = static_cast<float>(side) * (action ? kWalk : kRun) * kDiagonal;
        }
    }
    const float c = std::cos(heading * kRadian), s = std::sin(heading * kRadian);
    float ax = c * forward - s * right;
    float az = -s * forward - c * right;

    float grip = state == State::Air ? kAirGrip : kGrip;
    if (grounded && surface_ >= 3 && surface_ <= 5) {  // slippery, 4 the most
        const int level = surface_ == 4 ? 1 : surface_ == 3 ? 2 : 3;
        ax *= 5 * level / 128.0f;
        az *= 5 * level / 128.0f;
        grip = kGrip * (4 - level) / 32;
    }
    // Downhill on slopes steeper than 0.3 (the horizontal part of the normal).
    const float lean = std::hypot(normal_.x, normal_.z);
    if (grounded && lean > 0.3f) {
        const float force = std::pow(lean - 0.3f, 3.0f) * 40 * kGravity * std::min(normal_.y + 0.15f, 1.0f);
        ax += normal_.x * force;
        az += normal_.z * force;
    }
    vx += ax - vx * grip;
    vz += az - vz * grip;
    if (grounded && ax == 0 && az == 0 && std::hypot(vx, vz) < kStopped) vx = vz = 0;
}

void Player::move_hover(unsigned buttons, int turn) {
    const bool action = (buttons & kAction) != 0;
    const int ahead = axis(buttons, kForward, kBack), side = axis(buttons, kJinkRight, kJinkLeft);
    const int way = axis(buttons, kRight, kLeft);
    if (way == 0 || (way > 0) != (hover_turn_ > 0)) hover_turn_ = 0;
    hover_turn_ = std::clamp(hover_turn_ + 8 * way, -96, 96);
    heading += (hover_turn_ >> 1) + std::clamp(turn, -48, 48);

    float forward = static_cast<float>(ahead) * (action ? kHoverSlowAccel : kHoverAccel);
    float right = static_cast<float>(side) * (action ? kHoverSlowJink : kHoverJink);
    if (ahead && side) {
        forward *= kDiagonal;
        right = static_cast<float>(side) * (action ? kHoverSlowAccel : kHoverAccel) * kDiagonal;
    }
    const float c = std::cos(heading * kRadian), s = std::sin(heading * kRadian);
    float ax = c * forward - s * right;
    float az = -s * forward - c * right;

    // On the ground the drive points along the slope, so it has a part upwards and a crest is left in flight.
    float ay = 0;
    if (state != State::Air) {
        const float into = ax * normal_.x + az * normal_.z;
        ax -= into * normal_.x;
        ay = -into * normal_.y;
        az -= into * normal_.z;
    }

    // After about six seconds without a direction it brakes harder.
    idle_ = (ahead || side) ? 0 : std::min(idle_ + 8, 0x800);
    float grip = kHoverGrip;
    if (idle_ > 0x700) grip += (idle_ - 0x700) * (0x5334 / 256.0f) / 65536.0f;
    if (buttons & kJump) grip = std::max(grip, kHoverBrake);
    const float lean = std::hypot(normal_.x, normal_.z);
    if (state != State::Air && lean > 0.25f) {
        const float force = std::pow(lean - 0.25f, 3.0f) * 32 * kGravity * std::min(normal_.y + 0.15f, 1.0f);
        ax += normal_.x * force;
        az += normal_.z * force;
    }
    vx += ax - vx * grip;
    vz += az - vz * grip;
    if (state != State::Air) vy += ay - vy * grip;
    const float speed = std::hypot(vx, vz);
    if (speed > kHoverLimit) {
        vx *= kHoverLimit / speed;
        vz *= kHoverLimit / speed;
    }
}

void Player::collide(unsigned buttons, const World& world) {
    const bool walker = form == Form::Walker;
    const float ox = x, oy = y, oz = z;
    if (state == State::Air)
        vy = std::max(vy - kGravity, -kFallLimit);
    else if (walker)
        vy = 0;  // the hover keeps climbing as fast as the ground did
    const float edge = world.border() + 0.25f;
    x = std::clamp(x + vx * kCells, edge, world.width() - edge);
    y += vy * kCells;
    z = std::clamp(z + vz * kCells, edge - world.depth(), -edge);

    const float tall = !walker ? kHoverHead : state == State::Duck ? kDuckHead : kHead;
    if (world.push(x, z, y, walker ? kRadius : kHoverRadius, kStepUp, tall, vx, vz)) {
        vx *= 7 / 8.0f;
        vz *= 7 / 8.0f;
    }

    // The head against a floor above.
    World::Floor f;
    if (vy > 0x10 && world.floor(x, z, y + tall, f) && f.height > oy + tall) {
        y = oy;
        vy = 0;
        vx /= 2;
        vz /= 2;
    }

    const float lift = transform * kHoverHeight;
    if (!world.floor(x, z, std::max(oy, y) - lift + kStepUp, f)) {
        state = State::Air;
        return;
    }
    const float ground = f.height + lift;
    const float stick = walker ? kStick : kHoverStick;
    if (walker && state == State::Air && y >= ground && y - ground < stick) {
        y = ground;  // down already, but it lands with the next step
        return;
    }
    // Over a crest the climbing hover leaves the ground.
    if (y < ground || ((vy <= 0 || (!walker && state != State::Air)) && y - ground < stick)) {
        if (state == State::Air) {
            const float impact = -vy;
            vy = std::max(vy, 0.0f);
            state = State::Ground;
            if (impact >= kLandingSpeed) {
                health = std::max(0.0f, health - fall_damage(impact));
                state = State::Landing;
                timer_ = kLandingSteps;
            }
        }
        y = ground;
        surface_ = f.surface;
        normal_ = f.normal;
        if (walker) {
            vy = 0;
        } else {  // the hover runs along the ground: what points into it is lost
            const float into = vx * normal_.x + vy * normal_.y + vz * normal_.z;
            vx -= into * normal_.x;
            vy -= into * normal_.y;
            vz -= into * normal_.z;
        }
    } else if (state != State::Air && walker && (buttons & kAction) &&
               (buttons & (kForward | kBack | kJinkRight | kJinkLeft))) {
        // Slow walking does not step off an edge.
        x = ox;
        y = oy;
        z = oz;
        vx = vz = 0;
        return;
    } else {
        if (state != State::Air) timer_ = 0;
        state = State::Air;
        return;
    }

    if (surface_ == kDeadly) health = 0;
    if (surface_ == kWater && walker && !transforming) transforming = true;
    if (health <= 0) state = State::Dead;
}

void Player::animate(unsigned buttons, int turned) {
    const bool action = (buttons & kAction) != 0;
    const int ahead = axis(buttons, kForward, kBack), side = axis(buttons, kJinkRight, kJinkLeft);
    int next = kIdle;
    if (form == Form::Hover)
        next = kHoverAnim;
    else if (run_jump_)
        next = kRunJumpAnim;
    else if (state == State::Windup)
        next = leap_ ? kLeapAnim : kJumpAnim;
    else if (state == State::Air)
        next = anim;  // a jump plays its own tracks on, a fall the ones it had
    else if (state == State::Duck)
        next = kDuckAnim;
    else if (state == State::Landing)
        next = kLandingAnim;
    else if (ahead > 0)
        next = action ? kSlowForward : kRunForward;
    else if (ahead < 0)
        next = action ? kSlowBack : kRunBack;
    else if (side > 0)
        next = action ? kSlowJinkRight : kJinkRightAnim;
    else if (side < 0)
        next = action ? kSlowJinkLeft : kJinkLeftAnim;
    else if (turned)
        next = turned > 0 ? kTurnRightAnim : kTurnLeftAnim;
    if (next != anim) {
        anim = next;
        anim_ticks = 0;
        return;
    }
    // The original counts by the speed, with a floor per movement; jumps, ducking and landing have a fixed pace.
    const int speed = static_cast<int>(std::sqrt(vx * vx + vy * vy + vz * vz)) >> 8;
    if (state == State::Windup || state == State::Duck || state == State::Landing || anim == kJumpAnim ||
        anim == kLeapAnim)
        anim_ticks += 160;
    else if (anim == kRunJumpAnim && state == State::Air)
        anim_ticks += std::max(speed, 0x300);
    else
        anim_ticks += std::max(speed, anim >= kSlowForward && anim <= kRunBack ? 256 : 30);
}

}  // namespace fcop

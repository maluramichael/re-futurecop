#include "sim/player.h"
#include "core/sim_math.h"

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
// The box it collides with, read from the running original (512 to a cell): half the width, ahead, behind and the
// height over the feet at which walls count. It grows along the transform.
// Actors see it with the height of its box and half of it, and look first at a radius and a half height.
struct Body {
    float side, front, back, up, middle, half, ground, tall;
};
constexpr Body kWalkerBody{132 / 512.0f, 180 / 512.0f, 148 / 512.0f, 174 / 512.0f,
                           319 / 512.0f, 269 / 512.0f, 210 / 512.0f, 294 / 512.0f};
constexpr Body kHoverBody{165 / 512.0f, 345 / 512.0f, 335 / 512.0f, 20 / 512.0f,
                          115 / 512.0f, 115 / 512.0f, 377 / 512.0f, 115 / 512.0f};
constexpr float kBounce = 0x24000;  // thrown back off a wall, per axis
constexpr int kWallTurn = 8;        // of 4096 per step along a touched wall

// Speeds and forces, per step.
constexpr float kRun = 0x18000, kWalk = 0xA000, kJink = 0x10000;
constexpr float kGravity = 0x9800, kFallLimit = 0xC0000;
constexpr float kGrip = 0x6000 / 65536.0f, kAirGrip = 0x666 / 65536.0f;
constexpr float kStopped = 0x8000;
constexpr float kJumpUp = 0x78000, kRunJumpUp = 0x64000, kLeapUp = 0x58000;
constexpr float kLeap = 0x40000, kBoost = 0x1CCCC;
// What the super jump cheat adds to the three jumps (program MoveWalker 0x444100).
constexpr float kSuperJumpUp = 0x28000, kSuperRunJumpUp = 0x21555, kSuperLeapUp = 0x1d555;
constexpr float kLandingSpeed = 0x50000;  // faster than this and the walker has to catch itself
constexpr float kHoverAccel = 0x6666, kHoverSlowAccel = 0x3333, kHoverJink = 0x2000, kHoverSlowJink = 0x1000;
constexpr float kHoverGrip = 0xCCC / 65536.0f, kHoverBrake = 0x2666 / 65536.0f;
constexpr float kHoverWallGrip = 0x6000 / 65536.0f;
constexpr float kHoverLimit = 0x92147;
constexpr float kDiagonal = 0xB5 / 256.0f;

constexpr float kTransformStep = 0x500 / 65536.0f;  // 0xA0 per tick
constexpr int kJumpWindup = 15, kLeapWindup = 8;    // steps, from the animation tracks of the legs
constexpr int kLandingSteps = 17;
constexpr int kBoostAfter = 9;  // steps into a jump

constexpr std::uint8_t kWater = 1, kDeadly = 2;
constexpr float kSink = 0xC0 / 8192.0f, kDrowned = 0x3800 / 8192.0f;  // of the drowning walker
// Conveyors (program: 0x443a50), surfaces 0x20 to 0x2F: units a step, east and south.
constexpr int kBelt = 0x20;
constexpr int kBelts[16][2] = {{0x200, 0},  {0x400, 0},  {-0x200, 0}, {-0x400, 0}, {0, 0x200}, {0, 0x400},
                               {0, -0x200}, {0, -0x400}, {0x92, 0},   {-0x92, 0},  {0, 0x92},  {0, -0x92},
                               {0x124, 0},  {-0x124, 0}, {0, 0x124},  {0, -0x124}};
// Ground from here to 15 burns whoever stands on it: hit points a step for walker and hover, below 0 all of them.
constexpr std::uint8_t kHot = 6;
constexpr int kBurns[2][10] = {{16, 32, 16, 32, -1, -1, 8, 16, 1, 1}, {16, 32, 8, 16, 8, 16, 0, 0, 1, 1}};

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

constexpr unsigned kAlong = kForward | kBack, kAside = kJinkRight | kJinkLeft;

// The heading that follows the wall plane nearest, not the short way round: the original's tables.
int along_wall(int plane, int heading) {
    switch (plane) {
        case 1:
            return heading < 0x400 ? 0 : heading < 0xC01 ? 0x800 : 0x1000;
        case 2:
            return heading > 0x7FF ? 0xC00 : 0x400;
        case 3:
            return heading <= 0x1FF ? -1 : heading <= 0xA00 ? 0x600 : 0xE00;
        default:
            return heading < 0x600 ? 0x200 : heading < 0xE01 ? 0xA00 : 0x1000;
    }
}

}  // namespace

float fall_damage(float impact, int difficulty) {
    if (impact < 0x93334) return 0;
    const float u = (std::min(impact, 3145728.0f) - 0x93333) / 0x2CCCD;
    const float share = u <= 0.5f ? u * 0.6124f : u <= 0.75f ? std::sqrt(u) * u * 0.866f : u * u;
    return share / (1 + 0.25f * difficulty);  // program: all on hard, 4/5 on normal, 2/3 on easy
}

void Player::place(float east, float north, int towards, const World& world) {
    const int kept = difficulty;
    *this = {};
    difficulty = kept;
    x = east;
    z = north;
    heading = towards & (kTurn - 1);
    World::Floor f;
    if (world.floor(x, z, 1e9f, f)) {
        y = f.height;
        on = f.actor;
    }
}

// As the program carries the walker on its reference actor: by the actor's way, and around it by its turn.
void Player::ride(const Vec3& from, const Vec3& to, float turned) {
    const float s = sim_math::sin(turned), c = sim_math::cos(turned), dx = x - from.x, dz = z - from.z;
    x = to.x + c * dx + s * dz;
    z = to.z - s * dx + c * dz;
    heading += static_cast<int>(std::lround(turned * kTurn / 6.2831853f));
}

void Player::start_as_hover() {
    form = Form::Hover;
    transform = 1;
    y += kHoverHeight;
}

void WalkerSound::signal(unsigned marker) {
    if (!(marker & 0x20)) return;
    const int state = static_cast<int>(marker & 7);
    if (loop) {
        if (state == state_) {
            once.push_back(56 + state);  // a footstep on the running loop
        } else {
            once.push_back(50 + state_);
            loop = 0;
        }
    }
    if (state == 7 || loop) return;
    state_ = state;
    if (state == 6)
        once.push_back(61);
    else
        loop = 34 + state;
}

void Player::hear(const Track& track, int before, int now) {
    if (!track.signal || form != Form::Walker || transforming) return;
    const int at = std::abs(track.signal_frame - track.from), time = static_cast<int>(track.frame_time);
    if (!track.mode || !time) {
        if (!at) sound.signal(track.signal);
    } else if (at <= std::abs(track.to - track.from) && (before < 0 || before / time < at) && at <= now / time) {
        sound.signal(track.signal);
    }
}

void Player::step(unsigned buttons, const World& world, int turn) {
    scorched = 0;
    stealth = std::max(0, stealth - kStepTicks);
    shield = std::max(0, shield - kStepTicks);
    if (state == State::Dead) return;
    const unsigned pressed = buttons & ~last_;
    last_ = buttons;
    const int before = heading;
    y += sunk_;  // the ground is looked for from the surface
    const std::array<Vec3, 4> box = body();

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

    if (form == Form::Walker) {
        buttons = walking(buttons, turn);
        move_walker(buttons, world, transforming ? 0 : pressed, turn);
    } else {
        held_ = 0;
        stopping_ = false;
        move_hover(buttons, turn);
    }
    // The hover's own sound runs from the start of the transform to it until the walker stands again. Which button
    // makes the third sound is assumed to be the brake.
    constexpr unsigned kSteering = kForward | kBack | kRight | kLeft | kJinkRight | kJinkLeft;
    if (form == Form::Hover || transforming)
        sound.hover(buttons & kJump ? 42 : (buttons & kSteering) || turn ? 41 : 40);
    else if (sound.loop >= 40)
        sound.hover(0);
    heading &= kTurn - 1;
    // As recorded: actors are tested with the box where it is now, but with the middle from before the move.
    const Vec3 middle_before = contact_body().middle;
    collide(buttons, world, box);
    World::Body seen = contact_body();
    seen.middle = middle_before;
    world.push(seen, contact_);
    animate(buttons, ((heading - before + kTurn * 3 / 2) % kTurn) - kTurn / 2, world);
}

unsigned Player::walking(unsigned buttons, int turn) {
    if (state != State::Ground || transforming) {
        held_ = 0;
        stopping_ = false;
        return buttons;
    }
    unsigned wanted = buttons & kAlong;
    if (axis(buttons, kForward, kBack) == 0) wanted = axis(buttons, kJinkRight, kJinkLeft) ? buttons & kAside : 0;
    if (wanted) wanted |= buttons & kAction;
    const bool turning = axis(buttons, kRight, kLeft) != 0 || turn != 0;
    if ((!wanted && !turning) || (contact_.any() && wanted != held_)) {  // at once
        held_ = 0;
        stopping_ = false;
    } else if (wanted != held_ && base_ != kIdle) {
        stopping_ = true;
    }
    if (!stopping_) {
        held_ = wanted;
        return buttons;
    }
    unsigned out = buttons & ~(kAlong | kAction);
    if (!(held_ & kAlong)) out &= ~kAside;  // a jink next to forward or back still adds to it
    return out | held_;
}

std::array<Vec3, 4> Player::body() const {
    const auto at = [this](float walker, float hover) { return walker + (hover - walker) * transform; };
    const float side = at(kWalkerBody.side, kHoverBody.side), front = at(kWalkerBody.front, kHoverBody.front),
                back = at(kWalkerBody.back, kHoverBody.back), up = y + at(kWalkerBody.up, kHoverBody.up);
    const float c = sim_math::cos(heading * kRadian), s = sim_math::sin(heading * kRadian);
    const auto corner = [&](float ahead, float right) {
        return Vec3{x + c * ahead - s * right, up, z - s * ahead - c * right};
    };
    return {corner(front, -side), corner(front, side), corner(-back, side), corner(-back, -side)};
}

World::Body Player::contact_body() const {
    const auto at = [this](float walker, float hover) { return walker + (hover - walker) * transform; };
    const float front = at(kWalkerBody.front, kHoverBody.front), back = at(kWalkerBody.back, kHoverBody.back);
    World::Body b;
    b.place = stand({x, y, z},
                    (static_cast<float>(heading) + static_cast<float>(kTurn) / 4) * kRadian);  // as models are turned
    b.middle = apply(b.place, legs.centre);
    b.centre = {0, at(kWalkerBody.middle, kHoverBody.middle), (front - back) / 2};
    b.half = {at(kWalkerBody.side, kHoverBody.side), at(kWalkerBody.half, kHoverBody.half), (front + back) / 2};
    b.ground = at(kWalkerBody.ground, kHoverBody.ground);
    b.tall = at(kWalkerBody.tall, kHoverBody.tall);
    return b;
}

// Program: the shot is tested against the model box of the walker's actor, the legs (TestActorPair 0x450190), and of
// the cockpit, an actor of its own that hands its hits on (WalkerTurretHandler 0x4479f0), not against the box of
// UpdateWalkerBodyBox that walls and actors meet. The cockpit's lean is left out.
bool Player::met_by(const World::Body& shot) const {
    const Transform place = contact_body().place;
    return World::meets(legs, place, shot) || World::meets(cockpit, place, shot);
}

Vec3 Player::touching_middle(const World::Body& other) const {
    const Transform place = contact_body().place;
    return apply(place, (World::meets(legs, place, other) ? legs : cockpit).centre);
}

void Player::strike() {
    if (!contact_.any()) return;
    // Along a wall; an actor alone turns towards heading 0, as the original does.
    const int now = heading & (kTurn - 1), goal = contact_.plane ? along_wall(contact_.plane, now) : 0;
    heading += std::clamp(goal - now, -kWallTurn, kWallTurn);
    // Walls push twice as hard while an actor is touched.
    const float wall = contact_.actors.empty() ? kBounce : 2 * kBounce;
    float px = contact_.x * wall + contact_.px, pz = contact_.z * wall + contact_.pz;
    if (px == 0 && pz == 0) return;
    // Half in the air, and half for the hover or on slippery ground.
    if (state == State::Air) {
        px /= 2;
        pz /= 2;
    }
    if (form == Form::Hover || (surface_ >= 3 && surface_ <= 5)) {
        px /= 2;
        pz /= 2;
    }
    const float length = sim_math::hypot(px, pz);
    const float nx = px / length, nz = pz / length, into = vx * nx + vz * nz;
    vx = (vx - into * nx) * 7 / 8 + px;
    vz = (vz - into * nz) * 7 / 8 + pz;
    vy = vy * 7 / 8;
    if (vy > 0x100) vy = 0;
}

void Player::move_walker(unsigned buttons, const World& world, unsigned pressed, int turn) {
    const bool action = (buttons & kAction) != 0;
    const bool grounded = state != State::Air;

    if (state == State::Landing && --timer_ <= 0) state = State::Ground;
    if (state == State::Duck && !(action && (buttons & kJump))) state = State::Ground;

    // Turning, on the ground only; faster runs turn a little slower.
    if (grounded) {
        const int speed = static_cast<int>(sim_math::hypot(vx, vz)) >> 11;
        const int most = 32 - ((speed * 32) >> 9);
        heading += axis(buttons, kRight, kLeft) * most + std::clamp(turn, -most, most);
    }
    const float ux = vx, uz = vz;  // the grip works on the speed before a wall strikes back
    strike();

    const bool run_jump = std::exchange(run_jump_, false) && state == State::Ground;
    if (!run_jump && state == State::Ground && !transforming && duck_or_jump(buttons, pressed, world)) {
        vx = ux;
        vz = uz;
        return;  // the windup starts with this step
    }

    float forward = 0, right = 0;
    push(buttons, run_jump, forward, right);
    const float c = sim_math::cos(heading * kRadian), s = sim_math::sin(heading * kRadian);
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
    const float lean = sim_math::hypot(normal_.x, normal_.z);
    if (grounded && lean > 0.3f) {
        const float force = sim_math::pow(lean - 0.3f, 3.0f) * 40 * kGravity * std::min(normal_.y + 0.15f, 1.0f);
        ax += normal_.x * force;
        az += normal_.z * force;
    }
    vx += ax - ux * grip;
    vz += az - uz * grip;
    if (grounded && !contact_.any() && ax == 0 && az == 0 && sim_math::hypot(vx, vz) < kStopped) vx = vz = 0;
}

bool Player::duck_or_jump(unsigned buttons, unsigned pressed, const World& world) {
    const bool action = (buttons & kAction) != 0;
    if (action && (buttons & kJump)) {
        state = State::Duck;
        return false;
    }
    if (!(pressed & kJump)) return false;
    if (base_ == kRunForward && !stopping_ && !action) {  // the run goes on for this step
        run_jump_ = true;
        return false;
    }
    // Onto something higher a cell ahead: straight up and then forward, else a leap forward.
    World::Floor f;
    const float px = x + sim_math::cos(heading * kRadian), pz = z - sim_math::sin(heading * kRadian);
    const float rise = world.floor(px, pz, y + 8, f) ? f.height - y : 0;
    leap_ = rise < 0xAE2 / 8192.0f;
    boost_ = !leap_ && rise <= 0x2333 / 8192.0f;
    state = State::Windup;
    timer_ = leap_ ? kLeapWindup : kJumpWindup;
    return true;
}

void Player::push(unsigned buttons, bool run_jump, float& forward, float& right) {
    const bool action = (buttons & kAction) != 0;
    const int ahead = axis(buttons, kForward, kBack), side = axis(buttons, kJinkRight, kJinkLeft);
    if (run_jump) {
        forward = kRun;
        vy = kRunJumpUp + (super_jump ? kSuperRunJumpUp : 0);
        state = State::Air;
        boost_ = false;
        timer_ = 0;
    } else if (state == State::Windup && --timer_ <= 0) {
        if (leap_) forward = kLeap;
        vy = leap_ ? kLeapUp + kGravity : kJumpUp;  // a leap loses nothing to gravity in its first step
        if (super_jump) vy += leap_ ? kSuperLeapUp : kSuperJumpUp;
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
}

void Player::move_hover(unsigned buttons, int turn) {
    const bool action = (buttons & kAction) != 0;
    const int ahead = axis(buttons, kForward, kBack), side = axis(buttons, kJinkRight, kJinkLeft);
    const int way = axis(buttons, kRight, kLeft);
    if (way == 0 || (way > 0) != (hover_turn_ > 0)) hover_turn_ = 0;
    hover_turn_ = std::clamp(hover_turn_ + 8 * way, -96, 96);
    heading += (hover_turn_ >> 1) + std::clamp(turn, -48, 48);
    const float ux = vx, uy = vy, uz = vz;
    strike();

    float forward = static_cast<float>(ahead) * (action ? kHoverSlowAccel : kHoverAccel);
    float right = static_cast<float>(side) * (action ? kHoverSlowJink : kHoverJink);
    if (ahead && side) {
        forward *= kDiagonal;
        right = static_cast<float>(side) * (action ? kHoverSlowAccel : kHoverAccel) * kDiagonal;
    }
    const float c = sim_math::cos(heading * kRadian), s = sim_math::sin(heading * kRadian);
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
    if (contact_.any()) grip = kHoverWallGrip;
    const float lean = sim_math::hypot(normal_.x, normal_.z);
    if (state != State::Air && lean > 0.25f) {
        const float force = sim_math::pow(lean - 0.25f, 3.0f) * 32 * kGravity * std::min(normal_.y + 0.15f, 1.0f);
        ax += normal_.x * force;
        az += normal_.z * force;
    }
    vx += ax - ux * grip;
    vz += az - uz * grip;
    if (state != State::Air) vy += ay - uy * grip;
    const float speed = sim_math::hypot(vx, vz);
    if (speed > kHoverLimit) {
        vx *= kHoverLimit / speed;
        vz *= kHoverLimit / speed;
    }
}

void Player::collide(unsigned buttons, const World& world, const std::array<Vec3, 4>& before) {
    const bool walker = form == Form::Walker;
    const float ox = x, oy = y, oz = z;
    const float sunk = std::exchange(sunk_, 0.0f);
    if (state == State::Air)
        vy = std::max(vy - kGravity, -kFallLimit);
    else if (walker)
        vy = 0;  // the hover keeps climbing as fast as the ground did
    const float edge = world.border() + 0.25f;
    // The original adds the speed without its last 8 bits, rounded down on its axes (east, south): a wall is hit
    // on the same step only this way.
    const auto moved = [](float speed) { return std::floor(speed / 256) * 256 * kCells; };
    // A belt carries who stands on it, walls and all.
    const bool carried = state != State::Air && surface_ >= kBelt && surface_ < kBelt + 16;
    const float belt_east = carried ? kBelts[surface_ - kBelt][0] / 8192.0f : 0;
    const float belt_south = carried ? kBelts[surface_ - kBelt][1] / 8192.0f : 0;
    x = std::clamp(x + moved(vx) + belt_east, edge, world.width() - edge);
    y += vy * kCells;
    z = std::clamp(z - moved(-vz) - belt_south, edge - world.depth(), -edge);

    // The place is not corrected: the next step throws the body back.
    contact_ = world.strike(before, body());

    const float tall = !walker ? kHoverHead : state == State::Duck ? kDuckHead : kHead;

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
        // Inside a hillside there is nothing to stand on. A jump that ends just below an edge can get there, its middle
        // is past the wall before the wall counts: it falls down in front of it.
        // vermutet: the original's way out of this is not known.
        x = ox;
        z = oz;
        vx = vz = 0;
        state = State::Air;
        if (!world.floor(x, z, std::max(oy, y) - lift + kStepUp, f) || y > f.height + lift) return;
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
                if (!shield && !unhurt) health = std::max(0.0f, health - fall_damage(impact, difficulty));
                // Only the walker gathers itself: the original writes the hover's state anew every step (0x442644).
                if (walker) {
                    state = State::Landing;
                    timer_ = kLandingSteps;
                }
            }
        }
        y = ground;
        surface_ = f.surface & 0x3F;  // the two bits above say how it is built
        on = f.actor;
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
    if (surface_ >= kHot && surface_ < kHot + 10) {
        // 14 hurts the first player only, 15 the second one.
        const int points = kBurns[walker ? 0 : 1][surface_ - kHot];
        if (points < 0) health = 0;
        if (points > 0 && surface_ != 15) scorched = points;
    }
    // Program: on hard the walker drowns, else it turns into the hover. It sinks 0xC0 a step, can still walk out and
    // is gone 0x3800 below the surface.
    if (surface_ == kWater && walker) {
        if (difficulty == 0 && !unhurt) {
            sunk_ = sunk + kSink;
            y -= sunk_;
            if (sunk_ > kDrowned) health = 0;
        } else if (!transforming) {
            transforming = true;
        }
    }
    if (health <= 0) state = State::Dead;
}

void Player::animate(unsigned buttons, int turned, const World& world) {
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
        next = base_;  // a jump plays its own tracks on, a fall the ones it had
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
    // anim is the track playing, base_ the one asked for: tracks follow each other in chains (a run is four).
    const bool finishing = stopping_ && state == State::Ground && !run_jump_ && (held_ || turned);
    if (!finishing) stopping_ = false;
    int before = anim_ticks;
    if (next != base_ && !finishing) {
        anim = base_ = next;
        anim_ticks = 0;  // and counts in this step already
        before = -1;
    }
    // The original counts by the speed, with a floor per movement; jumps, ducking and landing have a fixed pace.
    const int speed = static_cast<int>(std::sqrt(vx * vx + vy * vy + vz * vz)) >> 8;
    if (state == State::Windup || state == State::Duck || state == State::Landing || base_ == kJumpAnim ||
        base_ == kLeapAnim)
        anim_ticks += 160;
    else if (base_ == kRunJumpAnim && state == State::Air)
        anim_ticks += std::max(speed, 0x300);
    else
        anim_ticks += std::max(speed, base_ >= kSlowForward && base_ <= kRunBack ? 256 : 30);
    while (static_cast<std::size_t>(anim) < world.legs.size()) {
        const Track& t = world.legs[static_cast<std::size_t>(anim)];
        const int length = (std::abs(t.to - t.from) + 1) * static_cast<int>(t.frame_time);
        hear(t, before, anim_ticks);
        if (!t.mode || t.end || length <= 0 || anim_ticks <= length) return;
        const int after = finishing ? t.on_stop : t.next;
        if (!after) break;  // the legs stand again, or the last picture stays
        anim_ticks -= length;
        anim = after;
        before = -1;
    }
    if (!finishing) return;
    if (form == Form::Walker && !transforming) sound.signal(0x27);  // the step is over
    anim = base_ = kIdle;
    anim_ticks = 0;
    held_ = 0;
    stopping_ = false;
}

}  // namespace fcop

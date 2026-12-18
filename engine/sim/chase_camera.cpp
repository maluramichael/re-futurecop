#include "sim/chase_camera.h"

#include <algorithm>
#include <cmath>

namespace fcop {
namespace {

constexpr float kRadian = 2 * 3.14159265f / kTurn;
constexpr float kNorth = -1024;  // as a heading
constexpr int kHidden = 15;      // steps out of sight before the view rises (0x78 ticks)

struct Preset {
    float pitch, height, ahead;
};

// From the lowest view up: the one asked for and the two it climbs to when the ground hides the player.
constexpr Preset kBehind[] = {{330, 2, 0}, {530, 0, 1}, {930, 2, 1}};
constexpr Preset kSky[] = {{430, 2.5f, 0}, {930, 2, 1}, {930, 2, 1}};

// Height of the camera for a pitch, in cells.
float rise(float pitch) {
    const float k = (330 - pitch) / 600 + 1;
    return std::max((1 - k * k) * 131072 + 0xD800, 36864.0f) / 8192;
}

float toward(float now, float target, float most) {
    // 31/32 per tick, and no faster than most per step.
    const float eased = (target - now) * (1 - std::pow(31 / 32.0f, static_cast<float>(kStepTicks)));
    return now + std::clamp(eased, -most, most);
}

}  // namespace

const char* view_name(View view) {
    static constexpr const char* kNames[] = {"standard", "near", "north", "north near", "sky"};
    return kNames[static_cast<int>(view)];
}

ChaseCamera::Aim ChaseCamera::aim(const Player& player, int level) const {
    const bool north = view == View::North || view == View::NorthNear;
    const Preset& p = (view == View::Sky ? kSky : kBehind)[level];
    return {north ? kNorth : static_cast<float>(player.heading), p.pitch, p.height, p.ahead};
}

// Behind the point looked at, as far as the pitch asks for at the camera's height.
Vec3 ChaseCamera::eye(const Player& player, const Aim& a) const {
    const float scale = (256 - zoom_ / 2) / 256;
    const float h = player.heading * kRadian, y = a.yaw * kRadian, p = a.pitch * kRadian;
    const Vec3 target{player.x + std::cos(h) * a.ahead * scale, a.height * scale + height_,
                      player.z - std::sin(h) * a.ahead * scale};
    const float up = rise(a.pitch) + height_ / 2;
    const float back = std::abs(std::cos(p) / std::sin(p) * (up - target.y));
    // The near views move on along the line of sight, up to 4 cells.
    const float in = zoom_ / 64;
    return {target.x - std::cos(y) * (back - in * std::cos(p)), up - in * std::sin(p),
            target.z + std::sin(y) * (back - in * std::cos(p))};
}

void ChaseCamera::reset(const Player& player, const World& world) {
    zoom_ = view == View::Near || view == View::NorthNear ? 256.0f : 0;
    height_ = player.y;
    level_ = blocked_ = 0;
    now_ = aim(player, 0);
    at_ = eye(player, now_);
    // Starting out of sight starts high.
    const Vec3 body{player.x, player.y + 1, player.z};
    while (level_ < 2 && world.hidden(body, at_)) {
        now_ = aim(player, ++level_);
        at_ = eye(player, now_);
    }
}

void ChaseCamera::step(const Player& player, const World& world, unsigned buttons) {
    if (buttons & ~last_ & kView) view = static_cast<View>((static_cast<int>(view) + 1) % kViews);
    last_ = buttons;
    const bool near = view == View::Near || view == View::NorthNear;
    zoom_ = std::clamp(zoom_ + (near ? kStepTicks : -kStepTicks), 0.0f, 256.0f);
    // vermutet: the original follows the height with a spring.
    height_ += (player.y - height_) / 8;

    // The lowest view that sees the player, after a short wait.
    const Vec3 body{player.x, player.y + 1, player.z};
    int want = 0;
    while (want < 2 && world.hidden(body, eye(player, aim(player, want)))) ++want;
    blocked_ = want == level_ ? 0 : blocked_ + 1;
    if (blocked_ > kHidden) {
        level_ = want;
        blocked_ = 0;
    }

    const Aim target = aim(player, level_);
    const float turn = std::remainder(target.yaw - now_.yaw, static_cast<float>(kTurn));
    now_.yaw = toward(now_.yaw, now_.yaw + turn, 4 * kStepTicks);
    now_.pitch = toward(now_.pitch, target.pitch, 2 * kStepTicks);
    now_.height = toward(now_.height, target.height, 5 / 64.0f);
    now_.ahead = toward(now_.ahead, target.ahead, 5 / 64.0f);
    at_ = eye(player, now_);
}

Camera ChaseCamera::camera() const {
    return {at_.x, at_.y, at_.z, 90 + now_.yaw * 360 / kTurn, -now_.pitch * 360 / kTurn};
}

}  // namespace fcop

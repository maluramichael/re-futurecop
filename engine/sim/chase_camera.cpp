#include "sim/chase_camera.h"
#include "core/sim_math.h"

#include <algorithm>
#include <cmath>

namespace fcop {
namespace {

constexpr float kRadian = 2 * 3.14159265f / kTurn;
constexpr float kNorth = -1024;                  // as a heading
constexpr int kHidden = 15;                      // steps out of sight before the view rises (0x78 ticks)
constexpr float kHoverLower = 0x1500 / 8192.0f;  // the point looked at sinks by this as hover
// The original projects with a focal length of 1024 pixels on its 480 lines, the same in every view.
constexpr float kFieldOfView = 26.381f;  // vertical

struct Preset {
    float pitch, height, ahead;
};

// From the lowest view up: the one asked for and the two it climbs to when the ground hides the player.
constexpr Preset kBehind[] = {{330, 2, 0}, {530, 0, 1}, {930, 2, 1}};
constexpr Preset kSky[] = {{430, 2.5f, 0}, {930, 2, 1}, {930, 2, 1}};
// Flat over the shoulder. It does not rise when the ground hides the player.
constexpr Preset kZone = {255, 2.75f, 0};
constexpr float kZoneZoom = 300, kNearZoom = 256;

// The places the camera cuts to: yaw from the heading, pitch down, height. Eight of the transform, then the one
// of a supply station.
struct Shot {
    int yaw;
    float pitch, height;
};
constexpr int kFirstShot = 9, kStationShot = 17;
constexpr Shot kShots[] = {{1536, 512, 5.5f}, {2560, 512, 5.5f}, {3584, 512, 5.5f}, {512, 512, 5.5f}, {512, 768, 4.5f},
                           {1536, 768, 4.5f}, {2560, 768, 4.5f}, {-512, 768, 4.5f}, {0, 512, 5.5f}};

// Height of the camera for a pitch, in cells.
float rise(float pitch) {
    const float k = (330 - pitch) / 600 + 1;
    return std::max((1 - k * k) * 131072 + 0xD800, 36864.0f) / 8192;
}

// Yaw and pitch ease in whole units: 31/32 of the way is left, four times a step. When the rounding holds it
// in place it creeps by 4 units.
float ease(float now, float target, float most) {
    constexpr int kRounds = kStepTicks / 2;
    const float goal = std::remainder(target, static_cast<float>(kTurn));
    const float from = goal - std::remainder(goal - now, static_cast<float>(kTurn));
    float next = from;
    for (int i = 0; i < kRounds; ++i) next = std::trunc((next * 31 + goal) / 32);
    if (next == from) next += std::clamp(goal - from, -float{kRounds}, float{kRounds});
    return now + std::clamp(next - from, -most, most);
}

}  // namespace

const char* view_name(View view) {
    static constexpr const char* kNames[] = {"standard", "near", "north", "north near", "sky", "zone", "zone north"};
    return kNames[static_cast<int>(view)];
}

ChaseCamera::Aim ChaseCamera::aim(const Player& player, int level) const {
    const Preset& p = zone() ? kZone : (view == View::Sky ? kSky : kBehind)[level];
    return {north() ? kNorth : static_cast<float>(player.heading), p.pitch, p.height, p.ahead};
}

// Behind the point looked at, as far as the pitch asks for at the camera's height.
Vec3 ChaseCamera::eye(const Player& player, const Aim& a) const {
    const float scale = (256 - zoom_ / 2) / 256;
    const float h = (north() ? kNorth : player.heading) * kRadian, y = a.yaw * kRadian, p = a.pitch * kRadian;
    const Vec3 target{player.x + sim_math::cos(h) * a.ahead * scale,
                      a.height * scale + height_ - player.transform * kHoverLower,
                      player.z - sim_math::sin(h) * a.ahead * scale};
    const float up = rise(a.pitch) + height_ / 2;
    const float back = std::abs(sim_math::cos(p) / sim_math::sin(p) * (up - target.y));
    // The near views move on along the line of sight, up to 4 cells.
    const float in = zoom_ / 64;
    return {target.x - sim_math::cos(y) * (back - in * sim_math::cos(p)), up - in * sim_math::sin(p),
            target.z + sim_math::sin(y) * (back - in * sim_math::cos(p))};
}

Vec3 ChaseCamera::centre(const Player& player) const {
    const float h = player.heading * kRadian;
    return {player.x + sim_math::cos(h) * centre_ahead, player.y + centre_up,
            player.z - sim_math::sin(h) * centre_ahead};
}

// Placed from the middle of the model, and straight from its height instead of the followed one.
Vec3 ChaseCamera::shot_eye(const Player& player, int number) const {
    const Shot& s = kShots[number - kFirstShot];
    const Vec3 c = centre(player);
    const float y = (player.heading + s.yaw) * kRadian, p = s.pitch * kRadian;
    const float up = s.height + c.y / 2;
    const float back = std::abs(sim_math::cos(p) / sim_math::sin(p) * (up - (c.y - player.transform * kHoverLower)));
    return {c.x - sim_math::cos(y) * back, up, c.z + sim_math::sin(y) * back};
}

void ChaseCamera::select(int number) {
    if (number < 0 || number >= kViews) return;
    view = static_cast<View>(number);
    level_ = blocked_ = 0;
}

void ChaseCamera::reset(const Player& player, const World& world) {
    zoom_ = zone() ? kZoneZoom : moves_in() ? kNearZoom : 0;
    shot = 0;
    height_ = player.y;
    rising_ = 0;
    level_ = blocked_ = 0;
    now_ = aim(player, 0);
    at_ = eye(player, now_);
    // Starting out of sight starts high.
    const Vec3 body = centre(player);
    while (!zone() && level_ < 2 && world.hidden(body, at_)) {
        now_ = aim(player, ++level_);
        at_ = eye(player, now_);
    }
}

// A spring that pulls with the cube of the distance and is not damped. Below 1/32 cell per step it does not move,
// so small differences in height stay.
void ChaseCamera::follow_height(float y) {
    const float away = y - height_;
    if (away == 0) {
        rising_ = 0;
        return;
    }
    const float pull = away * away * away / 512;
    if (pull * rising_ < 0) rising_ = 0;
    rising_ += pull;
    const float move = std::abs(rising_) < 1 / 32.0f ? 0 : rising_;
    height_ = std::abs(away) < std::abs(move) ? y : height_ + move;
}

void ChaseCamera::step(const Player& player, const World& world, unsigned buttons) {
    const bool changed = buttons & ~last_ & kView;
    if (changed) select((static_cast<int>(view) + 1) % kViews);
    last_ = buttons;
    if (zone() && !in_zone) view = View::Standard;
    follow_height(player.y);

    if (recharging) {
        shot = kStationShot;
    } else if (!player.transforming || player.transform <= 0 || player.transform >= 1) {
        shot = 0;
    } else if (shot == 0) {
        // The first from a random one on that sees the player.
        random_ = random_ * 1103515245u + 12345u;
        const int first = static_cast<int>(random_ >> 16);
        shot = -1;
        for (int i = 0; i < 8 && shot < 0; ++i) {
            const int number = kFirstShot + (first + i) % 8;
            if (!world.hidden(centre(player), shot_eye(player, number))) shot = number;
        }
    }
    if (shot > 0) {
        // It cuts there and holds; zoom and the point looked at wait, and the way back eases from here.
        const Shot& s = kShots[shot - kFirstShot];
        now_.yaw = static_cast<float>(player.heading + s.yaw);
        now_.pitch = s.pitch;
        at_ = shot_eye(player, shot);
        return;
    }
    if (moves_in() || zone())
        zoom_ = std::min(zoom_ + kStepTicks, zone() ? kZoneZoom : kNearZoom);
    else
        zoom_ = std::max(zoom_ - kStepTicks, 0.0f);

    // The lowest view that sees the player, after a short wait.
    const Vec3 body = centre(player);
    int want = 0;
    while (!zone() && want < 2 && world.hidden(body, eye(player, aim(player, want)))) ++want;
    // The step that changes the view does not count: the original resets its clock after it has run.
    blocked_ = want == level_ || changed ? 0 : blocked_ + 1;
    if (blocked_ > kHidden) {
        level_ = want;
        blocked_ = 0;
    }

    const Aim target = aim(player, level_);
    now_.yaw = ease(now_.yaw, target.yaw, 4 * kStepTicks);
    now_.pitch = ease(now_.pitch, target.pitch, 2 * kStepTicks);
    // The place looked at moves straight to the new one at a fixed speed.
    const float up = target.height - now_.height, on = target.ahead - now_.ahead;
    const float way = sim_math::hypot(up, on);
    const float part = way > 5 / 64.0f ? 5 / 64.0f / way : 1.0f;
    now_.height += up * part;
    now_.ahead += on * part;
    at_ = eye(player, now_);
}

Camera ChaseCamera::camera() const {
    return {at_.x, at_.y, at_.z, 90 + now_.yaw * 360 / kTurn, -now_.pitch * 360 / kTurn, kFieldOfView};
}

}  // namespace fcop

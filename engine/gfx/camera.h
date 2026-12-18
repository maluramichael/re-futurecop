#pragma once
#include <algorithm>
#include <cmath>

namespace fcop {

// A free camera in world units (cells, y up, z north). Angles in degrees: yaw 0 looks north and turns to the east,
// pitch is negative when looking down.
struct Camera {
    float x = 0, y = 0, z = 0;
    float yaw = 0, pitch = 0;
    float fov = 60;  // vertical
};

constexpr float kDegrees = 3.14159265f / 180.0f;

// Moves in the direction of the view (forward), sideways (right) and straight up, turns by yaw and pitch.
inline void fly(Camera& c, float forward, float right, float up, float yaw = 0, float pitch = 0) {
    c.yaw += yaw;
    c.pitch = std::clamp(c.pitch + pitch, -90.0f, 90.0f);
    const float sy = std::sin(c.yaw * kDegrees), cy = std::cos(c.yaw * kDegrees);
    const float sp = std::sin(c.pitch * kDegrees), cp = std::cos(c.pitch * kDegrees);
    c.x += forward * sy * cp + right * cy;
    c.y += forward * sp + up;
    c.z += forward * cy * cp - right * sy;
}

}  // namespace fcop

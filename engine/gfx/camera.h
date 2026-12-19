#pragma once
#include <algorithm>
#include <cmath>

namespace fcop {

// A free camera in world units (cells, y up, z north). Angles in degrees: yaw 0 looks north and turns to the east,
// pitch is negative when looking down.
struct Camera {
    float x = 0, y = 0, z = 0;
    float yaw = 0, pitch = 0;
    float fov = 60;   // vertical
    float ortho = 0;  // above 0: no perspective, so many pixels a cell (the map screen, looking straight down)
};

constexpr float kDegrees = 3.14159265f / 180.0f;

// Where a point of the world shows in a picture of that size. false behind the camera.
inline bool project(const Camera& c, float x, float y, float z, int width, int height, float& sx, float& sy) {
    const float sin_yaw = std::sin(c.yaw * kDegrees), cos_yaw = std::cos(c.yaw * kDegrees);
    const float sin_pitch = std::sin(c.pitch * kDegrees), cos_pitch = std::cos(c.pitch * kDegrees);
    x -= c.x;
    y -= c.y;
    z -= c.z;
    const float right = x * cos_yaw - z * sin_yaw;
    const float up = -x * sin_yaw * sin_pitch + y * cos_pitch - z * cos_yaw * sin_pitch;
    const float ahead = x * sin_yaw * cos_pitch + y * sin_pitch + z * cos_yaw * cos_pitch;
    if (ahead < 0.25f) return false;
    const float scale = height / 2.0f / std::tan(c.fov * kDegrees / 2);
    sx = width / 2.0f + right * scale / ahead;
    sy = height / 2.0f - up * scale / ahead;
    return true;
}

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

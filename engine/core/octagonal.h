#pragma once
#include <algorithm>
#include <cmath>

namespace fcop {

// The distance on the ground as the original estimates it (GetOctagonalDistance).
inline float octagonal(float a, float b) {
    a = std::abs(a);
    b = std::abs(b);
    float major = std::max(a, b), rest = std::min(a, b);
    if (rest > major / 2) {
        const float minor = rest;
        rest = major - minor;
        major = (major * 75 + minor * 106) / 128;
    }
    return major + rest * (0.25f - 1.0f / 64);
}

}  // namespace fcop

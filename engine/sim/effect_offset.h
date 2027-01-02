#pragma once
#include <cmath>

#include "data/effects.h"
#include "data/scene.h"

namespace fcop::effect_math {

constexpr float kTurnAround = 2 * 3.14159265f;

// Program (ComputeEffectPlacement 0x42c850): negative angles draw a whole-number random angle below their negation.
template <typename Chance>
Vec3 effect_offset(const EffectDef& look, Chance chance) {
    if (look.offset_length == 0) return {};
    const auto angle = [&look, &chance](int i) {
        const int value = look.offset_angle[i];
        return value < 0 ? static_cast<int>(chance() * 32767) % -value : value;
    };
    const float around = angle(0) * kTurnAround / 4096;
    const float steep = angle(1) * kTurnAround / 4096;
    const float level = std::cos(steep) * look.offset_length;
    return {std::sin(around) * level, std::sin(steep) * look.offset_length, std::cos(around) * level};
}

}  // namespace fcop::effect_math

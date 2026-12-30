#include "platform/volume.h"

#include <algorithm>
#include <cmath>

namespace fcop {
namespace {

constexpr int kFullLevel = 127;
constexpr float kRadioBoost = 1.5F;  // 0x4328c0

}  // namespace

float volume_factor(int percent, float boost) {
    const int level = std::clamp(percent, 0, 100) * kFullLevel / 100;  // 50 is 63, the level of a new installation
    if (!level) return 0;
    const int boosted = std::min(static_cast<int>(static_cast<float>(level) * boost), kFullLevel);
    const int hundredths = (boosted * 10000 / kFullLevel - 10000) / 6;
    return std::pow(10.0F, static_cast<float>(hundredths) / 2000);
}

Volumes volumes_of(const Settings& s) {
    // The program has no control for everything. Even steps, so that it goes lower than the scale above.
    const float all = static_cast<float>(std::clamp(s.master_volume, 0, 100)) / 100;
    return {all * volume_factor(s.sfx_volume), all * volume_factor(s.music_volume),
            all * volume_factor(s.voice_volume, kRadioBoost), all * volume_factor(s.movie_volume)};
}

long hundredth_decibels(float factor) {
    if (factor <= 0.00001F) return -10000;
    return std::min(std::lround(2000 * std::log10(factor)), 0L);
}

}  // namespace fcop

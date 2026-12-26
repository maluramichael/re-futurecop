#include "platform/mixer.h"

#include <algorithm>

namespace fcop {
namespace {

int sample(const Wave& wave, std::uint32_t frames, std::uint32_t frame, int side) {
    const int channels = wave.format.nChannels;
    const std::size_t i = static_cast<std::size_t>(std::min(frame, frames - 1)) * channels + (channels == 2 ? side : 0);
    if (wave.format.wBitsPerSample == 8) return (wave.samples[i] - 128) * 256;
    return static_cast<std::int16_t>(wave.samples[i * 2] | wave.samples[i * 2 + 1] << 8);
}

}  // namespace

void Mixer::play(const void* owner, const Wave& wave, int key, int most, std::int64_t id) {
    const int bits = wave.format.wBitsPerSample, channels = wave.format.nChannels;
    if ((bits != 8 && bits != 16) || channels < 1 || channels > 2 || !wave.format.nSamplesPerSec) return;
    const std::lock_guard<std::mutex> lock(mutex_);
    int own = 0, same = 0;
    for (const Voice& v : voices_) {
        const bool alike = v.owner == owner && (v.id < 0) == (id < 0);
        own += alike;
        same += alike && v.key == key;
    }
    if (own >= kMostVoices || same >= most) return;
    voices_.push_back({owner, key, wave, wave.size / static_cast<std::uint32_t>(bits / 8 * channels), 0, id});
}

void Mixer::stop(const void* owner) {
    const std::lock_guard<std::mutex> lock(mutex_);
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [owner](const Voice& v) { return v.owner == owner; }),
                  voices_.end());
}

void Mixer::stop(const void* owner, std::int64_t id) {
    const std::lock_guard<std::mutex> lock(mutex_);
    voices_.erase(
        std::remove_if(voices_.begin(), voices_.end(), [=](const Voice& v) { return v.owner == owner && v.id == id; }),
        voices_.end());
}

void Mixer::render(std::int16_t* out, std::size_t frames) {
    const std::lock_guard<std::mutex> lock(mutex_);
    for (std::size_t i = 0; i < frames; ++i) {
        double sum[2] = {};
        for (Voice& v : voices_) {
            if (v.at >= v.frames) continue;
            const auto frame = static_cast<std::uint32_t>(v.at);
            const double part = v.at - frame;
            for (int side = 0; side < 2; ++side)
                sum[side] += sample(v.wave, v.frames, frame, side) * (1 - part) +
                             sample(v.wave, v.frames, frame + 1, side) * part;
            v.at += static_cast<double>(v.wave.format.nSamplesPerSec) / rate_;
            if (v.id >= 0 && v.at >= v.frames) v.at -= v.frames;
        }
        for (int side = 0; side < 2; ++side)
            out[i * 2 + side] = static_cast<std::int16_t>(std::clamp(sum[side] * volume_, -32768.0, 32767.0));
    }
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.at >= v.frames; }),
                  voices_.end());
}

}  // namespace fcop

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

// 0 for a format the mixer does not play.
std::uint32_t frames_of(const Wave& wave) {
    const int bits = wave.format.wBitsPerSample, channels = wave.format.nChannels;
    if ((bits != 8 && bits != 16) || channels < 1 || channels > 2 || !wave.format.nSamplesPerSec) return 0;
    return wave.size / static_cast<std::uint32_t>(bits / 8 * channels);
}

}  // namespace

void Mixer::play(const void* owner, const Wave& wave, int key, int most, std::int64_t id, float volume) {
    const std::uint32_t frames = frames_of(wave);
    if (!frames) return;
    const std::lock_guard<std::mutex> lock(mutex_);
    int own = 0, same = 0;
    for (const Voice& v : voices_) {
        // A picture of a recording holds several steps of a run played faster: an effect starts once in it.
        if (this == recording && id < 0 && v.owner == owner && v.wave.samples == wave.samples && v.at == 0) return;
        const bool alike = v.owner == owner && (v.id < 0) == (id < 0);
        own += alike;
        same += alike && v.key == key;
    }
    if (own >= kMostVoices || same >= most) return;
    voices_.push_back({owner, key, wave, frames, 0, id, volume});
}

void Mixer::say(const void* owner, const Wave& wave, float volume) {
    const std::uint32_t frames = frames_of(wave);
    if (!frames) return;
    const std::lock_guard<std::mutex> lock(mutex_);
    double wait = 0;  // seconds
    for (const Voice& v : voices_)
        if (v.owner == owner) wait = std::max(wait, (v.frames - v.at) / v.wave.format.nSamplesPerSec);
    voices_.push_back({owner, kSaid, wave, frames, -wait * wave.format.nSamplesPerSec, -1, volume});
}

bool Mixer::talking() {
    const std::lock_guard<std::mutex> lock(mutex_);
    return std::any_of(voices_.begin(), voices_.end(), [](const Voice& v) { return v.key == kSaid; });
}

void Voices::say(const std::vector<std::uint8_t>& wav) {
    Wave wave;
    if (!Mixer::recording)
        play(wav, 0, 1);
    else if (parse_wave(wav, wave))
        Mixer::recording->say(this, wave, volume_);
}

void Mixer::set_volume(const void* owner, float volume) {
    const std::lock_guard<std::mutex> lock(mutex_);
    for (Voice& v : voices_)
        if (v.owner == owner) v.volume = volume;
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
            if (v.at < 0) {
                v.at += static_cast<double>(v.wave.format.nSamplesPerSec) / rate_;
                continue;
            }
            if (v.at >= v.frames) continue;
            const auto frame = static_cast<std::uint32_t>(v.at);
            const double part = v.at - frame;
            for (int side = 0; side < 2; ++side)
                sum[side] += v.volume * (sample(v.wave, v.frames, frame, side) * (1 - part) +
                                         sample(v.wave, v.frames, frame + 1, side) * part);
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

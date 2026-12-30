#pragma once
#include <cstdint>
#include <vector>

namespace fcop {

constexpr std::size_t kWavHeader = 44;

// Starts a WAV file in memory: the header for `size` bytes of unsigned 8 bit PCM, which the caller appends.
inline void begin_wav(std::vector<std::uint8_t>& wav, std::uint32_t channels, std::uint32_t rate, std::uint32_t size) {
    const auto tag = [&](const char* t) { wav.insert(wav.end(), t, t + 4); };
    const auto put = [&](std::uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) wav.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    };
    wav.clear();
    wav.reserve(kWavHeader + size);
    tag("RIFF");
    put(36 + size, 4);
    tag("WAVE");
    tag("fmt ");
    put(16, 4);
    put(1, 2);  // PCM
    put(channels, 2);
    put(rate, 4);
    put(rate * channels, 4);  // bytes a second
    put(channels, 2);         // bytes a frame
    put(8, 2);
    tag("data");
    put(size, 4);
}

}  // namespace fcop

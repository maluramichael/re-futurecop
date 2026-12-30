#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "platform/mixer.h"

namespace fcop::test {

// Loudest sample of the next `frames` pairs.
inline int loudest(Mixer& mixer, std::size_t frames) {
    std::vector<std::int16_t> out(frames * 2);
    mixer.render(out.data(), frames);
    int most = 0;
    for (const std::int16_t s : out) most = std::max(most, std::abs(static_cast<int>(s)));
    return most;
}

// Everything that sounds while it lives goes into this mixer instead of a device.
struct Listening {
    explicit Listening(std::uint32_t rate) : mixer(rate) { Mixer::recording = &mixer; }
    ~Listening() { Mixer::recording = nullptr; }
    Listening(const Listening&) = delete;
    Listening& operator=(const Listening&) = delete;
    Listening(Listening&&) = delete;
    Listening& operator=(Listening&&) = delete;
    Mixer mixer;
};

}  // namespace fcop::test

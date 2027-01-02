#pragma once
#include <cstdint>
#include <memory>

namespace fcop {

class Mixer;

// The sound output of the system: a thread of its own plays what the mixer renders until the device is gone.
class SoundDevice {
public:
    SoundDevice() = default;
    virtual ~SoundDevice() = default;
    SoundDevice(const SoundDevice&) = delete;
    SoundDevice& operator=(const SoundDevice&) = delete;
    SoundDevice(SoundDevice&&) = delete;
    SoundDevice& operator=(SoundDevice&&) = delete;
};

// 16 bit stereo at the rate of the mixer, which has to outlive the device. Without a sound card or in background mode
// it opens none and renders at the pace of the clock.
std::unique_ptr<SoundDevice> open_sound_device(Mixer& mixer, std::uint32_t rate);

}  // namespace fcop

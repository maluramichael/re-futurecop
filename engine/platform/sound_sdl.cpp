#include "platform/mixer.h"
#include "platform/sound_device.h"
#include "re/sdl/audio_output.h"

namespace fcop {
namespace {

class SdlDevice : public SoundDevice {
public:
    SdlDevice(Mixer& mixer, std::uint32_t rate)
        : output_(
              rate, [&mixer](std::int16_t* out, std::size_t frames) { mixer.render(out, frames); },
              "FUTURECOP_BACKGROUND") {}

private:
    re::sdl::AudioOutput output_;
};

}  // namespace

std::unique_ptr<SoundDevice> open_sound_device(Mixer& mixer, std::uint32_t rate) {
    return std::make_unique<SdlDevice>(mixer, rate);
}

}  // namespace fcop

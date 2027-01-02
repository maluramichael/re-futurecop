#include "platform/mixer.h"
#include "platform/sound_device.h"
#include "re/win32/audio_output.h"

namespace fcop {
namespace {

class DirectSoundDevice : public SoundDevice {
public:
    DirectSoundDevice(Mixer& mixer, std::uint32_t rate)
        : output_(rate, [&mixer](std::int16_t* out, std::size_t frames) { mixer.render(out, frames); }, options()) {}

private:
    static re::AudioOutputOptions options() {
        re::AudioOutputOptions o;
        o.background_env = "FUTURECOP_BACKGROUND";
        o.ahead_ms = 50;  // a shot is heard when it is seen
        return o;
    }

    re::win32::AudioOutput output_;
};

}  // namespace

std::unique_ptr<SoundDevice> open_sound_device(Mixer& mixer, std::uint32_t rate) {
    return std::make_unique<DirectSoundDevice>(mixer, rate);
}

}  // namespace fcop

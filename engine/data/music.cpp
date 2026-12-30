#include "data/music.h"

#include <algorithm>

#include "data/wav.h"

namespace fcop {

bool music_wav(const MissionFile& mission, std::vector<std::uint8_t>& wav) {
    const auto stream = std::find_if(mission.streams.begin(), mission.streams.end(),
                                     [](const Stream& s) { return !s.samples.empty(); });
    if (stream == mission.streams.end()) return false;
    begin_wav(wav, 2, kMusicRate, static_cast<std::uint32_t>(stream->samples.size()));
    wav.insert(wav.end(), stream->samples.begin(), stream->samples.end());
    return true;
}

}  // namespace fcop

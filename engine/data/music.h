#pragma once
#include <cstdint>
#include <vector>

#include "data/mission_file.h"

// The music of a mission: the MSIC blocks of its last stream (docs/formate.md).
namespace fcop {

// The program makes its music buffer so: FCopLAPD.exe 0x4324a0, unsigned 8 bit stereo.
constexpr std::uint32_t kMusicRate = 14260;
constexpr std::uint32_t kMusicBlock = 12256;  // frames of a MSIC block, 0.86 s

// The music as a WAV file in memory; false when the mission has none.
bool music_wav(const MissionFile& mission, std::vector<std::uint8_t>& wav);

}  // namespace fcop

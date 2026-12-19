#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "data/mission_file.h"

// The radio of a mission: the speech streams with their voice (snds) and, for some, a picture (canm).
// Layout in docs/formate.md.
namespace fcop {

constexpr int kVideoWidth = 64, kVideoHeight = 48;
constexpr int kVideoTicks = 30;    // a picture stays 1/10 s, in 1/300 s
constexpr int kVoiceRate = 22050;  // unsigned 8 bit mono

// Appends the pictures of a canm, kVideoWidth x kVideoHeight 0xAARRGGBB each, and returns how many; 0 when the bytes
// are not exactly a canm.
int decode_canm(const Resource& r, std::vector<std::uint32_t>& out);

// The voice of a snds as a WAV file in memory; false when the bytes are not exactly a snds.
bool decode_snds(const Resource& r, std::vector<std::uint8_t>& wav);

struct SpeechClip {
    std::string name;                    // of the stream, without ".stream"
    std::vector<std::uint8_t> voice;     // a WAV file
    std::vector<std::uint32_t> picture;  // frames pictures one after another
    int frames = 0;
    int voice_ticks = 0;  // how long the voice takes, 1/300 s
    // Voice and picture run side by side, the message is over when both are.
    int ticks() const { return voice_ticks > frames * kVideoTicks ? voice_ticks : frames * kVideoTicks; }
};

// Every speech stream of the mission, in the order of the file (which is the order of its table Ctos).
std::vector<SpeechClip> load_speech(const MissionFile& mission);

}  // namespace fcop

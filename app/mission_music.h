#pragma once
#include <cstdint>
#include <vector>

#include "platform/sound.h"

// The music of a mission while it is played: over and over from its first block.
class MissionMusic {
public:
    // An empty wave stays silent. In background mode no device is opened.
    explicit MissionMusic(std::vector<std::uint8_t> wav);

    // A step of the mission, in 1/300 s. true when the music starts with it.
    bool step(int ticks);
    // Silent until the next step.
    void pause();
    // The next step starts it with its first block.
    void rewind();
    void set_volume(float volume) { voice_.set_volume(volume); }
    // The block it started with last.
    int block() const { return block_; }

private:
    void cue(int block);

    std::vector<std::uint8_t> wav_;  // turned: begins with block_
    fcop::Voices voice_;             // last: gone before the wave it plays
    int blocks_, block_ = 0;
    int ticks_ = 0;  // since it started
    bool playing_ = false;
};

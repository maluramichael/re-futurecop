#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

#include "platform/sound.h"

namespace fcop {

// Effect sounds mixed in software to 16 bit stereo: what the SDL build hands to its output, and on every system the
// sound of a recording (app/showcase.cpp).
class Mixer {
public:
    static constexpr int kMostVoices = 8;  // of one owner, played once and going on each
    explicit Mixer(std::uint32_t rate, double volume = 1.0) : rate_(rate), volume_(volume) {}

    // most: of this key, see Voices::play(). id below 0: once. Else it goes on until stop() of this id. The samples
    // of the wave have to stay until the owner is stopped.
    void play(const void* owner, const Wave& wave, int key, int most, std::int64_t id = -1);
    // A spoken line: starts when what this owner said before has ended. A recording that plays the run faster than the
    // sound goes would else lose lines.
    void say(const void* owner, const Wave& wave);
    // A line of say() still sounds or waits.
    bool talking();
    void stop(const void* owner);
    void stop(const void* owner, std::int64_t id);
    // The next `frames` pairs of what plays now.
    void render(std::int16_t* out, std::size_t frames);

    // While set, Voices play into it and open no device, in background mode too. Not owned.
    static inline Mixer* recording = nullptr;

private:
    static constexpr int kSaid = -1;  // the key of a spoken line, those of effects are not negative

    struct Voice {
        const void* owner;
        int key;
        Wave wave;
        std::uint32_t frames;
        double at;  // in frames of the wave, below 0 while it waits
        std::int64_t id;
    };

    std::mutex mutex_;
    std::vector<Voice> voices_;
    std::uint32_t rate_;
    double volume_;
};

}  // namespace fcop

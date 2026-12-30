#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "platform/decoder_ffmpeg.h"
#include "platform/film.h"
#include "re/sdl/audio_output.h"

namespace fcop {

// The sound of one film on a device of its own, and the clock its pictures follow. A thread keeps about a second of
// samples ready, so neither the device nor the game waits for the decoder.
class FilmSound {
public:
    FilmSound(const std::string& file, float volume);
    ~FilmSound();
    FilmSound(const FilmSound&) = delete;
    FilmSound& operator=(const FilmSound&) = delete;
    FilmSound(FilmSound&&) = delete;
    FilmSound& operator=(FilmSound&&) = delete;

    // Opens the device. The clock runs from here.
    void start();
    // Seconds of the film that were heard. Stands still while the decoder is late, goes on in silence behind the end
    // of the sound, or when the film has none, and by the time of day when the device stops asking for samples.
    double seconds();
    // Everything was handed out, or the device is gone.
    bool finished();
    void set_volume(float volume) { volume_ = volume; }
    Film::Sound given();

private:
    using Clock = std::chrono::steady_clock;

    void fill();
    void render(std::int16_t* out, std::size_t frames);

    std::atomic<float> volume_;
    std::mutex mutex_;  // for everything down to device_lost_
    std::condition_variable room_;
    std::vector<std::int16_t> ring_;     // stereo
    std::size_t first_ = 0, held_ = 0;   // in samples
    bool stop_ = false, ended_ = false;  // ended_: the decoder delivers no more
    std::int64_t given_ = 0;             // frames of the film handed out
    int peak_ = 0;
    std::int64_t before_ = 0, block_ = 0;  // on the clock, in frames: before the last block, and its length
    Clock::time_point asked_;              // when the device wanted the last block
    bool device_lost_ = false;

    Decoder decoder_;
    std::thread filler_;
    std::unique_ptr<re::sdl::AudioOutput> output_;
};

}  // namespace fcop

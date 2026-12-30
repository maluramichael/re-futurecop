#include "platform/film_sound_ffmpeg.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace fcop {
namespace {

constexpr int kRate = 44100;  // of all films of the game
constexpr int kLeadFrames = kRate * 2 / 30;
constexpr std::size_t kRingSamples = std::size_t{kRate} * 2;
constexpr double kDeviceLostSeconds = 2;

}  // namespace

// By the time stamps of all 27 films the first picture is due at 0.333 s and the sound at 0.4 s. Without the pictures
// ffmpeg lets the sound start at 0, so the two pictures between them go in front as silence.
FilmSound::FilmSound(const std::string& file, float volume)
    : volume_(volume),
      ring_(kRingSamples),
      decoder_(file, {"-vn", "-af", "adelay=" + std::to_string(kLeadFrames) + "S:all=1", "-ar", std::to_string(kRate),
                      "-ac", "2", "-f", "s16le"}),
      filler_([this] { fill(); }) {}

FilmSound::~FilmSound() {
    output_.reset();  // no render() from here on
    {
        const std::lock_guard<std::mutex> hold(mutex_);
        stop_ = true;
    }
    room_.notify_one();
    decoder_.stop();
    filler_.join();
}

void FilmSound::start() {
    {
        const std::lock_guard<std::mutex> hold(mutex_);
        asked_ = Clock::now();
    }
    output_ = std::make_unique<re::sdl::AudioOutput>(
        std::uint32_t{kRate}, [this](std::int16_t* out, std::size_t frames) { render(out, frames); },
        "FUTURECOP_BACKGROUND");
}

void FilmSound::fill() {
    std::vector<std::int16_t> in(4096);
    std::size_t bytes = 0;  // in `in`, a read may end inside a frame
    constexpr std::size_t kFrameBytes = 2 * sizeof(std::int16_t);
    for (;;) {
        const std::size_t n =
            decoder_.read(reinterpret_cast<char*>(in.data()) + bytes, in.size() * sizeof(std::int16_t) - bytes);
        bytes += n;
        const std::size_t samples = bytes / kFrameBytes * 2;
        std::unique_lock<std::mutex> hold(mutex_);
        room_.wait(hold, [&] { return stop_ || ring_.size() - held_ >= samples; });
        if (stop_) return;
        for (std::size_t i = 0; i < samples; ++i) ring_[(first_ + held_ + i) % ring_.size()] = in[i];
        held_ += samples;
        if (!n) {
            ended_ = true;
            return;
        }
        hold.unlock();
        const auto* rest = reinterpret_cast<const char*>(in.data()) + samples * sizeof(std::int16_t);
        bytes -= samples * sizeof(std::int16_t);
        std::copy(rest, rest + bytes, reinterpret_cast<char*>(in.data()));
    }
}

void FilmSound::render(std::int16_t* out, std::size_t frames) {
    std::size_t samples = 0;
    int peak = 0;
    {
        const std::lock_guard<std::mutex> hold(mutex_);
        if (device_lost_) {
            std::fill(out, out + frames * 2, std::int16_t{0});
            return;
        }
        samples = std::min(held_, frames * 2);
        for (std::size_t i = 0; i < samples; ++i) {
            out[i] = ring_[(first_ + i) % ring_.size()];
            peak = std::max(peak, std::abs(int{out[i]}));
        }
        first_ = (first_ + samples) % ring_.size();
        held_ -= samples;
        given_ += static_cast<std::int64_t>(samples / 2);
        peak_ = std::max(peak_, peak);
        before_ += block_;
        block_ = static_cast<std::int64_t>(ended_ ? frames : samples / 2);
        asked_ = Clock::now();
    }
    room_.notify_one();
    std::fill(out + samples, out + frames * 2, std::int16_t{0});
    const float volume = volume_;
    for (std::size_t i = 0; i < samples; ++i)
        out[i] =
            static_cast<std::int16_t>(std::clamp(std::lround(static_cast<float>(out[i]) * volume), -32768L, 32767L));
}

double FilmSound::seconds() {
    const double latency = output_ ? output_->latency_seconds() : 0;
    const std::lock_guard<std::mutex> hold(mutex_);
    const double since = std::chrono::duration<double>(Clock::now() - asked_).count();
    const double block = static_cast<double>(block_) / kRate;
    if (!device_lost_ && since > kDeviceLostSeconds) {
        // The clock goes on from where it stood. What the device still asks for is silence.
        device_lost_ = true;
        before_ += block_;
        block_ = 0;
        asked_ = Clock::now();
        return static_cast<double>(before_) / kRate - latency;
    }
    return static_cast<double>(before_) / kRate + (device_lost_ ? since : std::min(since, block)) - latency;
}

bool FilmSound::finished() {
    const std::lock_guard<std::mutex> hold(mutex_);
    return device_lost_ || (ended_ && !held_);
}

Film::Sound FilmSound::given() {
    const std::lock_guard<std::mutex> hold(mutex_);
    return {static_cast<double>(given_) / kRate, peak_};
}

}  // namespace fcop

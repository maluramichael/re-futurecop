#include <algorithm>
#include <cstdio>
#include <memory>
#include <mutex>

#include "data/chunks.h"
#include "platform/sound.h"
#include "re/sdl/audio_output.h"

namespace fcop {
namespace {

constexpr std::uint32_t kRate = 44100;
constexpr int kMostVoices = 8;  // of one owner

// Everything that sounds goes into one output, opened with the first sound.
class Mixer {
public:
    static Mixer& get() {
        static Mixer mixer;
        return mixer;
    }

    // most: of this key, see Voices::play().
    // id below 0: once. Else it goes on until stop() of this id.
    void play(const void* owner, const Wave& wave, int key, int most, std::int64_t id = -1) {
        const int bits = wave.format.wBitsPerSample, channels = wave.format.nChannels;
        if ((bits != 8 && bits != 16) || channels < 1 || channels > 2 || !wave.format.nSamplesPerSec) return;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            int own = 0, same = 0;
            for (const Voice& v : voices_) {
                const bool alike = v.owner == owner && (v.id < 0) == (id < 0);
                own += alike;
                same += alike && v.key == key;
            }
            if (own >= kMostVoices || same >= most) return;
            voices_.push_back({owner, key, wave, wave.size / static_cast<std::uint32_t>(bits / 8 * channels), 0, id});
        }
        if (!output_)
            output_ = std::make_unique<re::sdl::AudioOutput>(
                kRate, [this](std::int16_t* out, std::size_t frames) { render(out, frames); }, "FUTURECOP_BACKGROUND");
    }

    void stop(const void* owner) {
        const std::lock_guard<std::mutex> lock(mutex_);
        voices_.erase(
            std::remove_if(voices_.begin(), voices_.end(), [owner](const Voice& v) { return v.owner == owner; }),
            voices_.end());
    }

    void stop(const void* owner, std::int64_t id) {
        const std::lock_guard<std::mutex> lock(mutex_);
        voices_.erase(std::remove_if(voices_.begin(), voices_.end(),
                                     [=](const Voice& v) { return v.owner == owner && v.id == id; }),
                      voices_.end());
    }

private:
    struct Voice {
        const void* owner;
        int key;
        Wave wave;
        std::uint32_t frames;
        double at;  // in frames of the wave
        std::int64_t id;
    };

    static int sample(const Voice& v, std::uint32_t frame, int side) {
        const int channels = v.wave.format.nChannels;
        const std::size_t i =
            static_cast<std::size_t>(std::min(frame, v.frames - 1)) * channels + (channels == 2 ? side : 0);
        if (v.wave.format.wBitsPerSample == 8) return (v.wave.samples[i] - 128) * 256;
        return static_cast<std::int16_t>(v.wave.samples[i * 2] | v.wave.samples[i * 2 + 1] << 8);
    }

    void render(std::int16_t* out, std::size_t frames) {
        const std::lock_guard<std::mutex> lock(mutex_);
        for (std::size_t i = 0; i < frames; ++i) {
            double sum[2] = {};
            for (Voice& v : voices_) {
                if (v.at >= v.frames) continue;
                const auto frame = static_cast<std::uint32_t>(v.at);
                const double part = v.at - frame;
                for (int side = 0; side < 2; ++side)
                    sum[side] += sample(v, frame, side) * (1 - part) + sample(v, frame + 1, side) * part;
                v.at += static_cast<double>(v.wave.format.nSamplesPerSec) / kRate;
                if (v.id >= 0 && v.at >= v.frames) v.at -= v.frames;
            }
            for (int side = 0; side < 2; ++side)
                out[i * 2 + side] = static_cast<std::int16_t>(std::clamp(sum[side], -32768.0, 32767.0));
        }
        voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.at >= v.frames; }),
                      voices_.end());
    }

    std::mutex mutex_;
    std::vector<Voice> voices_;
    std::unique_ptr<re::sdl::AudioOutput> output_;  // last: its thread ends before the voices go
};

std::vector<std::uint8_t> read_file(const std::wstring& path) {
    std::vector<std::uint8_t> out;
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return out;
    std::uint8_t buffer[65536];
    for (std::size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0;) out.insert(out.end(), buffer, buffer + n);
    std::fclose(f);
    return out;
}

// The resources of a 32 bit Windows program, as far as the menu sounds need them.
class Program {
public:
    explicit Program(std::vector<std::uint8_t> bytes) : bytes_(std::move(bytes)) {
        const std::size_t pe = u32(0x3C);
        if (u32(pe) != 0x4550 || u16(pe + 24) != 0x10B) return;  // "PE", 32 bit
        const std::uint32_t rva = u32(pe + 24 + 96 + 2 * 8);     // the third directory: resources
        const std::size_t sections = pe + 24 + u16(pe + 20);
        for (int i = 0; i < u16(pe + 6); ++i) {
            const std::size_t s = sections + static_cast<std::size_t>(i) * 40;
            const std::uint32_t start = u32(s + 12), size = u32(s + 16);
            if (rva < start || rva >= start + size) continue;
            to_file_ = static_cast<std::ptrdiff_t>(u32(s + 20)) - start;
            root_ = static_cast<std::size_t>(rva + to_file_);
        }
    }

    // The resource of a type with a name (ASCII) in its first language; empty when there is none.
    std::vector<std::uint8_t> find(const char* type, int id) const {
        if (!root_) return {};
        std::size_t entry = 0;
        for (std::size_t e = root_ + 16, n = count(root_); n > 0 && !entry; --n, e += 8)
            if ((u32(e) >> 31) && named(root_ + (u32(e) & 0x7FFFFFFF), type)) entry = e;
        if (!entry) return {};
        const std::size_t ids = root_ + (u32(entry + 4) & 0x7FFFFFFF);
        for (std::size_t e = ids + 16, n = count(ids); n > 0; --n, e += 8) {
            if (u32(e) != static_cast<std::uint32_t>(id)) continue;
            const std::size_t languages = root_ + (u32(e + 4) & 0x7FFFFFFF);
            const std::size_t data = root_ + u32(languages + 16 + 4);
            const std::size_t at = static_cast<std::size_t>(u32(data) + to_file_), size = u32(data + 4);
            if (at > bytes_.size() || size > bytes_.size() - at) return {};
            const auto first = bytes_.begin() + static_cast<std::ptrdiff_t>(at);
            return {first, first + static_cast<std::ptrdiff_t>(size)};
        }
        return {};
    }

private:
    // Zero beyond the end of the file.
    std::uint32_t u32(std::size_t at) const {
        return at < bytes_.size() && bytes_.size() - at >= 4 ? le32(bytes_.data() + at) : 0;
    }
    std::uint16_t u16(std::size_t at) const { return static_cast<std::uint16_t>(u32(at) & 0xFFFF); }
    std::size_t count(std::size_t directory) const { return std::size_t{u16(directory + 12)} + u16(directory + 14); }
    bool named(std::size_t at, const char* name) const {
        std::size_t i = 0;
        for (; name[i]; ++i)
            if (i >= u16(at) || u16(at + 2 + i * 2) != name[i]) return false;
        return i == u16(at);
    }

    std::vector<std::uint8_t> bytes_;
    std::ptrdiff_t to_file_ = 0;  // from an address in memory to a place in the file
    std::size_t root_ = 0;
};

}  // namespace

MenuSounds::MenuSounds(const std::wstring& exe) {
    const Program program(read_file(exe));
    for (std::size_t i = 0; i < waves_.size(); ++i) waves_[i] = program.find("WAVE", kMenuSoundIds[i]);
}

MenuSounds::~MenuSounds() {
    Mixer::get().stop(this);
}

void MenuSounds::play(int sound) {
    Wave wave;
    if (!has(sound) || !parse_wave(waves_[static_cast<std::size_t>(sound)], wave)) return;
    Mixer::get().stop(this);
    Mixer::get().play(this, wave, 0, 1);
}

bool MenuSounds::has(int sound) const {
    return sound >= 0 && sound < 9 && !waves_[static_cast<std::size_t>(sound)].empty();
}

Voices::~Voices() {
    if (!silent_) Mixer::get().stop(this);
}

void Voices::play(const std::vector<std::uint8_t>& wav, int key, int most) {
    Wave wave;
    if (!silent_ && parse_wave(wav, wave)) Mixer::get().play(this, wave, key, most);
}

void Voices::loop(std::uint32_t id, const std::vector<std::uint8_t>& wav) {
    Wave wave;
    stop(id);
    if (!silent_ && parse_wave(wav, wave) && wave.size) Mixer::get().play(this, wave, 0, kMostVoices, id);
}

void Voices::stop(std::uint32_t id) {
    if (!silent_) Mixer::get().stop(this, id);
}

}  // namespace fcop

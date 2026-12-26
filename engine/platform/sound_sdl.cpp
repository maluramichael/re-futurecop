#include <algorithm>
#include <cstdio>
#include <memory>

#include "data/chunks.h"
#include "platform/mixer.h"
#include "platform/sound.h"
#include "re/sdl/audio_output.h"

namespace fcop {
namespace {

constexpr std::uint32_t kRate = 44100;

// Everything that sounds goes into one output, opened with the first sound.
class Output {
public:
    static Output& get() {
        static Output output;
        return output;
    }

    void play(const void* owner, const Wave& wave, int key, int most, std::int64_t id = -1) {
        mixer.play(owner, wave, key, most, id);
        if (!device_)
            device_ = std::make_unique<re::sdl::AudioOutput>(
                kRate, [this](std::int16_t* out, std::size_t frames) { mixer.render(out, frames); },
                "FUTURECOP_BACKGROUND");
    }

    Mixer mixer{kRate};

private:
    std::unique_ptr<re::sdl::AudioOutput> device_;  // last: its thread ends before the voices go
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
    Output::get().mixer.stop(this);
}

void MenuSounds::play(int sound) {
    Wave wave;
    if (!has(sound) || !parse_wave(waves_[static_cast<std::size_t>(sound)], wave)) return;
    Output::get().mixer.stop(this);
    Output::get().play(this, wave, 0, 1);
}

bool MenuSounds::has(int sound) const {
    return sound >= 0 && sound < 9 && !waves_[static_cast<std::size_t>(sound)].empty();
}

Voices::~Voices() {
    if (Mixer::recording) Mixer::recording->stop(this);
    if (!silent_) Output::get().mixer.stop(this);
}

void Voices::play(const std::vector<std::uint8_t>& wav, int key, int most) {
    Wave wave;
    if (Mixer::recording) {
        if (parse_wave(wav, wave)) Mixer::recording->play(this, wave, key, most);
    } else if (!silent_ && parse_wave(wav, wave)) {
        Output::get().play(this, wave, key, most);
    }
}

void Voices::loop(std::uint32_t id, const std::vector<std::uint8_t>& wav) {
    Wave wave;
    stop(id);
    if (Mixer::recording) {
        if (parse_wave(wav, wave)) Mixer::recording->play(this, wave, 0, Mixer::kMostVoices, id);
    } else if (!silent_ && parse_wave(wav, wave)) {
        Output::get().play(this, wave, 0, Mixer::kMostVoices, id);
    }
}

void Voices::stop(std::uint32_t id) {
    if (Mixer::recording) Mixer::recording->stop(this, id);
    if (!silent_) Output::get().mixer.stop(this, id);
}

}  // namespace fcop

#include "platform/sound.h"

#include <cstdio>
#include <cstring>
#include <memory>

#include "data/chunks.h"
#include "platform/mixer.h"
#include "platform/sound_device.h"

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

    // To play into. Null without a device: nothing would ever end a voice.
    Mixer* open() {
        if (!device_) device_ = open_sound_device(mixer_, kRate);
        return device_ ? &mixer_ : nullptr;
    }
    // To stop what plays, opens nothing.
    Mixer& mixer() { return mixer_; }

private:
    Mixer mixer_{kRate};
    std::unique_ptr<SoundDevice> device_;  // last: its thread ends before the voices go
};

std::vector<std::uint8_t> read_file(const std::wstring& path) {
    std::vector<std::uint8_t> out;
    const std::unique_ptr<FILE, int (*)(FILE*)> file(_wfopen(path.c_str(), L"rb"), &std::fclose);
    if (!file) return out;
    std::array<std::uint8_t, 65536> buffer = {};
    while (const std::size_t n = std::fread(buffer.data(), 1, buffer.size(), file.get()))
        out.insert(out.end(), buffer.data(), buffer.data() + n);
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

bool parse_wave(const std::vector<std::uint8_t>& bytes, Wave& out) {
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
        return false;
    bool format = false;
    // The size in the RIFF header of some sounds is two bytes short, so the chunks count.
    for (std::size_t at = 12; at + 8 <= bytes.size();) {
        const std::uint8_t* c = bytes.data() + at;
        const std::size_t size = le32(c + 4);
        if (size > bytes.size() - at - 8) return false;
        if (!std::memcmp(c, "fmt ", 4) && size >= 16) {
            std::memcpy(&out.format, c + 8, 16);
            format = out.format.wFormatTag == WAVE_FORMAT_PCM;
        } else if (!std::memcmp(c, "data", 4)) {
            out.samples = c + 8;
            out.size = static_cast<std::uint32_t>(size);
            return format && size > 0;
        }
        at += 8 + size + (size & 1);
    }
    return false;
}

MenuSounds::MenuSounds(const std::wstring& exe) {
    const Program program(read_file(exe));
    for (std::size_t i = 0; i < waves_.size(); ++i) waves_[i] = program.find("WAVE", kMenuSoundIds[i]);
}

MenuSounds::~MenuSounds() {
    Output::get().mixer().stop(this);
}

void MenuSounds::play(int sound) {
    Wave wave;
    if (!has(sound) || !parse_wave(waves_[static_cast<std::size_t>(sound)], wave)) return;
    Output::get().mixer().stop(this);
    if (Mixer* mixer = Output::get().open()) mixer->play(this, wave, 0, 1);
}

bool MenuSounds::has(int sound) const {
    return sound >= 0 && sound < 9 && !waves_[static_cast<std::size_t>(sound)].empty();
}

Voices::~Voices() {
    if (Mixer::recording) Mixer::recording->stop(this);
    if (!silent_) Output::get().mixer().stop(this);
}

void Voices::play(const std::vector<std::uint8_t>& wav, int key, int most) {
    Wave wave;
    if (Mixer::recording) {
        if (parse_wave(wav, wave)) Mixer::recording->play(this, wave, key, most, -1, volume_);
    } else if (!silent_ && parse_wave(wav, wave)) {
        if (Mixer* mixer = Output::get().open()) mixer->play(this, wave, key, most, -1, volume_);
    }
}

void Voices::loop(std::uint32_t id, const std::vector<std::uint8_t>& wav) {
    Wave wave;
    stop(id);
    if (Mixer::recording) {
        if (parse_wave(wav, wave)) Mixer::recording->play(this, wave, 0, Mixer::kMostVoices, id, volume_);
    } else if (!silent_ && parse_wave(wav, wave)) {
        if (Mixer* mixer = Output::get().open()) mixer->play(this, wave, 0, Mixer::kMostVoices, id, volume_);
    }
}

void Voices::set_volume(float volume) {
    volume_ = volume;
    if (Mixer::recording) Mixer::recording->set_volume(this, volume);
    if (!silent_) Output::get().mixer().set_volume(this, volume);
}

void Voices::stop(std::uint32_t id) {
    if (Mixer::recording) Mixer::recording->stop(this, id);
    if (!silent_) Output::get().mixer().stop(this, id);
}

}  // namespace fcop

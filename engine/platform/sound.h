#pragma once
#ifdef _WIN32
#include <windows.h>

#include <mmsystem.h>
#endif

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/os.h"

namespace fcop {

// Resource id by menu sound.
constexpr int kMenuSoundIds[9] = {154, 157, 161, 155, 156, 162, 159, 154, 160};

// The clicks of the menu: WAVE resources inside FCopLAPD.exe of the own copy, loaded as data, never run.
class MenuSounds {
public:
    // Silent when the file is not there.
    explicit MenuSounds(const std::wstring& exe);
    ~MenuSounds();
    MenuSounds(const MenuSounds&) = delete;
    MenuSounds& operator=(const MenuSounds&) = delete;

    // Sound 0..8 (docs/menue.md); a new one cuts off the last one.
    void play(int sound);
    // Whether the file holds the sound, without playing it.
    bool has(int sound) const;

private:
#ifdef _WIN32
    HMODULE module_ = nullptr;
#else
    std::array<std::vector<std::uint8_t>, 9> waves_;
#endif
};

// The sounds of a WAV in memory, as far as they are played: PCM.
struct Wave {
    WAVEFORMATEX format = {};
    const std::uint8_t* samples = nullptr;
    std::uint32_t size = 0;
};
// false when the bytes are not a PCM WAV. The samples point into bytes.
bool parse_wave(const std::vector<std::uint8_t>& bytes, Wave& out);

// Several effect sounds at once.
class Voices {
public:
    // Silent never opens a device: background mode.
    explicit Voices(bool silent) : silent_(silent) {}
    ~Voices();
    Voices(const Voices&) = delete;
    Voices& operator=(const Voices&) = delete;

    // Starts the WAV unless `most` of this key play already or every voice is busy. The bytes have to stay until
    // the voices are gone.
    void play(const std::vector<std::uint8_t>& wav, int key, int most);
    // A spoken line of voices that only speak: play(wav, 0, 1), and a recording says it after the one still running.
    void say(const std::vector<std::uint8_t>& wav);
    // A sound that goes on until stop(id), started over at its end; up to 8 at once, apart from play(). The bytes
    // have to stay as for play().
    // ponytail: the whole wave repeats, the loop points of its smpl chunk are not read.
    void loop(std::uint32_t id, const std::vector<std::uint8_t>& wav);
    void stop(std::uint32_t id);

private:
#ifdef _WIN32
    struct Voice {
        HWAVEOUT out = nullptr;
        WAVEHDR header = {};
        WAVEFORMATEX format = {};
        int key = 0;
        std::uint32_t id = 0;  // of a loop
    };
    static bool busy(const Voice& v);
    static void start(Voice& v, const Wave& wave, bool loop);
    std::array<Voice, 8> voices_, loops_;
#endif
    bool silent_;
};

}  // namespace fcop

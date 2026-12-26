#include "platform/sound.h"

#include "platform/mixer.h"

#include <cstring>

namespace fcop {

MenuSounds::MenuSounds(const std::wstring& exe)
    : module_(LoadLibraryExW(exe.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE)) {}

MenuSounds::~MenuSounds() {
    PlaySoundW(nullptr, nullptr, 0);
    if (module_) FreeLibrary(module_);
}

void MenuSounds::play(int sound) {
    if (has(sound))
        PlaySoundW(MAKEINTRESOURCEW(kMenuSoundIds[sound]), module_, SND_RESOURCE | SND_ASYNC | SND_NODEFAULT);
}

bool MenuSounds::has(int sound) const {
    return module_ && sound >= 0 && sound < 9 &&
           FindResourceW(module_, MAKEINTRESOURCEW(kMenuSoundIds[sound]), L"WAVE");
}

Voices::~Voices() {
    if (Mixer::recording) Mixer::recording->stop(this);
    for (auto* all : {&voices_, &loops_})
        for (Voice& v : *all) {
            if (!v.out) continue;
            waveOutReset(v.out);
            if (v.header.dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(v.out, &v.header, sizeof(v.header));
            waveOutClose(v.out);
        }
}

bool Voices::busy(const Voice& v) {
    return (v.header.dwFlags & WHDR_PREPARED) && !(v.header.dwFlags & WHDR_DONE);
}

void Voices::play(const std::vector<std::uint8_t>& wav, int key, int most) {
    Wave wave;
    if (Mixer::recording) {
        if (parse_wave(wav, wave)) Mixer::recording->play(this, wave, key, most);
        return;
    }
    if (silent_ || !parse_wave(wav, wave)) return;
    Voice* free = nullptr;
    int playing = 0;
    for (Voice& v : voices_) {
        if (busy(v) && v.key == key) ++playing;
        if (!busy(v) && !free) free = &v;
    }
    if (!free || playing >= most) return;
    free->key = key;
    start(*free, wave, false);
}

void Voices::loop(std::uint32_t id, const std::vector<std::uint8_t>& wav) {
    Wave wave;
    stop(id);
    if (Mixer::recording) {
        if (parse_wave(wav, wave)) Mixer::recording->play(this, wave, 0, Mixer::kMostVoices, id);
        return;
    }
    if (silent_ || !parse_wave(wav, wave)) return;
    for (Voice& v : loops_) {
        if (busy(v)) continue;
        v.id = id;
        start(v, wave, true);
        return;
    }
}

void Voices::stop(std::uint32_t id) {
    if (Mixer::recording) Mixer::recording->stop(this, id);
    for (Voice& v : loops_)
        if (busy(v) && v.id == id) waveOutReset(v.out);
}

void Voices::start(Voice& v, const Wave& wave, bool loop) {
    if (v.header.dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(v.out, &v.header, sizeof(v.header));
    v.header = {};
    // One device per voice, opened again only for another format.
    if (v.out && std::memcmp(&v.format, &wave.format, 16) != 0) {
        waveOutClose(v.out);
        v.out = nullptr;
    }
    if (!v.out && waveOutOpen(&v.out, WAVE_MAPPER, &wave.format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        v.out = nullptr;
        return;
    }
    v.format = wave.format;
    v.header.lpData = reinterpret_cast<LPSTR>(const_cast<std::uint8_t*>(wave.samples));
    v.header.dwBufferLength = wave.size;
    if (waveOutPrepareHeader(v.out, &v.header, sizeof(v.header)) != MMSYSERR_NOERROR) return;
    if (loop) {
        v.header.dwFlags |= WHDR_BEGINLOOP | WHDR_ENDLOOP;
        v.header.dwLoops = 0xFFFFFFFF;
    }
    waveOutWrite(v.out, &v.header, sizeof(v.header));
}

}  // namespace fcop

#include "platform/sound.h"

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
    for (Voice& v : voices_) {
        if (!v.out) continue;
        waveOutReset(v.out);
        if (v.header.dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(v.out, &v.header, sizeof(v.header));
        waveOutClose(v.out);
    }
}

void Voices::play(const std::vector<std::uint8_t>& wav, int key, int most) {
    Wave wave;
    if (silent_ || !parse_wave(wav, wave)) return;
    Voice* free = nullptr;
    int playing = 0;
    for (Voice& v : voices_) {
        const bool busy = (v.header.dwFlags & WHDR_PREPARED) && !(v.header.dwFlags & WHDR_DONE);
        if (busy && v.key == key) ++playing;
        if (!busy && !free) free = &v;
    }
    if (!free || playing >= most) return;
    Voice& v = *free;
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
    v.key = key;
    v.header.lpData = reinterpret_cast<LPSTR>(const_cast<std::uint8_t*>(wave.samples));
    v.header.dwBufferLength = wave.size;
    if (waveOutPrepareHeader(v.out, &v.header, sizeof(v.header)) == MMSYSERR_NOERROR)
        waveOutWrite(v.out, &v.header, sizeof(v.header));
}

}  // namespace fcop

#include "platform/sound.h"

#include <mmsystem.h>

namespace fcop {
namespace {

// Resource id by menu sound.
constexpr int kIds[9] = {154, 157, 161, 155, 156, 162, 159, 154, 160};

}  // namespace

MenuSounds::MenuSounds(const std::wstring& exe)
    : module_(LoadLibraryExW(exe.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE)) {}

MenuSounds::~MenuSounds() {
    PlaySoundW(nullptr, nullptr, 0);
    if (module_) FreeLibrary(module_);
}

void MenuSounds::play(int sound) {
    if (has(sound)) PlaySoundW(MAKEINTRESOURCEW(kIds[sound]), module_, SND_RESOURCE | SND_ASYNC | SND_NODEFAULT);
}

bool MenuSounds::has(int sound) const {
    return module_ && sound >= 0 && sound < 9 && FindResourceW(module_, MAKEINTRESOURCEW(kIds[sound]), L"WAVE");
}

}  // namespace fcop

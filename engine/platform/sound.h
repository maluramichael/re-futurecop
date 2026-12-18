#pragma once
#include <windows.h>

#include <string>

namespace fcop {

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
    HMODULE module_ = nullptr;
};

}  // namespace fcop

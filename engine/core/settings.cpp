#include "core/settings.h"

#include <windows.h>

#include <cstdio>
#include <cwchar>

namespace fcop {
namespace {

constexpr wchar_t kSection[] = L"futurecop";

constexpr char kDefaults[] =
    "; re-futurecop. Command line switches go before these values.\r\n"
    "[futurecop]\r\n"
    "; 1: straight to the menu, 0: legal notice, logo and intro film as in the original\r\n"
    "skip_intro=1\r\n"
    "; window or borderless (Alt+Enter toggles while running)\r\n"
    "window=window\r\n"
    "; window size, 0: the largest whole multiple of 640x480 that fits the screen\r\n"
    "width=0\r\n"
    "height=0\r\n"
    "; 1: scale by whole numbers only\r\n"
    "integer_scale=0\r\n"
    "; blur or black\r\n"
    "borders=blur\r\n"
    "; modern (W A S D) or original (number pad)\r\n"
    "controls=modern\r\n";

}  // namespace

Settings load_settings(const std::wstring& path) {
    Settings s;
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        if (FILE* f = _wfopen(path.c_str(), L"wb")) {
            std::fputs(kDefaults, f);
            std::fclose(f);
        }
        return s;
    }
    const auto number = [&](const wchar_t* key, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(kSection, key, fallback, path.c_str()));
    };
    const auto word = [&](const wchar_t* key, const wchar_t* value) {
        wchar_t out[32] = {};
        GetPrivateProfileStringW(kSection, key, L"", out, 32, path.c_str());
        return _wcsicmp(out, value) == 0;
    };
    s.skip_intro = number(L"skip_intro", 1) != 0;
    s.integer_scale = number(L"integer_scale", 0) != 0;
    s.width = number(L"width", 0);
    s.height = number(L"height", 0);
    s.fullscreen = word(L"window", L"borderless");
    s.blur_borders = !word(L"borders", L"black");
    s.original_controls = word(L"controls", L"original");
    return s;
}

}  // namespace fcop

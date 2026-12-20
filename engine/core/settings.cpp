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
    "; folder with the game data (the CD or an installation), empty: the folder of futurecop.exe\r\n"
    "data=\r\n"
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
    "controls=modern\r\n"
    "; more switches the launcher starts the game with, for developers (docs/architecture.md)\r\n"
    "launcher_args=\r\n";

bool exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool write_defaults(const std::wstring& path) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    const bool ok = std::fputs(kDefaults, f) >= 0;
    return std::fclose(f) == 0 && ok;
}

std::wstring text(const std::wstring& path, const wchar_t* key) {
    wchar_t out[1024] = {};
    GetPrivateProfileStringW(kSection, key, L"", out, 1024, path.c_str());
    return out;
}

}  // namespace

Settings load_settings(const std::wstring& path) {
    Settings s;
    if (!exists(path)) {
        write_defaults(path);
        return s;
    }
    const auto number = [&](const wchar_t* key, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(kSection, key, fallback, path.c_str()));
    };
    const auto word = [&](const wchar_t* key, const wchar_t* value) {
        return _wcsicmp(text(path, key).c_str(), value) == 0;
    };
    s.data = text(path, L"data");
    s.launcher_args = text(path, L"launcher_args");
    s.skip_intro = number(L"skip_intro", 1) != 0;
    s.integer_scale = number(L"integer_scale", 0) != 0;
    s.width = number(L"width", 0);
    s.height = number(L"height", 0);
    s.fullscreen = word(L"window", L"borderless");
    s.blur_borders = !word(L"borders", L"black");
    s.original_controls = word(L"controls", L"original");
    return s;
}

bool save_settings(const std::wstring& path, const Settings& s) {
    if (!exists(path) && !write_defaults(path)) return false;
    bool ok = true;
    const auto put = [&](const wchar_t* key, const std::wstring& value) {
        ok = WritePrivateProfileStringW(kSection, key, value.c_str(), path.c_str()) && ok;
    };
    // ponytail: the file is ANSI, a data folder outside the system code page is not representable.
    put(L"data", s.data);
    put(L"skip_intro", s.skip_intro ? L"1" : L"0");
    put(L"window", s.fullscreen ? L"borderless" : L"window");
    put(L"width", std::to_wstring(s.width));
    put(L"height", std::to_wstring(s.height));
    put(L"integer_scale", s.integer_scale ? L"1" : L"0");
    put(L"borders", s.blur_borders ? L"blur" : L"black");
    put(L"controls", s.original_controls ? L"original" : L"modern");
    put(L"launcher_args", s.launcher_args);
    return ok;
}

std::wstring data_folder(const std::wstring& path) {
    return text(path, L"data");
}

}  // namespace fcop

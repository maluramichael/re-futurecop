// futurecop.exe [-data <folder>] [-shot <file.bmp>] [-background] [-quit]
//   -data        folder with the game data, default: the folder of the exe
//   -shot        write the first picture to a BMP and end (implies -background)
//   -background  window off all screens, no focus, no message boxes
//   -quit        end after the first picture
// Exit codes: 0 ok, 1 game data unusable, 2 window, renderer or output failed.
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

#include "core/background.h"
#include "data/game_data.h"
#include "platform/window.h"
#include "re/log.h"

namespace {

std::string utf8(const std::wstring& text) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, out.data(), n, nullptr, nullptr);
    return out;
}

int fail(int code, const std::wstring& message) {
    re::log_line("%s", utf8(message).c_str());
    std::fprintf(stderr, "%s\n", utf8(message).c_str());
    if (!fcop::background_mode()) MessageBoxW(nullptr, message.c_str(), L"re-futurecop", MB_OK | MB_ICONERROR);
    return code;
}

std::wstring exe_folder() {
    wchar_t path[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring full(path, n);
    return full.substr(0, full.find_last_of(L'\\'));
}

// Vista and later scale windows of programs that do not opt in; XP has no such function.
void set_dpi_aware() {
    using Fn = BOOL(WINAPI*)();
    const auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware"));
    if (fn) fn();
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    std::wstring data = exe_folder(), shot;
    bool quit = false, background = false;
    for (int i = 1; i < __argc; ++i) {
        const std::wstring arg = __wargv[i];
        if (arg == L"-data" && i + 1 < __argc) {
            data = __wargv[++i];
        } else if (arg == L"-shot" && i + 1 < __argc) {
            shot = __wargv[++i];
            background = quit = true;
        } else if (arg == L"-background") {
            background = true;
        } else if (arg == L"-quit") {
            quit = true;
        } else {
            return fail(2, L"Unknown option: " + arg);
        }
    }
    if (background) _wputenv_s(L"FUTURECOP_BACKGROUND", L"1");
    set_dpi_aware();

    const fcop::GameData game = fcop::find_game_data(data);
    if (!game.error.empty()) return fail(1, game.error);
    const std::wstring picture_path = game.root + L"\\missions\\Load.BMP";
    fcop::Image picture;
    if (!fcop::load_bmp(picture_path, picture)) return fail(1, L"Cannot read " + picture_path);

    try {
        fcop::Window window(L"Future Cop: L.A.P.D.", picture.width, picture.height, picture);
        if (!shot.empty()) {
            fcop::Image frame;
            if (!window.capture(frame) || !fcop::save_bmp(shot, frame)) return fail(2, L"Cannot write " + shot);
        }
        while (window.pump()) {
            window.present();
            if (quit) break;
            Sleep(15);
        }
    } catch (const std::exception& e) {
        const std::string what = e.what();
        return fail(2, std::wstring(what.begin(), what.end()));
    }
    return 0;
}

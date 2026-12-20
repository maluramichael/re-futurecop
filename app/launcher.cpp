// re-futurecop-launcher.exe: the settings of futurecop.ini with a button that starts the game next to it.
//   -background      dialog off all screens, no focus (tests)
//   -shot <file.bmp> save a picture of the dialog and end (implies -background)
//   -quit            end at once (implies -background)
// Exit codes: 0 ok, 2 dialog, picture, ini or start of the game failed.
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

#include <string>
#include <vector>

#include "core/background.h"
#include "core/settings.h"
#include "gfx/image.h"
#include "re/background.h"
#include "settings_dialog.h"

namespace {

std::wstring exe_folder() {
    wchar_t path[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring full(path, n);
    return full.substr(0, full.find_last_of(L'\\'));
}

int fail(const std::wstring& message) {
    if (!fcop::background_mode()) MessageBoxW(nullptr, message.c_str(), L"re-futurecop", MB_OK | MB_ICONERROR);
    return 2;
}

// Client area through PrintWindow, so it does not matter whether the window is on a screen.
bool save_picture(HWND dlg, const std::wstring& path) {
    RECT client = {};
    GetClientRect(dlg, &client);
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = client.right;
    info.bmiHeader.biHeight = -client.bottom;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    const HDC memory = CreateCompatibleDC(nullptr);
    const HBITMAP bitmap = CreateDIBSection(memory, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    bool ok = bitmap != nullptr;
    if (ok) {
        const HGDIOBJ old = SelectObject(memory, bitmap);
        ok = PrintWindow(dlg, memory, PW_CLIENTONLY) != FALSE;
        GdiFlush();
        const auto* pixels = static_cast<const uint32_t*>(bits);
        const fcop::Image image{
            client.right, client.bottom,
            std::vector<uint32_t>(pixels, pixels + static_cast<size_t>(client.right) * client.bottom)};
        wchar_t full[MAX_PATH] = {};
        GetFullPathNameW(path.c_str(), MAX_PATH, full, nullptr);
        ok = ok && fcop::save_bmp(full, image);
        SelectObject(memory, old);
        DeleteObject(bitmap);
    }
    DeleteDC(memory);
    return ok;
}

bool start_game(const std::wstring& folder, const std::wstring& args) {
    std::wstring line = L"\"" + folder + L"\\futurecop.exe\" " + args;
    std::vector<wchar_t> buffer(line.begin(), line.end());
    buffer.push_back(0);
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(nullptr, buffer.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &startup,
                        &process))
        return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

int run() {
    std::wstring shot;
    bool quit = false;
    for (int i = 1; i < __argc; ++i) {
        const std::wstring arg = __wargv[i];
        if (arg == L"-shot" && i + 1 < __argc) {
            shot = __wargv[++i];
        } else if (arg == L"-quit") {
            quit = true;
        } else if (arg != L"-background") {
            return fail(L"Unknown option: " + arg);
        }
        _wputenv_s(L"FUTURECOP_BACKGROUND", L"1");
    }
    const std::wstring folder = exe_folder(), ini = folder + L"\\futurecop.ini";
    fcop::SettingsDialog state;
    state.settings = fcop::load_settings(ini);
    state.exe_folder = folder;
    state.launcher = true;
    const HWND dlg = fcop::create_settings_dialog(nullptr, state);
    if (!dlg) return fail(L"The window cannot be created.");
    for (const int big : {0, 1})
        SendMessageW(dlg, WM_SETICON, big,
                     reinterpret_cast<LPARAM>(LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1))));
    if (fcop::background_mode()) {
        // Not ShowWindow: Windows replaces the first one by what the caller asked for at start.
        SetWindowPos(dlg, HWND_BOTTOM, re::kBackgroundPos, re::kBackgroundPos, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        UpdateWindow(dlg);
        const bool ok = shot.empty() || save_picture(dlg, shot);
        DestroyWindow(dlg);
        return ok ? 0 : 2;
    }
    fcop::run_settings_dialog(dlg, nullptr);
    if (state.result == fcop::DialogResult::Cancel) return 0;
    if (!fcop::save_settings(ini, state.settings)) return fail(L"Cannot write " + ini);
    if (state.result == fcop::DialogResult::Play && !start_game(folder, state.settings.launcher_args))
        return fail(L"Cannot start " + folder + L"\\futurecop.exe");
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    // Vista and later scale windows of programs that do not opt in; XP has no such function.
    using Fn = BOOL(WINAPI*)();
    if (const auto aware = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware")))
        aware();
    CoInitialize(nullptr);
    const int code = run();
    CoUninitialize();
    return code;
}

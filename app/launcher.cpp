// re-futurecop-launcher.exe: the settings of futurecop.ini with a button that starts the game next to it.
//   -background      dialog off all screens, no focus (tests)
//   -shot <file.bmp> save a picture of the dialog and end (implies -background)
//   -quit            end at once (implies -background)
//   -play            press Play, wait for the game and end with its exit code, its messages go to stderr (implies
//                    -background; the whole run without a player, tools/slice.ps1)
// Exit codes: 0 ok, 2 dialog, picture, ini or start of the game failed, 3 -play without usable game data.
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

#include <string>
#include <vector>

#include "core/background.h"
#include "core/settings.h"
#include "dialog.h"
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

// code set: waits for the game, which gets the launcher's stderr, and returns its exit code there.
bool start_game(const std::wstring& folder, const std::wstring& args, DWORD* code) {
    std::wstring line = L"\"" + folder + L"\\futurecop.exe\" " + args;
    std::vector<wchar_t> buffer(line.begin(), line.end());
    buffer.push_back(0);
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    if (code) {
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdOutput = startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    }
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(nullptr, buffer.data(), nullptr, nullptr, code != nullptr, 0, nullptr, folder.c_str(), &startup,
                        &process))
        return false;
    CloseHandle(process.hThread);
    if (code) {
        WaitForSingleObject(process.hProcess, INFINITE);
        GetExitCodeProcess(process.hProcess, code);
    }
    CloseHandle(process.hProcess);
    return true;
}

int run() {
    std::wstring shot;
    bool play = false;
    for (int i = 1; i < __argc; ++i) {
        const std::wstring arg = __wargv[i];
        if (arg == L"-shot" && i + 1 < __argc) {
            shot = __wargv[++i];
        } else if (arg == L"-play") {
            play = true;
        } else if (arg != L"-background" && arg != L"-quit") {  // the unseen window ends at once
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
    fcop::set_own_icon(dlg);
    if (play) {
        SendMessageW(dlg, WM_COMMAND, IDOK, 0);  // the button itself: without game data it does nothing
        if (state.result != fcop::DialogResult::Play) return 3;
    } else {
        if (fcop::background_mode()) return fcop::run_dialog_unseen(dlg, shot) ? 0 : 2;
        fcop::run_dialog(dlg, nullptr);
        if (state.result == fcop::DialogResult::Cancel) return 0;
    }
    if (!fcop::save_settings(ini, state.settings)) return fail(L"Cannot write " + ini);
    DWORD code = 0;
    if (state.result == fcop::DialogResult::Play &&
        !start_game(folder, state.settings.launcher_args, play ? &code : nullptr))
        return fail(L"Cannot start " + folder + L"\\futurecop.exe");
    return static_cast<int>(code);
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

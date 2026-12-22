#include "system.h"

#include <objbase.h>

#include <cstdlib>

#include "dialog.h"
#include "settings_dialog.h"

namespace {

constexpr wchar_t kTitle[] = L"re-futurecop";

}  // namespace

void show_message(const fcop::Window* owner, const std::wstring& text, bool error) {
    MessageBoxW(owner ? owner->handle() : nullptr, text.c_str(), kTitle,
                MB_OK | (error ? MB_ICONERROR : MB_ICONINFORMATION));
}

bool ask(const fcop::Window& owner, const std::wstring& question) {
    return MessageBoxW(owner.handle(), question.c_str(), kTitle, MB_YESNO | MB_ICONQUESTION) == IDYES;
}

bool edit_settings(const fcop::Window& owner, fcop::Settings& settings, const std::wstring& /*ini*/) {
    fcop::SettingsDialog state;
    state.settings = settings;
    state.exe_folder = fcop::exe_folder();
    const HWND dlg = fcop::create_settings_dialog(owner.handle(), state);
    if (!dlg) return false;
    fcop::run_dialog(dlg, owner.handle());
    if (state.result == fcop::DialogResult::Cancel) return false;
    settings = state.settings;
    return true;
}

SIZE largest_window() {
    RECT work = {}, frame = {0, 0, 0, 0};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, FALSE);
    return {(work.right - work.left) - (frame.right - frame.left),
            (work.bottom - work.top) - (frame.bottom - frame.top)};
}

// Vista and later scale windows of programs that do not opt in; XP has no such function.
void set_dpi_aware() {
    using Fn = BOOL(WINAPI*)();
    const auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware"));
    if (fn) fn();
}

bool start_media() {
    return SUCCEEDED(CoInitialize(nullptr));
}

void stop_media() {
    CoUninitialize();
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    return run_program(std::vector<std::wstring>(__wargv + 1, __wargv + __argc));
}

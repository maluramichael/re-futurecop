// re-futurecop-setup.exe: installs re-futurecop for the current user, without admin rights (docs/installer.md).
//   re-futurecop-setup.exe                                window: choose the game data, Install, Uninstall
//   re-futurecop-setup.exe /S /game <folder> [/desktop]   install without a window
//   re-futurecop-setup.exe /S /uninstall                  uninstall without a window
// Exit codes: 0 ok, 1 failed, 3 no game data in the folder.
// For tests: /testroot <folder> puts program, Start menu and desktop below it and the Apps entry under
// HKCU\Software\re-futurecop-test; -background, -shot <file.bmp> and -quit for the window. The log is
// %TEMP%\re-futurecop-setup.log.
// Layout taken over from the setups of the sibling projects (own code of the same author).
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cstdio>
#include <string>
#include <vector>

#include "core/background.h"
#include "core/settings.h"
#include "data/game_data.h"
#include "dialog.h"
#include "setup_ids.h"

namespace {

constexpr wchar_t kTitle[] = L"re-futurecop Setup";
constexpr wchar_t kGame[] = L"futurecop.exe";
constexpr wchar_t kLauncher[] = L"re-futurecop-launcher.exe";
constexpr wchar_t kSetup[] = L"re-futurecop-setup.exe";
constexpr wchar_t kLink[] = L"re-futurecop.lnk";
constexpr wchar_t kTestKey[] = L"Software\\re-futurecop-test";

// Everything the setup touches.
struct Layout {
    std::wstring install_dir, start_menu_dir, desktop_dir;
    std::wstring apps_key;        // below HKEY_CURRENT_USER
    std::wstring uninstall_args;  // added to UninstallString (test run: the same test folder)
};

struct Args {
    bool quiet = false, uninstall = false, desktop = false;
    std::wstring game, test_root, shot;
};

Layout g_layout;
std::wstring g_game;  // preset of the window
bool g_uninstalled = false;

std::wstring folder(int csidl) {
    wchar_t path[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, csidl | CSIDL_FLAG_CREATE, nullptr, SHGFP_TYPE_CURRENT, path))) return L"";
    return path;
}

Layout user_layout() {
    return {folder(CSIDL_LOCAL_APPDATA) + L"\\Programs\\re-futurecop", folder(CSIDL_PROGRAMS) + L"\\re-futurecop",
            folder(CSIDL_DESKTOPDIRECTORY), L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\re-futurecop",
            L""};
}

Layout test_layout(const std::wstring& root) {
    return {root + L"\\app", root + L"\\startmenu\\re-futurecop", root + L"\\desktop",
            std::wstring(kTestKey) + L"\\Uninstall", L" /testroot \"" + root + L"\""};
}

std::wstring self_path() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return path;
}

bool exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool make_directory(const std::wstring& path) {
    return SHCreateDirectoryExW(nullptr, path.c_str(), nullptr) == ERROR_SUCCESS || exists(path);
}

bool running_from_copy() {
    return lstrcmpiW(self_path().c_str(), (g_layout.install_dir + L"\\" + kSetup).c_str()) == 0;
}

void note(const std::wstring& line) {
    wchar_t temp[MAX_PATH] = {};
    if (!GetTempPathW(MAX_PATH, temp)) return;
    FILE* f = _wfopen((std::wstring(temp) + L"re-futurecop-setup.log").c_str(), L"a, ccs=UTF-8");
    if (!f) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::fwprintf(f, L"%04u-%02u-%02u %02u:%02u:%02u %ls\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
                  line.c_str());
    std::fclose(f);
}

// Messages only outside background mode, always into the log.
int tell(HWND owner, const std::wstring& text, UINT flags, int unattended) {
    note(text);
    return fcop::background_mode() ? unattended : MessageBoxW(owner, text.c_str(), kTitle, flags);
}

bool write_payload(int id, const std::wstring& path) {
    const HRSRC resource = FindResourceW(nullptr, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));  // RT_RCDATA
    const HGLOBAL handle = resource ? LoadResource(nullptr, resource) : nullptr;
    const void* data = handle ? LockResource(handle) : nullptr;
    if (!data) return false;
    const DWORD size = SizeofResource(nullptr, resource);
    const HANDLE file =
        CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(file, data, size, &written, nullptr) && written == size;
    CloseHandle(file);
    return ok;
}

bool make_link(const std::wstring& dir) {
    if (!make_directory(dir)) return false;
    IShellLinkW* link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                                reinterpret_cast<void**>(&link))))
        return false;
    link->SetPath((g_layout.install_dir + L"\\" + kLauncher).c_str());
    link->SetWorkingDirectory(g_layout.install_dir.c_str());
    link->SetDescription(L"Future Cop: L.A.P.D. (re-futurecop)");
    IPersistFile* file = nullptr;
    const bool ok = SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file))) &&
                    SUCCEEDED(file->Save((dir + L"\\" + kLink).c_str(), TRUE));
    if (file) file->Release();
    link->Release();
    return ok;
}

void set_value(HKEY key, const wchar_t* name, const std::wstring& value) {
    const DWORD bytes = (static_cast<DWORD>(value.size()) + 1) * 2;  // UTF-16 with the zero at the end
    RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()), bytes);
}

void set_number(HKEY key, const wchar_t* name, DWORD value) {
    RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(value));
}

// The game folder is only remembered in futurecop.ini, never changed. false with a message in error.
bool install(const std::wstring& game, bool desktop, std::wstring& error) {
    const std::wstring& dir = g_layout.install_dir;
    note(L"Installing to " + dir + L", game data " + game);
    if (!make_directory(dir)) {
        error = L"Could not create the folder " + dir + L".";
        return false;
    }
    if (!write_payload(IDR_GAME, dir + L"\\" + kGame) || !write_payload(IDR_LAUNCHER, dir + L"\\" + kLauncher)) {
        error = L"Could not write to " + dir + L". Is the game or the launcher still running?";
        return false;
    }
    if (!write_payload(IDR_LICENSE, dir + L"\\LICENSE.txt") || !write_payload(IDR_NOTICE, dir + L"\\NOTICE.txt") ||
        !write_payload(IDR_FONT_LICENSE, dir + L"\\OFL.txt")) {
        error = L"Could not write the license files to " + dir + L".";
        return false;
    }
    const std::wstring ini = dir + L"\\futurecop.ini";
    fcop::Settings settings = fcop::load_settings(ini);
    settings.data = game;
    if (!fcop::save_settings(ini, settings)) {
        error = L"Could not write " + ini + L".";
        return false;
    }
    // A copy of the setup to uninstall with. Running from it, it stays.
    if (!running_from_copy() && !CopyFileW(self_path().c_str(), (dir + L"\\" + kSetup).c_str(), FALSE)) {
        error = L"Could not copy the setup to " + dir + L".";
        return false;
    }
    if (!make_link(g_layout.start_menu_dir) || (desktop && !make_link(g_layout.desktop_dir))) {
        error = L"Could not create the shortcut.";
        return false;
    }
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, g_layout.apps_key.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &key,
                        nullptr) != ERROR_SUCCESS) {
        error = L"Could not write the Apps entry.";
        return false;
    }
    const std::wstring remove = L"\"" + dir + L"\\" + kSetup + L"\"";
    set_value(key, L"DisplayName", L"re-futurecop");
    set_value(key, L"DisplayVersion", std::wstring(TEXT(FUTURECOP_VERSION)));
    set_value(key, L"Publisher", L"re-futurecop");
    set_value(key, L"DisplayIcon", dir + L"\\" + kGame);
    set_value(key, L"InstallLocation", dir);
    set_value(key, L"UninstallString", remove + L" /uninstall" + g_layout.uninstall_args);
    set_value(key, L"QuietUninstallString", remove + L" /S /uninstall" + g_layout.uninstall_args);
    set_number(key, L"NoModify", 1);
    set_number(key, L"NoRepair", 1);
    RegCloseKey(key);
    note(L"Installed");
    return true;
}

// futurecop.ini and the saved game stay, then the folder stays too.
bool uninstall(std::wstring& error) {
    const std::wstring& dir = g_layout.install_dir;
    note(L"Uninstalling from " + dir);
    for (const wchar_t* name : {kGame, kLauncher}) {
        const std::wstring exe = dir + L"\\" + name;
        if (exists(exe) && !DeleteFileW(exe.c_str())) {
            error = L"Could not remove " + exe + L". Is the game or the launcher still running?";
            return false;
        }
    }
    for (const wchar_t* name : {L"LICENSE.txt", L"NOTICE.txt", L"OFL.txt"}) DeleteFileW((dir + L"\\" + name).c_str());
    DeleteFileW((g_layout.start_menu_dir + L"\\" + kLink).c_str());
    RemoveDirectoryW(g_layout.start_menu_dir.c_str());
    DeleteFileW((g_layout.desktop_dir + L"\\" + kLink).c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER, g_layout.apps_key.c_str());
    if (!g_layout.uninstall_args.empty()) RegDeleteKeyW(HKEY_CURRENT_USER, kTestKey);  // only when empty
    if (!running_from_copy()) {
        DeleteFileW((dir + L"\\" + kSetup).c_str());
        RemoveDirectoryW(dir.c_str());
    }
    g_uninstalled = true;
    note(L"Uninstalled");
    return true;
}

// A running program cannot delete itself: cmd waits a moment, deletes the copy and the folder if it is empty.
// Call last, after every message box.
void remove_own_copy() {
    if (!running_from_copy()) return;
    const std::wstring line = L"cmd.exe /c ping -n 3 127.0.0.1 >nul & del /f /q \"" + g_layout.install_dir + L"\\" +
                              kSetup + L"\" & rd \"" + g_layout.install_dir + L"\"";
    std::vector<wchar_t> buffer(line.begin(), line.end());
    buffer.push_back(0);
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    // Working folder outside of the install folder, else cmd holds it.
    wchar_t system[MAX_PATH] = {};
    GetSystemDirectoryW(system, MAX_PATH);
    if (CreateProcessW(nullptr, buffer.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, system, &startup,
                       &process)) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
}

// The folder an earlier install remembered, else a drive with the CD.
std::wstring find_game_folder() {
    std::wstring earlier = fcop::data_folder(g_layout.install_dir + L"\\futurecop.ini");
    if (!earlier.empty()) return earlier;
    const DWORD drives = GetLogicalDrives();
    for (int i = 2; i < 26; ++i) {  // from C:, floppy drives stay quiet
        if (!(drives & (1u << i))) continue;
        const std::wstring root = {static_cast<wchar_t>(L'A' + i), L':'};
        if (exists(root + L"\\FCopLAPD\\missions")) return root + L"\\";
    }
    return L"";
}

std::wstring dialog_game(HWND dlg) {
    wchar_t text[MAX_PATH] = {};
    GetDlgItemTextW(dlg, IDC_GAME, text, MAX_PATH);
    return text;
}

bool usable(const std::wstring& game) {
    return !game.empty() && fcop::find_game_data(game).error.empty();
}

void refresh(HWND dlg) {
    const std::wstring game = dialog_game(dlg);
    const bool ok = usable(game);
    SetDlgItemTextW(dlg, IDC_STATUS,
                    ok             ? L"Game data found. Ready to install."
                    : game.empty() ? L"Insert the CD or choose the folder of your installation."
                                   : L"No usable game data in this folder (FCopLAPD\\missions is needed).");
    EnableWindow(GetDlgItem(dlg, IDOK), ok);
    EnableWindow(GetDlgItem(dlg, IDC_UNINSTALL), exists(g_layout.install_dir + L"\\" + kGame));
}

void on_install(HWND dlg) {
    const std::wstring game = dialog_game(dlg);
    if (!usable(game)) return;  // Enter reaches a disabled default button
    std::wstring error;
    if (!install(game, IsDlgButtonChecked(dlg, IDC_DESKTOP) == BST_CHECKED, error)) {
        tell(dlg, error, MB_OK | MB_ICONERROR, IDOK);
        return;
    }
    refresh(dlg);
    const std::wstring done = std::wstring(L"re-futurecop " TEXT(FUTURECOP_VERSION)) +
                              L" is installed. Start it from the Start menu (re-futurecop).\n\nOpen the launcher now?";
    if (tell(dlg, done, MB_YESNO | MB_ICONINFORMATION, IDNO) == IDYES) {
        ShellExecuteW(dlg, nullptr, (g_layout.install_dir + L"\\" + kLauncher).c_str(), nullptr,
                      g_layout.install_dir.c_str(), SW_SHOWNORMAL);
        DestroyWindow(dlg);
    }
}

// dlg is nullptr when Windows settings start the uninstall.
void on_uninstall(HWND dlg) {
    const std::wstring question = L"Remove re-futurecop? Your settings and saved game in " + g_layout.install_dir +
                                  L" are kept.\n\nThe original game is not touched.";
    if (tell(dlg, question, MB_YESNO | MB_ICONQUESTION, IDNO) != IDYES) return;
    std::wstring error;
    if (!uninstall(error)) {
        tell(dlg, error, MB_OK | MB_ICONERROR, IDOK);
        return;
    }
    tell(dlg, L"re-futurecop has been removed.", MB_OK | MB_ICONINFORMATION, IDOK);
    if (dlg) DestroyWindow(dlg);
}

INT_PTR CALLBACK proc(HWND dlg, UINT message, WPARAM wp, LPARAM) {
    if (message == WM_INITDIALOG) {
        fcop::set_own_icon(dlg);
        SetDlgItemTextW(dlg, IDC_GAME, (g_game.empty() ? find_game_folder() : g_game).c_str());
        SetDlgItemTextW(dlg, IDC_TARGET,
                        (L"Installs for you only, without admin rights, to " + g_layout.install_dir).c_str());
        CheckDlgButton(dlg, IDC_DESKTOP, BST_CHECKED);
        refresh(dlg);
        return FALSE;  // no focus: background runs must not take it, Windows gives it on activation
    }
    if (message != WM_COMMAND) return FALSE;
    const int id = LOWORD(wp);
    if (id == IDC_GAME && HIWORD(wp) == EN_CHANGE) {
        refresh(dlg);
    } else if (id == IDC_BROWSE) {
        std::wstring path;
        if (fcop::browse_folder(dlg, L"Choose your Future Cop CD or installation", path))
            SetDlgItemTextW(dlg, IDC_GAME, path.c_str());
    } else if (id == IDOK) {
        on_install(dlg);
    } else if (id == IDC_UNINSTALL) {
        on_uninstall(dlg);
    } else if (id == IDCANCEL) {
        DestroyWindow(dlg);
    } else {
        return FALSE;
    }
    return TRUE;
}

bool parse(Args& a) {
    for (int i = 1; i < __argc; ++i) {
        const wchar_t* s = __wargv[i];
        const bool more = i + 1 < __argc;
        if (lstrcmpiW(s, L"/S") == 0)
            a.quiet = true;
        else if (lstrcmpiW(s, L"/uninstall") == 0)
            a.uninstall = true;
        else if (lstrcmpiW(s, L"/desktop") == 0)
            a.desktop = true;
        else if (lstrcmpiW(s, L"/game") == 0 && more)
            a.game = __wargv[++i];
        else if (lstrcmpiW(s, L"/testroot") == 0 && more)
            a.test_root = __wargv[++i];
        else if (lstrcmpiW(s, L"-shot") == 0 && more)
            a.shot = __wargv[++i];
        else if (lstrcmpiW(s, L"-background") != 0 && lstrcmpiW(s, L"-quit") != 0)  // the unseen window ends at once
            return false;
        if (s[0] == L'-') _wputenv_s(L"FUTURECOP_BACKGROUND", L"1");
    }
    return true;
}

int run() {
    Args args;
    if (!parse(args)) {
        tell(nullptr, L"Unknown option.", MB_OK | MB_ICONERROR, IDOK);
        return 1;
    }
    g_layout = args.test_root.empty() ? user_layout() : test_layout(args.test_root);
    g_game = args.game;
    note(L"re-futurecop-setup " TEXT(FUTURECOP_VERSION) L" started");
    int code = 0;
    std::wstring error;
    if (args.quiet) {
        if (args.uninstall) {
            code = uninstall(error) ? 0 : 1;
        } else if (!usable(args.game)) {
            note(L"No game data in " + args.game);
            code = 3;
        } else {
            code = install(args.game, args.desktop, error) ? 0 : 1;
        }
        if (!error.empty()) note(L"Error: " + error);
    } else if (args.uninstall) {
        on_uninstall(nullptr);  // the Uninstall button of the Windows settings
    } else {
        const HWND dlg = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETUP), nullptr, proc, 0);
        if (!dlg)
            code = 1;
        else if (fcop::background_mode())
            code = fcop::run_dialog_unseen(dlg, args.shot) ? 0 : 1;
        else
            fcop::run_dialog(dlg, nullptr);
    }
    note(L"Done, exit code " + std::to_wstring(code));
    if (g_uninstalled) remove_own_copy();
    return code;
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

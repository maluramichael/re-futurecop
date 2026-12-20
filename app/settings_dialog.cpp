#include "settings_dialog.h"

#include <commctrl.h>
#include <objbase.h>
#include <shlobj.h>

#include <cwchar>

#include "data/game_data.h"
#include "settings_ids.h"

// Common controls 6 for the look of the system; the linker adds asInvoker by itself.
#pragma comment(linker, \
                "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' \
version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace fcop {
namespace {

// 0x0 is "Automatic".
constexpr int kSizes[][2] = {{0, 0}, {640, 480}, {960, 720}, {1280, 960}, {1440, 1080}, {1600, 1200}, {1920, 1440}};

std::wstring item_text(HWND dlg, int id) {
    wchar_t text[1024] = {};
    GetDlgItemTextW(dlg, id, text, 1024);
    return text;
}

void add_size(HWND combo, int width, int height, bool selected) {
    const std::wstring label =
        width && height ? std::to_wstring(width) + L" x " + std::to_wstring(height) : L"Automatic";
    const LRESULT at = SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
    SendMessageW(combo, CB_SETITEMDATA, at, MAKELPARAM(width, height));
    if (selected) SendMessageW(combo, CB_SETCURSEL, at, 0);
}

void check_data(HWND dlg, const SettingsDialog& state) {
    const std::wstring folder = item_text(dlg, IDC_DATA);
    const GameData game = find_game_data(folder.empty() ? state.exe_folder : folder);
    const std::wstring status = game.error.empty() ? L"Game data found: " + game.root
                                : folder.empty()   ? L"Choose the folder of your CD or installation."
                                                   : L"No usable game data in this folder.";
    SetDlgItemTextW(dlg, IDC_STATUS, status.c_str());
    if (state.launcher) EnableWindow(GetDlgItem(dlg, IDOK), game.error.empty());
}

void fill(HWND dlg, const SettingsDialog& state) {
    const Settings& s = state.settings;
    SetDlgItemTextW(dlg, IDC_DATA, s.data.c_str());
    CheckDlgButton(dlg, IDC_FULLSCREEN, s.fullscreen);
    CheckDlgButton(dlg, IDC_INTEGER, s.integer_scale);
    CheckDlgButton(dlg, IDC_BLUR, s.blur_borders);
    CheckDlgButton(dlg, IDC_SKIPINTRO, s.skip_intro);
    SetDlgItemTextW(dlg, IDC_ARGS, s.launcher_args.c_str());

    const HWND size = GetDlgItem(dlg, IDC_WINSIZE);
    bool listed = false;
    for (const auto& [w, h] : kSizes) {
        const bool here = w == s.width && h == s.height;
        add_size(size, w, h, here);
        listed = listed || here;
    }
    // A size written into the file by hand stays selectable.
    if (!listed) add_size(size, s.width, s.height, true);

    const HWND controls = GetDlgItem(dlg, IDC_CONTROLS);
    for (const wchar_t* name : {L"Modern (W A S D)", L"Original (number pad)"})
        SendMessageW(controls, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
    SendMessageW(controls, CB_SETCURSEL, s.original_controls ? 1 : 0, 0);

    if (state.launcher) {
        SetDlgItemTextW(dlg, IDOK, L"Play");
    } else {
        SetWindowTextW(dlg, L"Preferences");
        SetDlgItemTextW(dlg, IDC_NOTE, L"Data folder and window settings take effect at the next start.");
        for (const int id : {IDC_ARGS_LABEL, IDC_ARGS, IDC_SAVE}) ShowWindow(GetDlgItem(dlg, id), SW_HIDE);
    }
    check_data(dlg, state);
}

void browse(HWND dlg) {
    BROWSEINFOW info = {};
    info.hwndOwner = dlg;
    info.lpszTitle = L"Choose your Future Cop CD or installation";
    info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON;
    PIDLIST_ABSOLUTE picked = SHBrowseForFolderW(&info);
    if (!picked) return;
    wchar_t path[MAX_PATH] = {};
    if (SHGetPathFromIDListW(picked, path)) SetDlgItemTextW(dlg, IDC_DATA, path);
    CoTaskMemFree(picked);
}

INT_PTR CALLBACK proc(HWND dlg, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_INITDIALOG) {
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        fill(dlg, *reinterpret_cast<SettingsDialog*>(lp));
        return FALSE;  // no focus: background runs must not take it, Windows gives it on activation
    }
    auto* state = reinterpret_cast<SettingsDialog*>(GetWindowLongPtrW(dlg, DWLP_USER));
    if (message != WM_COMMAND || !state) return FALSE;
    const int id = LOWORD(wp);
    if (id == IDC_DATA && HIWORD(wp) == EN_CHANGE) {
        check_data(dlg, *state);
    } else if (id == IDC_BROWSE) {
        browse(dlg);
    } else if (id == IDOK || id == IDC_SAVE || id == IDCANCEL) {
        // Enter reaches a disabled default button: without game data there is nothing to play.
        if (id == IDOK && !IsWindowEnabled(GetDlgItem(dlg, IDOK))) return TRUE;
        if (id != IDCANCEL) read_settings_dialog(dlg, state->settings);
        state->result = id == IDCANCEL                  ? DialogResult::Cancel
                        : id == IDOK && state->launcher ? DialogResult::Play
                                                        : DialogResult::Save;
        DestroyWindow(dlg);
    } else {
        return FALSE;
    }
    return TRUE;
}

}  // namespace

HWND create_settings_dialog(HWND owner, SettingsDialog& state) {
    INITCOMMONCONTROLSEX classes = {sizeof(classes), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&classes);
    state.result = DialogResult::Cancel;
    return CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), owner, proc,
                              reinterpret_cast<LPARAM>(&state));
}

void read_settings_dialog(HWND dlg, Settings& s) {
    s.data = item_text(dlg, IDC_DATA);
    s.fullscreen = IsDlgButtonChecked(dlg, IDC_FULLSCREEN) == BST_CHECKED;
    s.integer_scale = IsDlgButtonChecked(dlg, IDC_INTEGER) == BST_CHECKED;
    s.blur_borders = IsDlgButtonChecked(dlg, IDC_BLUR) == BST_CHECKED;
    s.skip_intro = IsDlgButtonChecked(dlg, IDC_SKIPINTRO) == BST_CHECKED;
    s.launcher_args = item_text(dlg, IDC_ARGS);
    s.original_controls = SendDlgItemMessageW(dlg, IDC_CONTROLS, CB_GETCURSEL, 0, 0) == 1;
    const LRESULT at = SendDlgItemMessageW(dlg, IDC_WINSIZE, CB_GETCURSEL, 0, 0);
    const LPARAM size = SendDlgItemMessageW(dlg, IDC_WINSIZE, CB_GETITEMDATA, at, 0);
    s.width = LOWORD(size);
    s.height = HIWORD(size);
}

void run_settings_dialog(HWND dlg, HWND owner) {
    if (owner) EnableWindow(owner, FALSE);
    ShowWindow(dlg, SW_SHOWNORMAL);
    SetFocus(GetDlgItem(dlg, IDOK));
    MSG message;
    while (IsWindow(dlg)) {
        const BOOL got = GetMessageW(&message, nullptr, 0, 0);
        if (got <= 0) {
            if (got == 0) PostQuitMessage(static_cast<int>(message.wParam));  // the program's loop ends too
            break;
        }
        if (IsDialogMessageW(dlg, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (owner) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
}

}  // namespace fcop

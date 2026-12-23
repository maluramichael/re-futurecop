#include "settings_dialog.h"

#include <commctrl.h>

#include <cwchar>

#include "data/game_data.h"
#include "dialog.h"
#include "settings_ids.h"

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
}

void fill(HWND dlg, const SettingsDialog& state) {
    const Settings& s = state.settings;
    SetDlgItemTextW(dlg, IDC_DATA, s.data.c_str());
    CheckDlgButton(dlg, IDC_FULLSCREEN, s.fullscreen);
    CheckDlgButton(dlg, IDC_INTEGER, s.integer_scale);
    CheckDlgButton(dlg, IDC_BLUR, s.blur_borders);
    CheckDlgButton(dlg, IDC_SKIPINTRO, s.skip_intro);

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

    check_data(dlg, state);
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
        std::wstring path;
        if (browse_folder(dlg, L"Choose your Future Cop CD or installation", path))
            SetDlgItemTextW(dlg, IDC_DATA, path.c_str());
    } else if (id == IDOK || id == IDCANCEL) {
        if (id == IDOK) read_settings_dialog(dlg, state->settings);
        state->result = id == IDOK ? DialogResult::Save : DialogResult::Cancel;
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
    s.original_controls = SendDlgItemMessageW(dlg, IDC_CONTROLS, CB_GETCURSEL, 0, 0) == 1;
    const LRESULT at = SendDlgItemMessageW(dlg, IDC_WINSIZE, CB_GETCURSEL, 0, 0);
    const LPARAM size = SendDlgItemMessageW(dlg, IDC_WINSIZE, CB_GETITEMDATA, at, 0);
    s.width = LOWORD(size);
    s.height = HIWORD(size);
}

}  // namespace fcop

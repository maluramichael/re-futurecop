#pragma once
// The settings of futurecop.ini as a dialog, for the launcher and for the Preferences button of the game. It does
// not read or write the file: the caller loads and saves (core/settings.h).
#include <windows.h>

#include <string>

#include "core/settings.h"

namespace fcop {

enum class DialogResult { Cancel, Save, Play };

struct SettingsDialog {
    Settings settings;        // shown; what the player confirmed once result is not Cancel
    std::wstring exe_folder;  // where the game data is looked for when settings.data is empty
    bool launcher = false;    // with Play, Save and the developer switches
    DialogResult result = DialogResult::Cancel;
};

// The dialog, filled and not yet shown. It destroys itself when the player closes it. state must live longer.
HWND create_settings_dialog(HWND owner, SettingsDialog& state);
// What the controls show now.
void read_settings_dialog(HWND dlg, Settings& settings);
// Shows the dialog and waits for the player; the owner is disabled meanwhile.
void run_settings_dialog(HWND dlg, HWND owner);

}  // namespace fcop

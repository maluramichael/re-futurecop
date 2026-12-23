#pragma once
// The settings of futurecop.ini as a dialog, for the Preferences button of the game (the launcher is in launcher/).
// It does not read or write the file: the caller loads and saves (core/settings.h).
#include <windows.h>

#include <string>

#include "core/settings.h"

namespace fcop {

enum class DialogResult { Cancel, Save };

struct SettingsDialog {
    Settings settings;        // shown; what the player confirmed once result is not Cancel
    std::wstring exe_folder;  // where the game data is looked for when settings.data is empty
    DialogResult result = DialogResult::Cancel;
};

// The dialog, filled and not yet shown. It destroys itself when the player closes it. state must live longer.
HWND create_settings_dialog(HWND owner, SettingsDialog& state);
// What the controls show now.
void read_settings_dialog(HWND dlg, Settings& settings);

}  // namespace fcop

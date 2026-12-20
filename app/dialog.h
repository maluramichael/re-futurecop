#pragma once
// What the dialogs of game, launcher and setup share: the message loop, showing one off all screens for test runs,
// a picture of it and the folder chooser.
#include <windows.h>

#include <string>

namespace fcop {

// Shows the dialog and waits until it destroys itself; the owner is disabled meanwhile.
void run_dialog(HWND dlg, HWND owner);
// Background mode: off all screens, no focus. Ends the dialog after an optional picture of its client area
// (shot empty: none). false: the picture cannot be written.
bool run_dialog_unseen(HWND dlg, const std::wstring& shot);
// The program's icon (resource 1) in title bar and task bar.
void set_own_icon(HWND dlg);
// false: the player cancelled.
bool browse_folder(HWND owner, const wchar_t* title, std::wstring& path);

}  // namespace fcop

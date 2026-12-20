#include "dialog.h"

#include <commctrl.h>
#include <objbase.h>
#include <shlobj.h>

#include <cstdint>

#include "gfx/image.h"
#include "re/background.h"

// Common controls 6 for the look of the system; the linker adds asInvoker by itself.
#pragma comment(linker, \
                "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' \
version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace fcop {
namespace {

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
        const size_t count = static_cast<size_t>(client.right) * client.bottom;
        const Image image{client.right, client.bottom, std::vector<uint32_t>(pixels, pixels + count)};
        wchar_t full[MAX_PATH] = {};
        GetFullPathNameW(path.c_str(), MAX_PATH, full, nullptr);
        ok = ok && save_bmp(full, image);
        SelectObject(memory, old);
        DeleteObject(bitmap);
    }
    DeleteDC(memory);
    return ok;
}

}  // namespace

void run_dialog(HWND dlg, HWND owner) {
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

bool run_dialog_unseen(HWND dlg, const std::wstring& shot) {
    // Not ShowWindow: Windows replaces the first one by what the caller asked for at start.
    SetWindowPos(dlg, HWND_BOTTOM, re::kBackgroundPos, re::kBackgroundPos, 0, 0,
                 SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    UpdateWindow(dlg);
    const bool ok = shot.empty() || save_picture(dlg, shot);
    DestroyWindow(dlg);
    return ok;
}

void set_own_icon(HWND dlg) {
    const auto icon = reinterpret_cast<LPARAM>(LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1)));
    SendMessageW(dlg, WM_SETICON, ICON_BIG, icon);
    SendMessageW(dlg, WM_SETICON, ICON_SMALL, icon);
}

bool browse_folder(HWND owner, const wchar_t* title, std::wstring& path) {
    BROWSEINFOW info = {};
    info.hwndOwner = owner;
    info.lpszTitle = title;
    info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON;
    PIDLIST_ABSOLUTE picked = SHBrowseForFolderW(&info);
    if (!picked) return false;
    wchar_t buffer[MAX_PATH] = {};
    const bool ok = SHGetPathFromIDListW(picked, buffer) != FALSE;
    CoTaskMemFree(picked);
    if (ok) path = buffer;
    return ok;
}

}  // namespace fcop

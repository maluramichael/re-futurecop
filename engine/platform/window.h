#pragma once
#include <windows.h>

#include <d3d9.h>

#include "gfx/image.h"

namespace fcop {

// A window with a Direct3D 9 device that shows one picture, fitted into the client area with black borders.
// In background mode the window is created off all screens and never takes the focus.
class Window {
public:
    // Throws std::runtime_error when the window or the Direct3D device cannot be created.
    Window(const wchar_t* title, int client_w, int client_h, const Image& picture);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    // Handles pending messages; false once the window was closed (close button or Escape).
    bool pump();
    void present();
    // What present() would show, read back from the back buffer.
    bool capture(Image& out);

    HWND handle() const { return hwnd_; }

private:
    bool draw();
    bool create_surface();
    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

    Image picture_;
    HWND hwnd_ = nullptr;
    IDirect3D9* d3d_ = nullptr;
    IDirect3DDevice9* device_ = nullptr;
    IDirect3DSurface9* surface_ = nullptr;  // the picture, default pool: gone before every Reset
    D3DPRESENT_PARAMETERS params_ = {};
};

}  // namespace fcop

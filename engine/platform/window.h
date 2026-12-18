#pragma once
#include <windows.h>

#include <d3d9.h>

#include <vector>

#include "gfx/image.h"
#include "re/scale.h"

namespace fcop {

// What the player did, in the coordinates of the picture shown.
struct Input {
    enum Type { Move, Press, Release, Confirm, Escape };
    Type type;
    int x = 0, y = 0;
};

struct WindowOptions {
    bool integer_scale = false;  // whole multiples only, sharp pixels
    bool blur_borders = false;   // borders show the picture blurred and dimmed instead of black
    bool fullscreen = false;     // borderless on the current monitor, Alt+Enter toggles
};

// A window with a Direct3D 9 device that shows one picture, fitted into the client area without cropping.
// In background mode the window is created off all screens and never takes the focus.
class Window {
public:
    // Throws std::runtime_error when the window or the Direct3D device cannot be created.
    Window(const wchar_t* title, int client_w, int client_h, const Image& picture, const WindowOptions& options = {});
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    void set_picture(const Image& picture);
    // Handles pending messages; false once the window was closed.
    bool pump();
    std::vector<Input> take_input();
    void present();
    // What present() would show, read back from the back buffer.
    bool capture(Image& out);
    // Client position of the middle of a picture pixel, the inverse of what take_input() reports.
    POINT to_client(int x, int y) const;
    void set_fullscreen(bool on);

    HWND handle() const { return hwnd_; }

private:
    re::Fit fit() const;
    bool draw();
    bool upload();
    void release_surfaces();
    void add(Input::Type type, LPARAM position);
    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

    Image picture_;
    WindowOptions options_;
    D3DPRESENT_PARAMETERS params_ = {};
    std::vector<Input> input_;
    HWND hwnd_ = nullptr;
    IDirect3D9* d3d_ = nullptr;
    IDirect3DDevice9* device_ = nullptr;
    // Both in the default pool: gone before every Reset.
    IDirect3DSurface9* surface_ = nullptr;  // the picture
    IDirect3DSurface9* blur_ = nullptr;     // the picture at 32x24, for the borders
    bool changed_ = true;                   // the surfaces do not hold picture_ yet
    bool fullscreen_ = false;
    WINDOWPLACEMENT placement_ = {sizeof(WINDOWPLACEMENT)};
};

}  // namespace fcop

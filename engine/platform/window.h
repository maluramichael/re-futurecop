#pragma once
#ifdef _WIN32
#include <windows.h>
#endif

#include <d3d9.h>

#include <array>
#include <functional>
#include <vector>

#include "core/os.h"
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

constexpr int kBlurW = 32, kBlurH = 24;
// The picture averaged down to that size at half brightness, for the borders.
Image blurred(const Image& in);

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
    // A scene drawn instead of the picture: clears and draws a frame of the given size. An empty function goes back
    // to the picture. The mouse stays in the coordinates of the picture.
    using Scene = std::function<bool(int width, int height)>;
    void set_scene(Scene scene) { scene_ = std::move(scene); }
    IDirect3DDevice9* device() const { return device_; }
    // Whether a key is held down right now.
    bool held(int virtual_key) const { return held_[virtual_key & 0xFF]; }
    // Handles pending messages; false once the window was closed.
    bool pump();
    std::vector<Input> take_input();
    void present();
    // What present() would show, read back from the back buffer.
    bool capture(Image& out);
    // Client position of the middle of a picture pixel, the inverse of what take_input() reports.
    POINT to_client(int x, int y) const;
    void set_fullscreen(bool on);
    // For scripts and tests: what the mouse (at a client position) and a key would send, handled by the next pump().
    void post_mouse(Input::Type type, POINT client);
    void post_key(int virtual_key, bool down);

#ifdef _WIN32
    HWND handle() const { return hwnd_; }
#else
    // The SDL_Window*, a parent for message boxes.
    void* handle() const { return sdl_; }
#endif

private:
    SIZE client_size() const;
    re::Fit fit() const;
    bool draw();
    void add(Input::Type type, POINT client);
    void key(int virtual_key, bool down, bool repeat);
#ifdef _WIN32
    bool upload();
    void release_surfaces();
    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
#else
    void update_size();
    void handle(const void* sdl_event);
#endif

    Image picture_;
    WindowOptions options_;
    std::vector<Input> input_;
    std::array<bool, 256> held_ = {};
    Scene scene_;
    IDirect3DDevice9* device_ = nullptr;
    bool changed_ = true;  // the device does not hold picture_ yet
    bool fullscreen_ = false;
#ifdef _WIN32
    D3DPRESENT_PARAMETERS params_ = {};
    HWND hwnd_ = nullptr;
    IDirect3D9* d3d_ = nullptr;
    // Both in the default pool: gone before every Reset.
    IDirect3DSurface9* surface_ = nullptr;  // the picture
    IDirect3DSurface9* blur_ = nullptr;     // the picture at 32x24, for the borders
    WINDOWPLACEMENT placement_ = {sizeof(WINDOWPLACEMENT)};
#else
    struct Posted {
        bool mouse;
        Input::Type type;
        POINT client;
        int virtual_key;
        bool down;
    };
    std::vector<Posted> posted_;
    void* sdl_ = nullptr;         // SDL_Window*
    void* context_ = nullptr;     // SDL_GLContext
    int width_ = 0, height_ = 0;  // of the client area in real pixels
    bool closed_ = false;
#endif
};

}  // namespace fcop

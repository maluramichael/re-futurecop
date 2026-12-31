#pragma once
#ifdef _WIN32
#include <windows.h>
#endif

#include <d3d9.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include "core/os.h"
#include "gfx/image.h"
#include "re/gamepad.h"
#include "re/perf.h"
#include "re/scale.h"

#ifndef _WIN32
namespace re::sdl {
class Gamepads;
}
#endif

namespace fcop {

// What the player did: the mouse in the coordinates of the picture shown, keys as they went down and up. Enter and
// Space come as Confirm, Escape as Escape, every other key as Key; a key held down comes once.
struct Input {
    enum Type { Move, Press, Release, Confirm, Escape, Key, KeyUp };
    Type type;
    int x = 0, y = 0;
    int key = 0;  // the virtual key, of everything that is not the mouse
};

struct WindowOptions {
    bool integer_scale = false;  // whole multiples only, sharp pixels
    bool blur_borders = false;   // borders show the picture blurred and dimmed instead of black
    bool fullscreen = false;     // borderless on the current monitor, Alt+Enter toggles
    re::perf::Level performance = re::perf::kDefaultLevel;  // the performance display, Ctrl+F11 goes on
    re::perf::Corner performance_corner = re::perf::kDefaultCorner;
    std::function<void(re::perf::Level)> performance_changed;  // by the key, to keep it
};

constexpr int kBlurW = 32, kBlurH = 24;
// The picture averaged down to that size at half brightness, for the borders.
Image blurred(const Image& in);

// A window with a Direct3D 9 device that shows one picture, fitted into the client area without cropping.
// In background mode the window is created off all screens and never takes the focus.
// Where the picture goes in a client area, and the mouse both ways: what the window does, also without one.
re::Fit picture_fit(SIZE client, int width, int height, bool integer_scale);
RECT picture_rect(const re::Fit& fit, SIZE client, int width, int height);
POINT client_of(const re::Fit& fit, int x, int y);
POINT picture_of(const re::Fit& fit, POINT client);

class Window {
public:
    // Throws std::runtime_error when the window or the Direct3D device cannot be created.
    Window(const wchar_t* title, int client_w, int client_h, const Image& picture, const WindowOptions& options = {});
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    void set_picture(const Image& picture);
    // A picture over picture and scene, for a menu that stops what is behind it; the mouse is then in its coordinates.
    // An empty one takes it away.
    void set_cover(Image cover) {
        cover_ = std::move(cover);
        changed_ = true;
    }
    // A scene drawn instead of the picture: clears and draws a frame of the given size. An empty function goes back
    // to the picture. The mouse stays in the coordinates of the picture.
    using Scene = std::function<bool(int width, int height)>;
    void set_scene(Scene scene) { scene_ = std::move(scene); }
    IDirect3DDevice9* device() const { return device_; }
    // Whether a key is held down right now. Shift and Ctrl also by side: 0xA0 to 0xA3, left and right Shift, then Ctrl.
    bool held(int virtual_key) const { return held_[virtual_key & 0xFF]; }
    // The first gamepad right now. Not present without the focus and in background mode.
    re::GamepadState gamepad() const;
    // Handles pending messages; false once the window was closed.
    bool pump();
    std::vector<Input> take_input();
    void present();
    // The picture read back from the back buffer. Without the performance display, so that screenshots, recordings and
    // comparisons do not hold it; shown: with it, as present() shows it.
    bool capture(Image& out, bool shown = false);
    // Off and shut in background mode.
    re::perf::Display& performance() { return performance_; }
    // Client position of the middle of a picture pixel, the inverse of what take_input() reports.
    POINT to_client(int x, int y) const;
    void set_fullscreen(bool on);
    bool fullscreen() const { return fullscreen_; }
    const WindowOptions& options() const { return options_; }
    void set_scaling(bool integer_scale, bool blur_borders) {
        options_.integer_scale = integer_scale;
        options_.blur_borders = blur_borders;
        changed_ = true;
    }
    // Of the client area; nothing while full screen.
    void resize(int client_w, int client_h);
    // For scripts and tests: what the mouse (at a client position) and a key would send, handled by the next pump().
    // repeat is what a key held down sends again and again.
    void post_mouse(Input::Type type, POINT client);
    void post_key(int virtual_key, bool down, bool repeat = false);

#ifdef _WIN32
    HWND handle() const { return hwnd_; }
#else
    // The SDL_Window*, a parent for message boxes.
    void* handle() const { return sdl_; }
#endif

private:
    SIZE client_size() const;
    const Image& shown() const { return cover_.pixels.empty() ? picture_ : cover_; }
    re::Fit fit() const;
    bool draw();
    void setup_performance();  // from options_
    void draw_performance();   // over what draw() put into the back buffer
    void add(Input::Type type, POINT client);
    void key(int virtual_key, bool down, bool repeat);
#ifdef _WIN32
    void hold_side(UINT message, WPARAM virtual_key, LPARAM state);
    bool upload(int times);
    void release_surfaces();
    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
#else
    void update_size();
    void handle(const void* sdl_event);
#endif

    Image picture_, cover_;
    WindowOptions options_;
    std::vector<Input> input_;
    std::array<bool, 256> held_ = {};
    Scene scene_;
    IDirect3DDevice9* device_ = nullptr;
    re::perf::Display performance_;
    IDirect3DTexture9* badge_ = nullptr;  // the picture of the display
    std::uint32_t badge_revision_ = 0;
    bool changed_ = true;  // the device does not hold picture_ yet
    bool fullscreen_ = false;
#ifdef _WIN32
    D3DPRESENT_PARAMETERS params_ = {};
    HWND hwnd_ = nullptr;
    IDirect3D9* d3d_ = nullptr;
    // Both in the default pool: gone before every Reset.
    IDirect3DSurface9* surface_ = nullptr;  // the picture, magnified when it is shown in a whole multiple
    IDirect3DSurface9* blur_ = nullptr;     // the picture at 32x24, for the borders
    WINDOWPLACEMENT placement_ = {sizeof(WINDOWPLACEMENT)};
#else
    struct Posted {
        bool mouse;
        Input::Type type;
        POINT client;
        int virtual_key;
        bool down, repeat;
    };
    std::vector<Posted> posted_;
    std::unique_ptr<re::sdl::Gamepads> pads_;  // none in background mode
    void* sdl_ = nullptr;                      // SDL_Window*
    void* context_ = nullptr;                  // SDL_GLContext
    int width_ = 0, height_ = 0;               // of the client area in real pixels
    bool closed_ = false;
#endif
};

}  // namespace fcop

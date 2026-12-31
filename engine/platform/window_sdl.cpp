#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

#include "core/background.h"
#include "platform/window.h"
#include "re/sdl/gamepad.h"
#include "re/sdl/keymap.h"

// The window outside Windows (docs/macos.md): SDL2 with OpenGL below gfx_gl/d3d9.h. All sizes are real pixels, on a
// high-DPI screen the window is half as large in points.
namespace fcop {
namespace {

SDL_Window* sdl(void* window) {
    return static_cast<SDL_Window*>(window);
}

// Left and right Shift and Ctrl as Windows numbers them, else 0.
std::size_t side_key(SDL_Keycode key) {
    switch (key) {
        case SDLK_LSHIFT:
            return 0xA0;
        case SDLK_RSHIFT:
            return 0xA1;
        case SDLK_LCTRL:
            return 0xA2;
        case SDLK_RCTRL:
            return 0xA3;
        default:
            return 0;
    }
}

int virtual_key(const SDL_KeyboardEvent& e) {
    switch (e.keysym.sym) {
        case SDLK_KP_0:
            return VK_NUMPAD0;
        case SDLK_KP_2:
            return VK_NUMPAD2;
        case SDLK_KP_4:
            return VK_NUMPAD4;
        case SDLK_KP_5:
            return VK_NUMPAD5;
        case SDLK_KP_6:
            return VK_NUMPAD6;
        case SDLK_KP_7:
            return VK_NUMPAD7;
        case SDLK_KP_8:
            return VK_NUMPAD8;
        case SDLK_KP_9:
            return VK_NUMPAD9;
        case SDLK_KP_ENTER:
            return VK_RETURN;
        // The cheat keys of the PC version.
        case SDLK_F1:
        case SDLK_F2:
        case SDLK_F3:
        case SDLK_F4:
        case SDLK_F5:
        case SDLK_F6:
            return 0x70 + static_cast<int>(e.keysym.sym - SDLK_F1);
        // The menu behind F10 (app/internal_menu.h) takes any of them.
        case SDLK_F7:
        case SDLK_F8:
        case SDLK_F9:
        case SDLK_F10:
        case SDLK_F11:
        case SDLK_F12:
            return 0x76 + static_cast<int>(e.keysym.sym - SDLK_F7);
        default:
            return re::sdl::vk_from_key(e.keysym.sym);
    }
}

}  // namespace

Window::Window(const wchar_t* title, int client_w, int client_h, const Image& picture, const WindowOptions& options)
    : picture_(picture), options_(options), width_(client_w), height_(client_h) {
    setup_performance();
    const bool background = background_mode();
    // No Dock icon and no focus; has to be said before SDL starts.
    if (background) SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) throw std::runtime_error("The window could not be created.");
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    // Hidden until its size is right, and for good in background mode.
    sdl_ = SDL_CreateWindow(utf8(title).c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, client_w, client_h,
                            SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN);
    if (sdl_) context_ = SDL_GL_CreateContext(sdl(sdl_));
    try {
        if (!context_) throw std::runtime_error("OpenGL 4.1 is not available.");
        device_ = new IDirect3DDevice9(sdl_, context_);
    } catch (...) {
        if (context_) SDL_GL_DeleteContext(context_);
        if (sdl_) SDL_DestroyWindow(sdl(sdl_));
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        throw;
    }
    if (background) {
        set_fullscreen(options_.fullscreen);
        return;
    }
    int points = 0, pixels = 0, unused = 0;
    SDL_GetWindowSize(sdl(sdl_), &points, &unused);
    SDL_GL_GetDrawableSize(sdl(sdl_), &pixels, &unused);
    if (pixels > points && points > 0) {
        SDL_SetWindowSize(sdl(sdl_), client_w * points / pixels, client_h * points / pixels);
        SDL_SetWindowPosition(sdl(sdl_), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    SDL_GL_SetSwapInterval(1);
    SDL_ShowWindow(sdl(sdl_));
    SDL_RaiseWindow(sdl(sdl_));
    pads_ = std::make_unique<re::sdl::Gamepads>();
    update_size();
    set_fullscreen(options_.fullscreen);
}

Window::~Window() {
    if (badge_) badge_->Release();
    delete device_;
    SDL_GL_DeleteContext(context_);
    SDL_DestroyWindow(sdl(sdl_));
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

void Window::update_size() {
    if (!background_mode()) SDL_GL_GetDrawableSize(sdl(sdl_), &width_, &height_);
}

void Window::set_picture(const Image& picture) {
    picture_ = picture;
}

SIZE Window::client_size() const {
    return {width_, height_};
}

// Draws into the frame of the device. False when there is nothing to draw.
bool Window::draw() {
    if (closed_ || (!scene_ && shown().pixels.empty()) || width_ <= 0 || height_ <= 0) return false;
    if (FAILED(device_->resize(width_, height_))) return false;
    if (scene_ && cover_.pixels.empty()) return scene_(width_, height_);
    const Image& image = shown();
    const re::Fit f = fit();
    RECT to = {static_cast<LONG>(f.x), static_cast<LONG>(f.y), 0, 0};
    to.right = std::min(to.left + static_cast<LONG>(std::lround(image.width * f.scale)), width_);
    to.bottom = std::min(to.top + static_cast<LONG>(std::lround(image.height * f.scale)), height_);
    device_->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    if (options_.blur_borders)
        device_->stretch(blurred(image).pixels.data(), kBlurW, kBlurH, {0, 0, width_, height_}, true);
    const bool sharp = f.scale == std::floor(f.scale);
    return SUCCEEDED(device_->stretch(image.pixels.data(), image.width, image.height, to, !sharp));
}

void Window::present() {
    if (!draw()) return;
    performance_.frame();
    if (background_mode()) return;
    draw_performance();
    device_->present(width_, height_);
}

bool Window::capture(Image& out, bool shown) {
    if (!draw()) return false;
    if (shown) draw_performance();
    if (FAILED(device_->read(out.pixels))) return false;
    out.width = width_;
    out.height = height_;
    for (uint32_t& p : out.pixels) p &= 0xFFFFFF;
    return true;
}

void Window::set_fullscreen(bool on) {
    if (on == fullscreen_) return;
    fullscreen_ = on;
    if (background_mode()) return;  // only the flag: a test run must not cover the screen
    SDL_SetWindowFullscreen(sdl(sdl_), on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    update_size();
}

void Window::resize(int client_w, int client_h) {
    if (fullscreen_) return;
    if (background_mode()) {
        width_ = client_w;
        height_ = client_h;
        return;
    }
    int points = 0, unused = 0;
    SDL_GetWindowSize(sdl(sdl_), &points, &unused);
    SDL_SetWindowSize(sdl(sdl_), client_w * points / width_, client_h * points / width_);
    update_size();
}

re::GamepadState Window::gamepad() const {
    for (int seat = 0; pads_ && seat < re::sdl::Gamepads::kSeats; ++seat)
        if (const re::GamepadState state = pads_->read(seat); state.present) return state;
    return {};
}

bool Window::pump() {
    std::vector<Posted> posted;
    posted.swap(posted_);
    for (const Posted& p : posted) {
        if (p.mouse)
            add(p.type, p.client);
        else
            key(p.virtual_key, p.down, p.repeat);
    }
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (pads_) pads_->handle_event(&e);
        handle(&e);
    }
    return !closed_;
}

void Window::post_mouse(Input::Type type, POINT client) {
    posted_.push_back({true, type, client, 0, false, false});
}

void Window::post_key(int virtual_key, bool down, bool repeat) {
    posted_.push_back({false, Input::Move, {}, virtual_key, down, repeat});
}

void Window::handle(const void* sdl_event) {
    const SDL_Event& e = *static_cast<const SDL_Event*>(sdl_event);
    // The mouse comes in points.
    const auto client = [this](int x, int y) {
        int w = 0, h = 0;
        SDL_GetWindowSize(sdl(sdl_), &w, &h);
        return POINT{w > 0 ? x * width_ / w : x, h > 0 ? y * height_ / h : y};
    };
    switch (e.type) {
        case SDL_QUIT:
            closed_ = true;
            break;
        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_CLOSE) closed_ = true;
            if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) update_size();
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) held_.fill(false);
            break;
        case SDL_MOUSEMOTION:
            add(Input::Move, client(e.motion.x, e.motion.y));
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP: {
            if (e.button.button != SDL_BUTTON_LEFT) break;
            const bool down = e.type == SDL_MOUSEBUTTONDOWN;
            SDL_CaptureMouse(down ? SDL_TRUE : SDL_FALSE);
            add(down ? Input::Press : Input::Release, client(e.button.x, e.button.y));
            break;
        }
        case SDL_KEYDOWN:
        case SDL_KEYUP: {
            const int vk = virtual_key(e.key);
            const bool down = e.type == SDL_KEYDOWN;
            if (const std::size_t side = side_key(e.key.keysym.sym)) held_[side] = down;
            if (vk == VK_RETURN && down && (e.key.keysym.mod & (KMOD_ALT | KMOD_GUI))) {
                if (!e.key.repeat) set_fullscreen(!fullscreen_);
            } else if (vk > 0 && vk < 256) {
                key(vk, down, e.key.repeat != 0);
            }
            break;
        }
        default:
            break;
    }
}

}  // namespace fcop

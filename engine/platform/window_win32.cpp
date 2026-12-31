#include "platform/window.h"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

#include "core/background.h"
#include "re/win32/gamepad.h"

namespace fcop {
namespace {

constexpr wchar_t kClass[] = L"reFutureCop";
constexpr DWORD kStyle = WS_OVERLAPPEDWINDOW;

template <typename T>
void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

// Every pixel becomes a square of times x times.
bool fill(IDirect3DSurface9* surface, const Image& image, int times = 1) {
    D3DLOCKED_RECT locked = {};
    if (FAILED(surface->LockRect(&locked, nullptr, 0))) return false;
    std::vector<uint32_t> row(static_cast<size_t>(image.width) * times);
    for (int y = 0; y < image.height * times; ++y) {
        if (y % times == 0) {
            const uint32_t* from = image.pixels.data() + static_cast<size_t>(y / times) * image.width;
            for (size_t x = 0; x < row.size(); ++x) row[x] = from[x / times];
        }
        std::memcpy(static_cast<char*>(locked.pBits) + static_cast<ptrdiff_t>(y) * locked.Pitch, row.data(),
                    row.size() * sizeof(uint32_t));
    }
    return SUCCEEDED(surface->UnlockRect());
}

}  // namespace

Window::Window(const wchar_t* title, int client_w, int client_h, const Image& picture, const WindowOptions& options)
    : picture_(picture), options_(options) {
    setup_performance();
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.lpszClassName = kClass;
    RegisterClassW(&wc);  // fails harmlessly when a second window registers it again

    RECT r = {0, 0, client_w, client_h};
    AdjustWindowRect(&r, kStyle, FALSE);
    const int w = r.right - r.left, h = r.bottom - r.top;
    const bool background = background_mode();
    // Background: created off all screens right away, because Windows may replace the first ShowWindow with the
    // caller's start mode, the position still holds.
    const int pos = background ? re::kBackgroundPos : CW_USEDEFAULT;
    hwnd_ = CreateWindowExW(background ? WS_EX_NOACTIVATE : 0, kClass, title, kStyle, pos, pos, w, h, nullptr, nullptr,
                            instance, nullptr);
    if (!hwnd_) throw std::runtime_error("The window could not be created.");
    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    if (background)
        SetWindowPos(hwnd_, HWND_BOTTOM, re::kBackgroundPos, re::kBackgroundPos, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    else
        ShowWindow(hwnd_, SW_SHOW);
    set_fullscreen(options_.fullscreen);

    RECT client = {};
    GetClientRect(hwnd_, &client);
    params_.Windowed = TRUE;
    params_.SwapEffect = D3DSWAPEFFECT_DISCARD;
    params_.BackBufferFormat = D3DFMT_X8R8G8B8;
    params_.BackBufferWidth = std::max<LONG>(client.right, 1);
    params_.BackBufferHeight = std::max<LONG>(client.bottom, 1);
    params_.hDeviceWindow = hwnd_;
    params_.EnableAutoDepthStencil = TRUE;  // for scenes
    params_.AutoDepthStencilFormat = D3DFMT_D24X8;
    d3d_ = Direct3DCreate9(D3D_SDK_VERSION);
    // The ground sends some 600000 vertices a frame: the card transforms them where it can, the CPU does only
    // on a card without it (software vertex processing took 200 ms a frame, FUT-5562).
    const auto create = [this] {
        D3DCAPS9 caps = {};
        const bool hardware = d3d_->GetDeviceCaps(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &caps) == D3D_OK &&
                              (caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT);
        for (const DWORD vertices : {D3DCREATE_HARDWARE_VERTEXPROCESSING, D3DCREATE_SOFTWARE_VERTEXPROCESSING}) {
            if (vertices == D3DCREATE_HARDWARE_VERTEXPROCESSING && !hardware) continue;
            if (SUCCEEDED(d3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd_,
                                             vertices | D3DCREATE_FPU_PRESERVE, &params_, &device_)))
                return true;
        }
        return false;
    };
    bool created = d3d_ && create();
    if (d3d_ && !created) {
        params_.AutoDepthStencilFormat = D3DFMT_D16;  // old cards
        created = create();
    }
    if (!created) {
        release(device_);
        release(d3d_);
        DestroyWindow(hwnd_);
        throw std::runtime_error("Direct3D 9 is not available.");
    }
}

Window::~Window() {
    release_surfaces();
    release(badge_);
    release(device_);
    release(d3d_);
    if (IsWindow(hwnd_)) DestroyWindow(hwnd_);
}

void Window::release_surfaces() {
    release(surface_);
    release(blur_);
    changed_ = true;
}

void Window::set_picture(const Image& picture) {
    picture_ = picture;
    changed_ = true;
}

bool Window::upload(int times) {
    const Image& image = shown();
    const UINT width = image.width * times, height = image.height * times;
    D3DSURFACE_DESC held = {};
    if (surface_ && (FAILED(surface_->GetDesc(&held)) || held.Width != width || held.Height != height))
        release_surfaces();
    if (!surface_ && FAILED(device_->CreateOffscreenPlainSurface(width, height, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT,
                                                                 &surface_, nullptr)))
        return false;
    if (options_.blur_borders && !blur_ &&
        FAILED(device_->CreateOffscreenPlainSurface(kBlurW, kBlurH, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &blur_, nullptr)))
        return false;
    if (!changed_) return true;
    changed_ = !(fill(surface_, image, times) && (!blur_ || fill(blur_, blurred(image))));
    return !changed_;
}

SIZE Window::client_size() const {
    RECT client = {};
    GetClientRect(hwnd_, &client);
    return {client.right, client.bottom};
}

// Draws into the back buffer. False while there is nothing to draw on (minimised, device lost).
bool Window::draw() {
    if (!IsWindow(hwnd_) || (!scene_ && shown().pixels.empty())) return false;
    RECT client = {};
    GetClientRect(hwnd_, &client);
    if (client.right <= 0 || client.bottom <= 0) return false;
    const HRESULT level = device_->TestCooperativeLevel();
    if (level == D3DERR_DEVICELOST) return false;
    if (level == D3DERR_DEVICENOTRESET || static_cast<UINT>(client.right) != params_.BackBufferWidth ||
        static_cast<UINT>(client.bottom) != params_.BackBufferHeight) {
        release_surfaces();
        params_.BackBufferWidth = client.right;
        params_.BackBufferHeight = client.bottom;
        if (FAILED(device_->Reset(&params_))) return false;
    }
    if (scene_ && cover_.pixels.empty()) return scene_(client.right, client.bottom);
    const re::Fit f = fit();
    // Whole multiples are magnified here and copied 1:1: StretchRect of NVIDIA drivers puts the first and the last
    // pixel on the edges and moves those between, so the squares came out uneven (FUT-7568).
    const bool sharp = f.scale == std::floor(f.scale);
    if (!upload(sharp ? static_cast<int>(f.scale) : 1)) return false;
    const RECT dst = picture_rect(f, {client.right, client.bottom}, shown().width, shown().height);

    IDirect3DSurface9* back = nullptr;
    if (FAILED(device_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return false;
    device_->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    if (blur_ && options_.blur_borders) device_->StretchRect(blur_, nullptr, back, nullptr, D3DTEXF_LINEAR);
    const HRESULT hr = device_->StretchRect(surface_, nullptr, back, &dst, sharp ? D3DTEXF_POINT : D3DTEXF_LINEAR);
    release(back);
    return SUCCEEDED(hr);
}

void Window::present() {
    if (!draw()) return;
    performance_.frame();
    draw_performance();
    device_->Present(nullptr, nullptr, nullptr, nullptr);
}

bool Window::capture(Image& out, bool shown) {
    if (!draw()) return false;
    if (shown) draw_performance();
    IDirect3DSurface9* back = nullptr;
    IDirect3DSurface9* copy = nullptr;
    const int w = static_cast<int>(params_.BackBufferWidth), h = static_cast<int>(params_.BackBufferHeight);
    D3DLOCKED_RECT locked = {};
    const bool ok =
        SUCCEEDED(device_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) &&
        SUCCEEDED(device_->CreateOffscreenPlainSurface(w, h, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr)) &&
        SUCCEEDED(device_->GetRenderTargetData(back, copy)) &&
        SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY));
    if (ok) {
        out.width = w;
        out.height = h;
        out.pixels.assign(static_cast<size_t>(w) * h, 0);
        for (int y = 0; y < h; ++y)
            std::memcpy(out.pixels.data() + static_cast<size_t>(y) * w,
                        static_cast<const char*>(locked.pBits) + static_cast<ptrdiff_t>(y) * locked.Pitch,
                        static_cast<size_t>(w) * sizeof(uint32_t));
        for (uint32_t& p : out.pixels) p &= 0xFFFFFF;
        copy->UnlockRect();
    }
    release(copy);
    release(back);
    return ok;
}

void Window::set_fullscreen(bool on) {
    if (on == fullscreen_) return;
    fullscreen_ = on;
    // Background mode: style and size are the same, but the window stays off all screens, below the others and without
    // the focus. SetWindowPlacement would bring it back onto a screen.
    const bool background = background_mode();
    const HWND above = background ? HWND_BOTTOM : HWND_TOP;
    const UINT flags = SWP_FRAMECHANGED | (background ? SWP_NOACTIVATE : 0);
    if (on) {
        GetWindowPlacement(hwnd_, &placement_);
        MONITORINFO info = {sizeof(info)};
        GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &info);
        SetWindowLongW(hwnd_, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        const RECT& r = info.rcMonitor;
        const POINT at = background ? POINT{re::kBackgroundPos, re::kBackgroundPos} : POINT{r.left, r.top};
        SetWindowPos(hwnd_, above, at.x, at.y, r.right - r.left, r.bottom - r.top, flags);
    } else {
        SetWindowLongW(hwnd_, GWL_STYLE, kStyle | WS_VISIBLE);
        if (background) {
            const RECT& r = placement_.rcNormalPosition;
            SetWindowPos(hwnd_, above, re::kBackgroundPos, re::kBackgroundPos, r.right - r.left, r.bottom - r.top,
                         flags);
            return;
        }
        SetWindowPlacement(hwnd_, &placement_);
        SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
}

void Window::resize(int client_w, int client_h) {
    if (fullscreen_) return;
    RECT r = {0, 0, client_w, client_h};
    AdjustWindowRect(&r, kStyle, FALSE);
    SetWindowPos(hwnd_, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

bool Window::pump() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) return false;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return IsWindow(hwnd_) != FALSE;
}

re::GamepadState Window::gamepad() const {
    constexpr int kSeats = 4;  // of XInput; a pad plugged in again may come back on another one
    for (int seat = 0; seat < kSeats; ++seat)
        if (const re::GamepadState state = re::win32::read_gamepad(seat, hwnd_, "FUTURECOP_BACKGROUND"); state.present)
            return state;
    return {};
}

void Window::post_mouse(Input::Type type, POINT client) {
    const LPARAM position = MAKELPARAM(client.x, client.y);
    if (type == Input::Move) PostMessageW(hwnd_, WM_MOUSEMOVE, 0, position);
    if (type == Input::Press) PostMessageW(hwnd_, WM_LBUTTONDOWN, MK_LBUTTON, position);
    if (type == Input::Release) PostMessageW(hwnd_, WM_LBUTTONUP, 0, position);
}

// The messages only say Shift and Ctrl; the side is in the scan code and in the bit of the extended keys.
void Window::hold_side(UINT message, WPARAM virtual_key, LPARAM state) {
    const bool down = message == WM_KEYDOWN;
    if (virtual_key == VK_CONTROL) held_[(state & (1 << 24)) ? VK_RCONTROL : VK_LCONTROL] = down;
    if (virtual_key != VK_SHIFT) return;
    constexpr LPARAM kRightShift = 0x36;
    // With both held Windows reports only the last one that comes up.
    if (!down) held_[VK_LSHIFT] = held_[VK_RSHIFT] = false;
    if (down) held_[((state >> 16) & 0xFF) == kRightShift ? VK_RSHIFT : VK_LSHIFT] = true;
}

void Window::post_key(int virtual_key, bool down, bool repeat) {
    // As the keyboard sends it: F10 is a system key.
    const bool system = virtual_key == VK_F10;
    const UINT message = down ? (system ? WM_SYSKEYDOWN : WM_KEYDOWN) : (system ? WM_SYSKEYUP : WM_KEYUP);
    const LPARAM state = down ? (repeat ? 0x40000001 : 1) : static_cast<LPARAM>(0xC0000001);
    PostMessageW(hwnd_, message, static_cast<WPARAM>(virtual_key), state);
}

LRESULT CALLBACK Window::proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    const POINT mouse = {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_ERASEBKGND) return 1;
    if (self) {
        switch (msg) {
            case WM_MOUSEMOVE:
                self->add(Input::Move, mouse);
                return 0;
            case WM_LBUTTONDOWN:
                SetCapture(hwnd);
                self->add(Input::Press, mouse);
                return 0;
            case WM_LBUTTONUP:
                self->add(Input::Release, mouse);
                ReleaseCapture();
                return 0;
            case WM_KEYUP:
                self->hold_side(msg, wparam, lparam);
                self->key(static_cast<int>(wparam), false, false);
                return 0;
            case WM_KILLFOCUS:
                self->held_.fill(false);
                break;
            case WM_KEYDOWN:
                self->hold_side(msg, wparam, lparam);
                self->key(static_cast<int>(wparam), true, (lparam & (1 << 30)) != 0);
                return 0;
            // Alt is a fire button: keys pressed with it count, and Alt alone opens no menu.
            // F10 is a system key as well: the cheats hold it and it opens the menu of the game (app/internal_menu.h),
            // it must not reach the menu of the window.
            case WM_SYSKEYUP:
                if (wparam == VK_F10) {
                    self->key(VK_F10, false, false);
                    return 0;
                }
                self->held_[wparam & 0xFF] = false;
                if (wparam == VK_MENU) return 0;
                break;
            case WM_SYSKEYDOWN:
                if (wparam == VK_F10) {
                    self->key(VK_F10, true, (lparam & (1 << 30)) != 0);
                    return 0;
                }
                self->held_[wparam & 0xFF] = true;
                if (wparam == VK_MENU) return 0;
                if (wparam != VK_RETURN) break;
                if (!(lparam & (1 << 30))) self->set_fullscreen(!self->fullscreen_);
                return 0;
            case WM_SYSCHAR:
                return 0;  // no beep and no system menu on Alt with a key
            default:
                break;
        }
    }
    // No PostQuitMessage: pump() sees the window is gone, and a later window in the same process gets no stale quit.
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

}  // namespace fcop

#include "platform/window.h"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

#include "core/background.h"

namespace fcop {
namespace {

constexpr wchar_t kClass[] = L"reFutureCop";
constexpr DWORD kStyle = WS_OVERLAPPEDWINDOW;
constexpr int kBlurW = 32, kBlurH = 24;

template <typename T>
void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

bool fill(IDirect3DSurface9* surface, const Image& image) {
    D3DLOCKED_RECT locked = {};
    if (FAILED(surface->LockRect(&locked, nullptr, 0))) return false;
    for (int y = 0; y < image.height; ++y)
        std::memcpy(static_cast<char*>(locked.pBits) + static_cast<ptrdiff_t>(y) * locked.Pitch,
                    image.pixels.data() + static_cast<size_t>(y) * image.width,
                    static_cast<size_t>(image.width) * sizeof(uint32_t));
    return SUCCEEDED(surface->UnlockRect());
}

// The picture averaged down to 32x24 at half brightness.
Image blurred(const Image& in) {
    Image out{kBlurW, kBlurH, std::vector<uint32_t>(static_cast<size_t>(kBlurW) * kBlurH)};
    for (int y = 0; y < kBlurH; ++y)
        for (int x = 0; x < kBlurW; ++x) {
            const int left = x * in.width / kBlurW, right = std::max(left + 1, (x + 1) * in.width / kBlurW);
            const int top = y * in.height / kBlurH, bottom = std::max(top + 1, (y + 1) * in.height / kBlurH);
            unsigned r = 0, g = 0, b = 0;
            for (int j = top; j < bottom; ++j)
                for (int i = left; i < right; ++i) {
                    const uint32_t p = in.pixels[static_cast<size_t>(j) * in.width + i];
                    r += (p >> 16) & 0xFF;
                    g += (p >> 8) & 0xFF;
                    b += p & 0xFF;
                }
            const unsigned n = static_cast<unsigned>(right - left) * (bottom - top) * 2;
            out.pixels[static_cast<size_t>(y) * kBlurW + x] = ((r / n) << 16) | ((g / n) << 8) | (b / n);
        }
    return out;
}

}  // namespace

Window::Window(const wchar_t* title, int client_w, int client_h, const Image& picture, const WindowOptions& options)
    : picture_(picture), options_(options) {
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
    if (picture.width != picture_.width || picture.height != picture_.height) release_surfaces();
    picture_ = picture;
    changed_ = true;
}

bool Window::upload() {
    if (!surface_ && FAILED(device_->CreateOffscreenPlainSurface(picture_.width, picture_.height, D3DFMT_X8R8G8B8,
                                                                 D3DPOOL_DEFAULT, &surface_, nullptr)))
        return false;
    if (options_.blur_borders && !blur_ &&
        FAILED(device_->CreateOffscreenPlainSurface(kBlurW, kBlurH, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &blur_, nullptr)))
        return false;
    if (!changed_) return true;
    changed_ = !(fill(surface_, picture_) && (!blur_ || fill(blur_, blurred(picture_))));
    return !changed_;
}

re::Fit Window::fit() const {
    RECT client = {};
    GetClientRect(hwnd_, &client);
    // Menus and films keep every pixel on screen.
    return re::fit(client.right, client.bottom, picture_.width, picture_.height, options_.integer_scale, 0, false);
}

// Both directions take the middle of a pixel: then a picture pixel comes back from its client pixel at every scale
// of 1 and more, also between 1 and 2.
POINT Window::to_client(int x, int y) const {
    const re::Fit f = fit();
    return {static_cast<LONG>(std::ceil(f.x + (x + 0.5f) * f.scale)) - 1,
            static_cast<LONG>(std::ceil(f.y + (y + 0.5f) * f.scale)) - 1};
}

// Draws into the back buffer. False while there is nothing to draw on (minimised, device lost).
bool Window::draw() {
    if (!IsWindow(hwnd_) || (!scene_ && picture_.pixels.empty())) return false;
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
    if (scene_) return scene_(client.right, client.bottom);
    if (!upload()) return false;

    const re::Fit f = fit();
    RECT dst = {static_cast<LONG>(f.x), static_cast<LONG>(f.y), 0, 0};
    dst.right = std::min<LONG>(dst.left + std::lround(picture_.width * f.scale), client.right);
    dst.bottom = std::min<LONG>(dst.top + std::lround(picture_.height * f.scale), client.bottom);

    IDirect3DSurface9* back = nullptr;
    if (FAILED(device_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return false;
    device_->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    if (blur_) device_->StretchRect(blur_, nullptr, back, nullptr, D3DTEXF_LINEAR);
    const bool sharp = f.scale == std::floor(f.scale);
    const HRESULT hr = device_->StretchRect(surface_, nullptr, back, &dst, sharp ? D3DTEXF_POINT : D3DTEXF_LINEAR);
    release(back);
    return SUCCEEDED(hr);
}

void Window::present() {
    if (draw()) device_->Present(nullptr, nullptr, nullptr, nullptr);
}

bool Window::capture(Image& out) {
    if (!draw()) return false;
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
    // Never in background mode: a test run must not cover the screen.
    if (on == fullscreen_ || background_mode()) return;
    fullscreen_ = on;
    if (on) {
        GetWindowPlacement(hwnd_, &placement_);
        MONITORINFO info = {sizeof(info)};
        GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &info);
        SetWindowLongW(hwnd_, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        const RECT& r = info.rcMonitor;
        SetWindowPos(hwnd_, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED);
    } else {
        SetWindowLongW(hwnd_, GWL_STYLE, kStyle | WS_VISIBLE);
        SetWindowPlacement(hwnd_, &placement_);
        SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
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

std::vector<Input> Window::take_input() {
    std::vector<Input> out;
    out.swap(input_);
    return out;
}

void Window::add(Input::Type type, LPARAM position) {
    const re::Fit f = fit();
    input_.push_back({type, static_cast<int>(std::floor(f.to_virtual_x(GET_X_LPARAM(position) + 0.5f))),
                      static_cast<int>(std::floor(f.to_virtual_y(GET_Y_LPARAM(position) + 0.5f)))});
}

LRESULT CALLBACK Window::proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_ERASEBKGND) return 1;
    if (self) {
        switch (msg) {
            case WM_MOUSEMOVE:
                self->add(Input::Move, lparam);
                return 0;
            case WM_LBUTTONDOWN:
                SetCapture(hwnd);
                self->add(Input::Press, lparam);
                return 0;
            case WM_LBUTTONUP:
                self->add(Input::Release, lparam);
                ReleaseCapture();
                return 0;
            case WM_KEYUP:
                self->held_[wparam & 0xFF] = false;
                return 0;
            case WM_KILLFOCUS:
                self->held_.fill(false);
                break;
            case WM_KEYDOWN:
                self->held_[wparam & 0xFF] = true;
                if (lparam & (1 << 30)) return 0;  // key repeat
                if (wparam == VK_ESCAPE) self->input_.push_back({Input::Escape});
                if (wparam == VK_RETURN || wparam == VK_SPACE) self->input_.push_back({Input::Confirm});
                return 0;
            // Alt is a fire button: keys pressed with it count, and Alt alone opens no menu.
            case WM_SYSKEYUP:
                self->held_[wparam & 0xFF] = false;
                if (wparam == VK_MENU) return 0;
                break;
            case WM_SYSKEYDOWN:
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

#include "platform/window.h"

#include <cmath>
#include <cstring>
#include <stdexcept>

#include "core/background.h"
#include "re/scale.h"

namespace fcop {
namespace {

constexpr wchar_t kClass[] = L"reFutureCop";
constexpr DWORD kStyle = WS_OVERLAPPEDWINDOW;

template <typename T>
void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

}  // namespace

Window::Window(const wchar_t* title, int client_w, int client_h, const Image& picture) : picture_(picture) {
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
    if (background)
        SetWindowPos(hwnd_, HWND_BOTTOM, re::kBackgroundPos, re::kBackgroundPos, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    else
        ShowWindow(hwnd_, SW_SHOW);

    params_.Windowed = TRUE;
    params_.SwapEffect = D3DSWAPEFFECT_DISCARD;
    params_.BackBufferFormat = D3DFMT_X8R8G8B8;
    params_.BackBufferWidth = client_w;
    params_.BackBufferHeight = client_h;
    params_.hDeviceWindow = hwnd_;
    d3d_ = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d_ ||
        FAILED(d3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd_,
                                  D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &params_, &device_)) ||
        !create_surface()) {
        release(surface_);
        release(device_);
        release(d3d_);
        DestroyWindow(hwnd_);
        throw std::runtime_error("Direct3D 9 is not available.");
    }
}

Window::~Window() {
    release(surface_);
    release(device_);
    release(d3d_);
    if (IsWindow(hwnd_)) DestroyWindow(hwnd_);
}

bool Window::create_surface() {
    if (FAILED(device_->CreateOffscreenPlainSurface(picture_.width, picture_.height, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT,
                                                    &surface_, nullptr)))
        return false;
    D3DLOCKED_RECT locked = {};
    if (FAILED(surface_->LockRect(&locked, nullptr, 0))) return false;
    for (int y = 0; y < picture_.height; ++y)
        std::memcpy(static_cast<char*>(locked.pBits) + static_cast<ptrdiff_t>(y) * locked.Pitch,
                    picture_.pixels.data() + static_cast<size_t>(y) * picture_.width,
                    static_cast<size_t>(picture_.width) * sizeof(uint32_t));
    return SUCCEEDED(surface_->UnlockRect());
}

// Draws into the back buffer. False while there is nothing to draw on (minimised, device lost).
bool Window::draw() {
    if (!IsWindow(hwnd_)) return false;
    RECT client = {};
    GetClientRect(hwnd_, &client);
    if (client.right <= 0 || client.bottom <= 0) return false;
    const HRESULT level = device_->TestCooperativeLevel();
    if (level == D3DERR_DEVICELOST) return false;
    if (level == D3DERR_DEVICENOTRESET || static_cast<UINT>(client.right) != params_.BackBufferWidth ||
        static_cast<UINT>(client.bottom) != params_.BackBufferHeight) {
        release(surface_);
        params_.BackBufferWidth = client.right;
        params_.BackBufferHeight = client.bottom;
        if (FAILED(device_->Reset(&params_))) return false;
    }
    if (!surface_ && !create_surface()) return false;

    const re::Fit f = re::fit(client.right, client.bottom, picture_.width, picture_.height, false);
    RECT dst = {static_cast<LONG>(f.x), static_cast<LONG>(f.y), 0, 0};
    dst.right = dst.left + std::lround(picture_.width * f.scale);
    dst.bottom = dst.top + std::lround(picture_.height * f.scale);
    if (dst.right > client.right) dst.right = client.right;
    if (dst.bottom > client.bottom) dst.bottom = client.bottom;

    IDirect3DSurface9* back = nullptr;
    if (FAILED(device_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return false;
    device_->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    const HRESULT hr = device_->StretchRect(surface_, nullptr, back, &dst, D3DTEXF_LINEAR);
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
        copy->UnlockRect();
    }
    release(copy);
    release(back);
    return ok;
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

LRESULT CALLBACK Window::proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_KEYDOWN && wparam == VK_ESCAPE) {
        DestroyWindow(hwnd);
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    // No PostQuitMessage: pump() sees the window is gone, and a later window in the same process gets no stale quit.
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

}  // namespace fcop

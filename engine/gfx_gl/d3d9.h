#pragma once
// The part of Direct3D 9 the engine draws with, over OpenGL 4.1 (docs/macos.md). Only on the include path where there
// is no Direct3D. Same names and values as the original interface, so platform/terrain_view.cpp is one for all.
// Frames are drawn into a buffer of the device's own, row 0 on top; present() copies it into the window.
#include <cstdint>
#include <vector>

#include "core/os.h"

using HRESULT = std::int32_t;
using D3DCOLOR = std::uint32_t;
using ULONG = std::uint32_t;
constexpr HRESULT D3D_OK = 0, D3DERR_INVALIDCALL = static_cast<HRESULT>(0x8876086Cu);
constexpr bool FAILED(HRESULT hr) {
    return hr < 0;
}
constexpr bool SUCCEEDED(HRESULT hr) {
    return hr >= 0;
}
constexpr BOOL FALSE = 0, TRUE = 1;

constexpr D3DCOLOR D3DCOLOR_XRGB(int r, int g, int b) {
    return 0xFF000000u | static_cast<D3DCOLOR>(r) << 16 | static_cast<D3DCOLOR>(g) << 8 | static_cast<D3DCOLOR>(b);
}

struct D3DMATRIX {
    float m[4][4];
};
struct D3DLOCKED_RECT {
    int Pitch;
    void* pBits;
};

constexpr DWORD D3DFVF_XYZ = 0x002, D3DFVF_XYZRHW = 0x004, D3DFVF_DIFFUSE = 0x040, D3DFVF_TEX1 = 0x100;
constexpr DWORD D3DCLEAR_TARGET = 1, D3DCLEAR_ZBUFFER = 2;
constexpr DWORD D3DTA_DIFFUSE = 0, D3DTA_TEXTURE = 2;

enum D3DTRANSFORMSTATETYPE { D3DTS_VIEW = 2, D3DTS_PROJECTION = 3 };
enum D3DPRIMITIVETYPE { D3DPT_TRIANGLELIST = 4 };
enum D3DFORMAT { D3DFMT_A8R8G8B8 = 21 };
enum D3DPOOL { D3DPOOL_MANAGED = 1 };
enum D3DZBUFFERTYPE { D3DZB_FALSE = 0, D3DZB_TRUE = 1 };
enum D3DCULL { D3DCULL_NONE = 1, D3DCULL_CCW = 3 };
enum D3DCMPFUNC { D3DCMP_LESS = 2, D3DCMP_LESSEQUAL = 4, D3DCMP_GREATEREQUAL = 7 };
enum D3DBLEND { D3DBLEND_ZERO = 1, D3DBLEND_ONE = 2, D3DBLEND_SRCALPHA = 5, D3DBLEND_INVSRCALPHA = 6 };
enum D3DBLENDOP { D3DBLENDOP_ADD = 1, D3DBLENDOP_REVSUBTRACT = 3 };
enum D3DTEXTUREOP { D3DTOP_SELECTARG1 = 2, D3DTOP_SELECTARG2 = 3, D3DTOP_MODULATE2X = 5 };
enum D3DTEXTUREFILTERTYPE { D3DTEXF_POINT = 1 };
enum D3DTEXTUREADDRESS { D3DTADDRESS_CLAMP = 3 };
enum D3DTEXTURESTAGESTATETYPE {
    D3DTSS_COLOROP = 1,
    D3DTSS_COLORARG1 = 2,
    D3DTSS_COLORARG2 = 3,
    D3DTSS_ALPHAOP = 4,
    D3DTSS_ALPHAARG1 = 5
};
enum D3DSAMPLERSTATETYPE { D3DSAMP_ADDRESSU = 1, D3DSAMP_ADDRESSV = 2, D3DSAMP_MAGFILTER = 5, D3DSAMP_MINFILTER = 6 };
enum D3DRENDERSTATETYPE {
    D3DRS_ZENABLE = 7,
    D3DRS_ZWRITEENABLE = 14,
    D3DRS_ALPHATESTENABLE = 15,
    D3DRS_SRCBLEND = 19,
    D3DRS_DESTBLEND = 20,
    D3DRS_CULLMODE = 22,
    D3DRS_ZFUNC = 23,
    D3DRS_ALPHAREF = 24,
    D3DRS_ALPHAFUNC = 25,
    D3DRS_ALPHABLENDENABLE = 27,
    D3DRS_FOGENABLE = 28,
    D3DRS_LIGHTING = 137,
    D3DRS_BLENDOP = 171
};

struct IDirect3DDevice9;

// A8R8G8B8 with one level.
struct IDirect3DTexture9 {
    HRESULT LockRect(UINT level, D3DLOCKED_RECT* out, const RECT* area, DWORD flags);
    HRESULT UnlockRect(UINT level);
    ULONG Release();

private:
    friend struct IDirect3DDevice9;
    IDirect3DDevice9* device_ = nullptr;
    unsigned name_ = 0;
    int width_ = 0, height_ = 0;
    std::vector<std::uint32_t> texels_;
};

struct IDirect3DDevice9 {
    // window: an SDL_Window with an OpenGL 4.1 core context. Throws std::runtime_error.
    IDirect3DDevice9(void* window, void* context);
    ~IDirect3DDevice9();
    IDirect3DDevice9(const IDirect3DDevice9&) = delete;
    IDirect3DDevice9& operator=(const IDirect3DDevice9&) = delete;

    HRESULT CreateTexture(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
                          IDirect3DTexture9** out, void* shared);
    HRESULT BeginScene() { return D3D_OK; }
    HRESULT EndScene();
    HRESULT Clear(DWORD count, const void* rects, DWORD flags, D3DCOLOR color, float z, DWORD stencil);
    HRESULT SetTransform(D3DTRANSFORMSTATETYPE which, const D3DMATRIX* matrix);
    HRESULT SetFVF(DWORD format);
    HRESULT SetTexture(DWORD stage, IDirect3DTexture9* texture);
    // A state or value the engine does not use is D3DERR_INVALIDCALL.
    HRESULT SetRenderState(D3DRENDERSTATETYPE state, DWORD value);
    HRESULT SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE state, DWORD value);
    // The textures are always sampled sharp and clamped, the only way the engine asks for.
    HRESULT SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE state, DWORD value);
    HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE type, UINT count, const void* vertices, UINT stride);

    // Not in Direct3D, for platform/window_sdl.cpp: the size of the frame, a picture (0xRRGGBB, rows top to bottom)
    // stretched over a part of it, the frame read back, and the frame shown in the window.
    HRESULT resize(int width, int height);
    HRESULT stretch(const std::uint32_t* pixels, int width, int height, const RECT& to, bool smooth);
    HRESULT read(std::vector<std::uint32_t>& pixels);
    HRESULT present(int window_width, int window_height);

private:
    friend struct IDirect3DTexture9;
    void use() const;  // makes the context current, there may be several windows
    void release();

    void* window_;
    void* context_;
    int width_ = 0, height_ = 0;
    unsigned frame_ = 0, color_ = 0, depth_ = 0;     // the frame
    unsigned picture_frame_ = 0, picture_ = 0;       // for stretch()
    unsigned program_ = 0, array_ = 0, buffer_ = 0;  // for the triangles
    int at_matrix_ = -1, at_screen_ = -1, at_flat_ = -1, at_textured_ = -1, at_diffuse_alpha_ = -1, at_test_ = -1;
    D3DMATRIX view_ = {}, projection_ = {};
    bool flat_ = false;  // vertices in pixels of the frame
    unsigned texture_ = 0;
    DWORD color_op_ = D3DTOP_MODULATE2X, alpha_arg_ = D3DTA_TEXTURE;
    bool alpha_test_ = false;
    DWORD alpha_func_ = D3DCMP_GREATEREQUAL, alpha_ref_ = 0;
    DWORD source_ = D3DBLEND_ONE, destination_ = D3DBLEND_ONE, operation_ = D3DBLENDOP_ADD;
    bool blend_ = false, z_write_ = true, z_test_ = true;
    DWORD z_func_ = D3DCMP_LESSEQUAL, cull_ = D3DCULL_CCW;
};

// The performance display of all games (anvil re/perf.h) on the picture of the window, never in the game's own frame.
// Drawn with what platform/terrain_view.cpp draws with, so one code serves Direct3D and OpenGL (gfx_gl/d3d9.h).
#include <cstring>

#include "core/background.h"
#include "platform/window.h"

namespace fcop {

void Window::setup_performance() {
    performance_.set_level(options_.performance);
    performance_.set_corner(options_.performance_corner);
    performance_.set_allowed(!background_mode());
}

void Window::draw_performance() {
    const SIZE client = client_size();
    const re::perf::Image* image = performance_.image(client.cx, client.cy);
    if (!image) return;
    if (!badge_ || badge_revision_ != image->revision) {
        if (badge_) badge_->Release();
        badge_ = nullptr;
        D3DLOCKED_RECT locked = {};
        if (FAILED(device_->CreateTexture(image->width, image->height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &badge_,
                                          nullptr)) ||
            FAILED(badge_->LockRect(0, &locked, nullptr, 0)))
            return;
        for (int y = 0; y < image->height; ++y)
            std::memcpy(static_cast<char*>(locked.pBits) + static_cast<ptrdiff_t>(y) * locked.Pitch,
                        image->pixels + static_cast<ptrdiff_t>(y) * image->width,
                        static_cast<size_t>(image->width) * sizeof(std::uint32_t));
        badge_->UnlockRect(0);
        badge_revision_ = image->revision;
    }

    struct Corner {
        float x, y, z, rhw;
        std::uint32_t color;
        float u, v;
    };
    // Direct3D 9 puts pixel centres on whole numbers. On a texture the colour 0x80 shows the texel as it is.
    const float left = image->x - 0.5f, right = left + static_cast<float>(image->width * image->scale);
    const float top = image->y - 0.5f, bottom = top + static_cast<float>(image->height * image->scale);
    const auto at = [](float x, float y, float u, float v) { return Corner{x, y, 0, 1, 0xFF808080, u, v}; };
    const Corner quad[] = {at(left, top, 0, 0),    at(right, top, 1, 0), at(left, bottom, 0, 1),
                           at(left, bottom, 0, 1), at(right, top, 1, 0), at(right, bottom, 1, 1)};

    IDirect3DDevice9* d = device_;
    if (FAILED(d->BeginScene())) return;
    d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    d->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    d->SetRenderState(D3DRS_FOGENABLE, FALSE);
    d->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    d->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
    d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    d->SetTexture(0, badge_);
    d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, quad, sizeof(Corner));
    d->SetTexture(0, nullptr);
    d->EndScene();
}

}  // namespace fcop

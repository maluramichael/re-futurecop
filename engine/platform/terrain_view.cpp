#include "platform/terrain_view.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace fcop {
namespace {

constexpr DWORD kVertexFormat = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1;
constexpr float kNear = 0.25f, kFar = 800.0f;

D3DMATRIX view_matrix(const Camera& c) {
    const float sy = std::sin(c.yaw * kDegrees), cy = std::cos(c.yaw * kDegrees);
    const float sp = std::sin(c.pitch * kDegrees), cp = std::cos(c.pitch * kDegrees);
    const float f[3] = {sy * cp, sp, cy * cp}, r[3] = {cy, 0, -sy}, u[3] = {-sy * sp, cp, -cy * sp};
    const float eye[3] = {c.x, c.y, c.z};
    D3DMATRIX m = {};
    for (int i = 0; i < 3; ++i) {
        m.m[i][0] = r[i];
        m.m[i][1] = u[i];
        m.m[i][2] = f[i];
        m.m[3][0] -= r[i] * eye[i];
        m.m[3][1] -= u[i] * eye[i];
        m.m[3][2] -= f[i] * eye[i];
    }
    m.m[3][3] = 1;
    return m;
}

D3DMATRIX projection_matrix(int width, int height, float fov, float ortho) {
    if (ortho > 0) {
        D3DMATRIX flat = {};
        flat.m[0][0] = 2 * ortho / width;
        flat.m[1][1] = 2 * ortho / height;
        flat.m[2][2] = 1 / (kFar - kNear);
        flat.m[3][2] = -kNear / (kFar - kNear);
        flat.m[3][3] = 1;
        flat.m[3][0] = -1.0f / width;  // half a pixel, see below
        flat.m[3][1] = 1.0f / height;
        return flat;
    }
    const float scale = 1.0f / std::tan(fov * kDegrees / 2);
    D3DMATRIX m = {};
    m.m[0][0] = scale * height / width;
    m.m[1][1] = scale;
    m.m[2][2] = kFar / (kFar - kNear);
    m.m[2][3] = 1;
    m.m[3][2] = -kNear * kFar / (kFar - kNear);
    // Direct3D 9 puts the centre of pixel i at i, the original (and the maths here) at i + 0.5: without half a pixel
    // back and up, an edge between two faces lands on the wrong row and shows the edge texel of the face above.
    m.m[2][0] = -1.0f / width;
    m.m[2][1] = 1.0f / height;
    return m;
}

struct Frustum {
    float plane[6][4];
};

// The six planes of what view and projection show (row vectors, depth 0 to 1), each with its inside facing positive.
Frustum frustum_of(const D3DMATRIX& view, const D3DMATRIX& projection) {
    float m[4][4];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            m[i][j] = 0;
            for (int k = 0; k < 4; ++k) m[i][j] += view.m[i][k] * projection.m[k][j];
        }
    Frustum f;
    for (int i = 0; i < 4; ++i) {
        f.plane[0][i] = m[i][3] + m[i][0];
        f.plane[1][i] = m[i][3] - m[i][0];
        f.plane[2][i] = m[i][3] + m[i][1];
        f.plane[3][i] = m[i][3] - m[i][1];
        f.plane[4][i] = m[i][2];
        f.plane[5][i] = m[i][3] - m[i][2];
    }
    return f;
}

bool sees(const Frustum& f, const TerrainChunk& c) {
    for (const auto& p : f.plane) {
        // The corner furthest in the direction of the plane's inside; if it is outside, the whole box is.
        const float x = p[0] >= 0 ? c.hi[0] : c.lo[0], y = p[1] >= 0 ? c.hi[1] : c.lo[1],
                    z = p[2] >= 0 ? c.hi[2] : c.lo[2];
        if (p[0] * x + p[1] * y + p[2] * z + p[3] < 0) return false;
    }
    return true;
}

// count vertices from first on.
void draw_list(IDirect3DDevice9* device, const std::vector<TerrainVertex>& vertices, std::size_t first,
               std::size_t count) {
    constexpr std::size_t kBatch = 20000;  // triangles, below every device's limit
    for (std::size_t at = first; at < first + count; at += kBatch * 3)
        device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, static_cast<UINT>(std::min((first + count - at) / 3, kBatch)),
                                &vertices[at], sizeof(TerrainVertex));
}

void draw_list(IDirect3DDevice9* device, const std::vector<TerrainVertex>& vertices) {
    draw_list(device, vertices, 0, vertices.size());
}

// A square texture of ARGB texels, or nullptr.
IDirect3DTexture9* create_texture(IDirect3DDevice9* device, int side, const std::vector<std::uint32_t>& texels) {
    IDirect3DTexture9* texture = nullptr;
    D3DLOCKED_RECT locked = {};
    if (FAILED(device->CreateTexture(side, side, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr)))
        return nullptr;
    if (FAILED(texture->LockRect(0, &locked, nullptr, 0))) {
        texture->Release();
        return nullptr;
    }
    for (int y = 0; y < side; ++y)
        std::memcpy(static_cast<char*>(locked.pBits) + static_cast<ptrdiff_t>(y) * locked.Pitch,
                    &texels[static_cast<std::size_t>(y) * side], side * sizeof(std::uint32_t));
    texture->UnlockRect(0);
    return texture;
}

}  // namespace

TerrainView::TerrainView(IDirect3DDevice9* device, const Terrain& terrain, const std::vector<Image>& images)
    : device_(device), terrain_(terrain) {
    const auto fail = [this] {
        release();
        throw std::runtime_error("A texture could not be created.");
    };
    for (int page = 0; page < kPages; ++page) {
        const std::vector<std::uint32_t>& texels = terrain.pages[page];
        if (texels.empty()) continue;
        textures_[page] = create_texture(device, kTextureSize, texels);
        if (!textures_[page]) {
            fail();
        }
    }
    for (const Image& image : images)
        if (!add_texture(image.pixels.data(), image.width, image.height)) fail();
}

// Appends to images_.
bool TerrainView::add_texture(const std::uint32_t* texels, int width, int height) {
    IDirect3DTexture9* texture = nullptr;
    D3DLOCKED_RECT locked = {};
    if (width <= 0 || height <= 0 ||
        FAILED(device_->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr)))
        return false;
    images_.push_back(texture);
    if (FAILED(texture->LockRect(0, &locked, nullptr, 0))) return false;
    for (int y = 0; y < height; ++y)
        std::memcpy(static_cast<char*>(locked.pBits) + static_cast<ptrdiff_t>(y) * locked.Pitch,
                    texels + static_cast<std::size_t>(y) * width, width * sizeof(std::uint32_t));
    texture->UnlockRect(0);
    return true;
}

TerrainView::~TerrainView() {
    release();
}

void TerrainView::release() {
    for (IDirect3DTexture9*& texture : textures_) {
        if (texture) texture->Release();
        texture = nullptr;
    }
    for (const auto& sprite : sprites_) sprite.second->Release();
    sprites_.clear();
    for (IDirect3DTexture9* texture : images_) texture->Release();
    images_.clear();
}

void TerrainView::set_sprites(const std::map<int, Sprite>& sprites) {
    for (const auto& [id, sprite] : sprites) {
        IDirect3DTexture9* texture = create_texture(device_, sprite.side, sprite.pixels);
        if (!texture) throw std::runtime_error("A texture of the effects could not be created.");
        sprites_[id] = texture;
    }
}

void TerrainView::set_video(const std::uint32_t* picture) {
    const RECT area = {0, 0, kVideoWidth, kVideoHeight};
    D3DLOCKED_RECT locked = {};
    IDirect3DTexture9* texture = textures_[kVideoPage];
    if (!texture || FAILED(texture->LockRect(0, &locked, &area, 0))) return;
    for (int y = 0; y < kVideoHeight; ++y)
        std::memcpy(static_cast<char*>(locked.pBits) + static_cast<ptrdiff_t>(y) * locked.Pitch,
                    picture + static_cast<std::size_t>(y) * kVideoWidth, kVideoWidth * sizeof(std::uint32_t));
    texture->UnlockRect(0);
}

// Flat triangles in pixels of the frame, over everything.
void TerrainView::draw_overlay(const Overlay& overlay) const {
    struct Screen {
        float x, y, z, rhw;
        std::uint32_t color;
        float u, v;
    };
    std::vector<Screen> out;
    out.reserve(overlay.vertices.size());
    // Direct3D 9 puts pixel centres on whole numbers.
    for (const OverlayVertex& v : overlay.vertices) out.push_back({v.x - 0.5f, v.y - 0.5f, 0, 1, v.color, v.u, v.v});
    IDirect3DDevice9* d = device_;
    d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    d->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    d->SetRenderState(D3DRS_FOGENABLE, FALSE);
    d->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    d->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
    d->SetRenderState(D3DRS_ALPHAREF, 1);
    d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    for (const Overlay::Run& run : overlay.runs) {
        IDirect3DTexture9* texture = nullptr;
        if (run.texture >= kOverlayImages) {
            const std::size_t image = static_cast<std::size_t>(run.texture - kOverlayImages);
            if (image < images_.size()) texture = images_[image];
        } else if (run.texture > 0) {
            texture = textures_[run.texture - 1];
        }
        d->SetTexture(0, texture);
        d->SetRenderState(D3DRS_DESTBLEND, run.add ? D3DBLEND_ONE : D3DBLEND_INVSRCALPHA);
        // On a texture 0x80 shows the texel as it is. Without one the colour itself, its alpha mixes.
        d->SetTextureStageState(0, D3DTSS_COLOROP, texture ? D3DTOP_MODULATE2X : D3DTOP_SELECTARG2);
        d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        d->SetTextureStageState(0, D3DTSS_ALPHAARG1, texture ? D3DTA_TEXTURE : D3DTA_DIFFUSE);
        d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, run.count / 3, &out[run.first], sizeof(Screen));
    }
    d->SetTexture(0, nullptr);
}

bool TerrainView::draw(int width, int height, const Camera& camera, const SceneMesh* still, const SceneMesh* moving,
                       const Overlay* overlay) const {
    IDirect3DDevice9* d = device_;
    if (FAILED(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, kSky, 1.0f, 0)) || FAILED(d->BeginScene()))
        return false;
    const D3DMATRIX view = view_matrix(camera), projection = projection_matrix(width, height, camera.fov, camera.ortho);
    d->SetTransform(D3DTS_VIEW, &view);
    d->SetTransform(D3DTS_PROJECTION, &projection);
    const Frustum view_frustum = frustum_of(view, projection);
    d->SetFVF(kVertexFormat);
    d->SetRenderState(D3DRS_LIGHTING, FALSE);
    d->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
    d->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    d->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);  // a later face in the same plane covers the earlier one
    d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    // The original's colours: 0x80 shows the texel as it is.
    d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
    d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    // Sharp texels, as in the original; filtering would bleed across the packed pages.
    d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

    const auto pass = [&](D3DCMPFUNC test, DWORD reference, bool blend, bool translucent) {
        d->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        d->SetRenderState(D3DRS_ALPHAFUNC, test);
        d->SetRenderState(D3DRS_ALPHAREF, reference);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE, blend);
        d->SetRenderState(D3DRS_ZWRITEENABLE, !blend);
        for (int page = 0; page < kTexturePages; ++page) {
            const std::vector<TerrainVertex>& list =
                translucent ? terrain_.meshes[page].translucent : terrain_.meshes[page].solid;
            d->SetTexture(0, textures_[page]);
            // The pieces in view, neighbours in one call.
            std::size_t from = 0, to = 0;
            const auto flush = [&] {
                if (to > from) draw_list(d, list, from, to - from);
                from = to = 0;
            };
            for (const TerrainChunk& chunk : terrain_.chunks) {
                if (chunk.page != page || chunk.translucent != translucent || !sees(view_frustum, chunk)) continue;
                if (to > from && to != chunk.first) flush();
                if (to == from) from = chunk.first;
                to = chunk.first + chunk.count;
            }
            flush();
        }
    };
    // Models show their front only, as in the original; their faces without a texture take the vertex colour.
    enum class Part { Solid, Translucent, Add };
    const auto models = [&](D3DCMPFUNC test, DWORD reference, bool blend, Part part) {
        d->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        d->SetRenderState(D3DRS_ALPHAFUNC, test);
        d->SetRenderState(D3DRS_ALPHAREF, reference);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE, blend);
        d->SetRenderState(D3DRS_ZWRITEENABLE, !blend);
        for (int i = 0; i < kModelPages; ++i) {
            // What shiny faces reflect lies behind them: that page first.
            const int page = i == 0 ? kMirrorPage : i <= kMirrorPage ? i - 1 : i;
            const bool textured = page < kPages;
            d->SetTexture(0, textured ? textures_[page] : nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, textured ? D3DTOP_MODULATE2X : D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG1, textured ? D3DTA_TEXTURE : D3DTA_DIFFUSE);
            for (const SceneMesh* mesh : {still, moving}) {
                if (!mesh) continue;
                draw_list(d, part == Part::Add     ? mesh->add[page]
                             : part == Part::Solid ? mesh->pages[page].solid
                                                   : mesh->pages[page].translucent);
            }
        }
        d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
        d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    };

    pass(D3DCMP_GREATEREQUAL, 1, false, false);
    models(D3DCMP_GREATEREQUAL, 1, false, Part::Solid);
    pass(D3DCMP_GREATEREQUAL, 0xFF, false, true);  // the solid texels of translucent faces
    if (moving && !moving->mirrors.empty()) {
        // Before the solid texels of the faces they lie behind.
        d->SetRenderState(D3DRS_ALPHAREF, 1);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        d->SetTexture(0, textures_[kMirrorPage]);
        draw_list(d, moving->mirrors);
    }
    models(D3DCMP_GREATEREQUAL, 0xFF, false, Part::Translucent);
    // Taken off what is there: shadows on the ground, then dark smoke.
    const auto take_off = [&](bool on) {
        d->SetRenderState(D3DRS_BLENDOP, on ? D3DBLENDOP_REVSUBTRACT : D3DBLENDOP_ADD);
        d->SetRenderState(D3DRS_SRCBLEND, on ? D3DBLEND_ONE : D3DBLEND_SRCALPHA);
        d->SetRenderState(D3DRS_DESTBLEND, on ? D3DBLEND_ONE : D3DBLEND_INVSRCALPHA);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE, on);
        d->SetRenderState(D3DRS_ZWRITEENABLE, !on);
        d->SetRenderState(D3DRS_CULLMODE, on ? D3DCULL_NONE : D3DCULL_CCW);
    };
    if (moving) {
        take_off(true);
        d->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
        d->SetRenderState(D3DRS_ALPHAREF, 1);
        d->SetTexture(0, nullptr);
        d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        draw_list(d, moving->shadows);
        take_off(false);
        d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
        d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    }
    pass(D3DCMP_LESS, 0xFF, true, true);  // and the mixing ones on top
    models(D3DCMP_LESS, 0xFF, true, Part::Translucent);
    if (moving) {
        // Into the depth only, so that the smoke and the light that follow are hidden there (add_frame).
        d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
        d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        d->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
        d->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
        for (int page = 0; page < kModelPages; ++page) {
            d->SetTexture(0, page < kPages ? textures_[page] : nullptr);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG1, page < kPages ? D3DTA_TEXTURE : D3DTA_DIFFUSE);
            d->SetRenderState(D3DRS_ALPHAREF, 1);
            draw_list(d, moving->cover[page].solid);
            d->SetRenderState(D3DRS_ALPHAREF, 0xFF);
            draw_list(d, moving->cover[page].translucent);
        }
        take_off(true);
        d->SetRenderState(D3DRS_ALPHAREF, 1);
        d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
        d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        for (const auto& [id, vertices] : moving->dark) {
            const auto texture = sprites_.find(id);
            if (texture == sprites_.end()) continue;
            d->SetTexture(0, texture->second);
            draw_list(d, vertices);
        }
        take_off(false);
    }
    d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);  // light: beams and glows
    d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);   // the whole colour, whatever the texel's mixing bit
    models(D3DCMP_GREATEREQUAL, 1, true, Part::Add);
    if (moving) {
        d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        for (const auto& [id, vertices] : moving->sprites) {
            const auto texture = sprites_.find(id);
            if (texture == sprites_.end()) continue;
            d->SetTexture(0, texture->second);
            draw_list(d, vertices);
        }
    }
    d->SetTexture(0, nullptr);
    if (overlay) draw_overlay(*overlay);
    return SUCCEEDED(d->EndScene());
}

}  // namespace fcop

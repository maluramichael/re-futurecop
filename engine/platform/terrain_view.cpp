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

D3DMATRIX projection_matrix(int width, int height, float fov) {
    const float scale = 1.0f / std::tan(fov * kDegrees / 2);
    D3DMATRIX m = {};
    m.m[0][0] = scale * height / width;
    m.m[1][1] = scale;
    m.m[2][2] = kFar / (kFar - kNear);
    m.m[2][3] = 1;
    m.m[3][2] = -kNear * kFar / (kFar - kNear);
    return m;
}

void draw_list(IDirect3DDevice9* device, const std::vector<TerrainVertex>& vertices) {
    constexpr std::size_t kBatch = 20000;  // triangles, below every device's limit
    for (std::size_t at = 0; at < vertices.size(); at += kBatch * 3)
        device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, static_cast<UINT>(std::min((vertices.size() - at) / 3, kBatch)),
                                &vertices[at], sizeof(TerrainVertex));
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

TerrainView::TerrainView(IDirect3DDevice9* device, const Terrain& terrain) : device_(device), terrain_(terrain) {
    for (int page = 0; page < kPages; ++page) {
        const std::vector<std::uint32_t>& texels = terrain.pages[page];
        if (texels.empty()) continue;
        textures_[page] = create_texture(device, kTextureSize, texels);
        if (!textures_[page]) {
            release();
            throw std::runtime_error("A texture of the ground could not be created.");
        }
    }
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
}

void TerrainView::set_sprites(const std::map<int, Sprite>& sprites) {
    for (const auto& [id, sprite] : sprites) {
        IDirect3DTexture9* texture = create_texture(device_, sprite.side, sprite.pixels);
        if (!texture) throw std::runtime_error("A texture of the effects could not be created.");
        sprites_[id] = texture;
    }
}

bool TerrainView::draw(int width, int height, const Camera& camera, const SceneMesh* still,
                       const SceneMesh* moving) const {
    IDirect3DDevice9* d = device_;
    if (FAILED(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, kSky, 1.0f, 0)) || FAILED(d->BeginScene()))
        return false;
    const D3DMATRIX view = view_matrix(camera), projection = projection_matrix(width, height, camera.fov);
    d->SetTransform(D3DTS_VIEW, &view);
    d->SetTransform(D3DTS_PROJECTION, &projection);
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
            const TerrainMesh& mesh = terrain_.meshes[page];
            d->SetTexture(0, textures_[page]);
            draw_list(d, translucent ? mesh.translucent : mesh.solid);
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
        for (int page = 0; page < kModelPages; ++page) {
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
    models(D3DCMP_GREATEREQUAL, 0xFF, false, Part::Translucent);
    pass(D3DCMP_LESS, 0xFF, true, true);  // and the mixing ones on top
    models(D3DCMP_LESS, 0xFF, true, Part::Translucent);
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
    return SUCCEEDED(d->EndScene());
}

}  // namespace fcop

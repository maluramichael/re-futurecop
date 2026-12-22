#pragma once
#ifdef _WIN32
#include <windows.h>
#endif

#include <d3d9.h>

#include <array>
#include <map>

#include "data/effects.h"
#include "data/scene.h"
#include "data/terrain.h"
#include "gfx/camera.h"
#include "gfx/image.h"
#include "gfx/overlay.h"

namespace fcop {

// The colour behind the ground.
constexpr D3DCOLOR kSky = D3DCOLOR_XRGB(24, 40, 56);

// Draws the ground and the models on it with the fixed function pipeline. Its textures live in the managed pool, so a
// device reset keeps them; the view must be gone before the window that owns the device.
class TerrainView {
public:
    // Throws std::runtime_error when a texture cannot be created. images are further textures for the overlay.
    TerrainView(IDirect3DDevice9* device, const Terrain& terrain, const std::vector<Image>& images = {});
    ~TerrainView();
    TerrainView(const TerrainView&) = delete;
    TerrainView& operator=(const TerrainView&) = delete;

    // The textures of the particles, for SceneMesh::sprites.
    void set_sprites(const std::map<int, Sprite>& sprites);

    // The picture on the video screens, kVideoWidth x kVideoHeight 0xAARRGGBB.
    void set_video(const std::uint32_t* picture);

    // Clears the frame and draws the ground, on it the models, and over both the flat overlay in pixels of the
    // frame; the caller presents.
    bool draw(int width, int height, const Camera& camera, const SceneMesh* still = nullptr,
              const SceneMesh* moving = nullptr, const Overlay* overlay = nullptr) const;

private:
    void release();
    void draw_overlay(const Overlay& overlay) const;
    bool add_texture(const std::uint32_t* texels, int width, int height);

    IDirect3DDevice9* device_;
    const Terrain& terrain_;
    std::array<IDirect3DTexture9*, kPages> textures_ = {};
    std::map<int, IDirect3DTexture9*> sprites_;
    std::vector<IDirect3DTexture9*> images_;  // of the overlay, texture ids from kOverlayImages on
};

}  // namespace fcop

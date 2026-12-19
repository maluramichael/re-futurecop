#pragma once
#include <cstdint>
#include <vector>

// Flat triangles laid over a frame, in its pixels: what the displays of a mission are made of. No window.
namespace fcop {

struct OverlayVertex {
    float x, y;
    std::uint32_t color;  // 0xAARRGGBB; on a texture 0x80 per channel shows the texel unchanged
    float u, v;           // 0 to 1
};

// Texture ids: 0 none, 1 and up the texture pages of the terrain (page + 1), from kOverlayImages the further images.
constexpr int kOverlayImages = 100;

struct Overlay {
    struct Run {
        int texture = 0;
        bool add = false;  // adds light instead of mixing by the alpha
        std::uint32_t first = 0, count = 0;
    };
    std::vector<OverlayVertex> vertices;
    std::vector<Run> runs;

    void triangle(int texture, const OverlayVertex& a, const OverlayVertex& b, const OverlayVertex& c,
                  bool add = false) {
        if (runs.empty() || runs.back().texture != texture || runs.back().add != add)
            runs.push_back({texture, add, static_cast<std::uint32_t>(vertices.size()), 0});
        vertices.insert(vertices.end(), {a, b, c});
        runs.back().count += 3;
    }
    // Corners clockwise from top left.
    void quad(int texture, const OverlayVertex (&c)[4], bool add = false) {
        triangle(texture, c[0], c[1], c[2], add);
        triangle(texture, c[0], c[2], c[3], add);
    }
    // A rectangle from (x, y) to (right, bottom) showing the texels (u, v) to (u_end, v_end).
    void rect(float x, float y, float right, float bottom, std::uint32_t color, int texture = 0, float u = 0,
              float v = 0, float u_end = 0, float v_end = 0) {
        quad(texture, {{x, y, color, u, v},
                       {right, y, color, u_end, v},
                       {right, bottom, color, u_end, v_end},
                       {x, bottom, color, u, v_end}});
    }
};

}  // namespace fcop

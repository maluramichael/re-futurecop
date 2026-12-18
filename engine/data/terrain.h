#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "data/mission_file.h"
#include "data/model.h"

// The ground of a mission: texture pages (Cbmp), pieces of 16x16 cells (Ctil) and the grid that places them (Cptc).
// Layout in docs/formate.md.
namespace fcop {

// World units are cells: x to the east, y up, z to the north. The first row of pieces lies at z = 0, later rows
// at negative z.
struct TerrainVertex {
    float x, y, z;
    std::uint32_t color;  // 0xAARRGGBB, 0x80 per channel shows the texel unchanged, 0xFF about twice as bright
    float u, v;
};

constexpr int kTexturePages = 10;  // Cbmp 1 to 10; the ground uses the first eight, models all of them
constexpr int kTextureSize = 256;

// Alpha of a texel: 0 see-through, kTexelBlend mixes half and half on a translucent face and is solid otherwise,
// 0xFF solid.
constexpr std::uint32_t kTexelBlend = 0x7F;

// Triangle list, three vertices each, the front side clockwise on screen (seen in a left-handed view).
struct TerrainMesh {
    std::vector<TerrainVertex> solid, translucent;
};

// A face of the ground as the movement sees it, drawn or not.
struct GroundFace {
    Vec3 v[4];
    std::uint8_t corners = 0;
    std::uint8_t plane = 0;    // 0 floor, 1 to 4 wall planes
    std::uint8_t surface = 0;  // kind of ground: 1 water, 2 deadly, 3 to 5 slippery, bit 6 not solid
};

struct Terrain {
    std::vector<GroundFace> ground;
    std::string error;                                            // empty when every piece was understood
    int width = 0, depth = 0;                                     // size of the map in cells
    std::array<std::vector<std::uint32_t>, kTexturePages> pages;  // kTextureSize squared, 0xAARRGGBB
    std::array<TerrainMesh, kTexturePages> meshes;                // by texture page
    std::size_t pieces = 0, faces = 0;                            // placed pieces and their faces
};

// Which corners of a cell each of the 112 face shapes uses, and how it lies. The table is part of the game
// program and read from the player's FCopLAPD.exe.
struct TileShapes {
    static constexpr int kCount = 112;
    std::uint8_t corner[kCount][4];  // byte offset from the cell's first height: 3 per cell east, 51 south, 1 level
    std::uint8_t kind[kCount];       // bits 0-2: 0 floor, 1 to 4 wall planes
};

// false when the bytes hold no valid table.
bool find_tile_shapes(const std::uint8_t* exe, std::size_t size, TileShapes& out);
bool load_tile_shapes(const std::wstring& exe, TileShapes& out);

Terrain build_terrain(const MissionFile& mission, const TileShapes& shapes);

}  // namespace fcop

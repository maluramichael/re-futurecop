#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "data/mission_file.h"
#include "data/model.h"
#include "data/speech.h"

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
// One further page behind the Cbmp ones takes the radio picture on show (64x48, top left), see TerrainView::set_video.
constexpr int kVideoPage = kTexturePages, kPages = kTexturePages + 1;
constexpr int kMirrorPage = kTexturePages - 1;  // holds the picture shiny faces reflect, see data/mirror.h
constexpr int kTextureSize = 256;

// Alpha of a texel: 0 see-through, kTexelBlend mixes half and half on a translucent face and is solid otherwise,
// 0xFF solid.
constexpr std::uint32_t kTexelBlend = 0x7F;

// Triangle list, three vertices each, the front side clockwise on screen (seen in a left-handed view).
struct TerrainMesh {
    std::vector<TerrainVertex> solid, translucent;
};

// The vertices one piece of the map put into one list of one page: a run of the list and the box around it, so a
// view can skip what the camera does not see.
struct TerrainChunk {
    std::uint8_t page = 0;
    bool translucent = false;
    std::uint32_t first = 0, count = 0;  // vertices
    float lo[3] = {}, hi[3] = {};
};

// A face of the ground as the movement sees it, drawn or not.
struct GroundFace {
    Vec3 v[4];
    std::uint8_t corners = 0;
    std::uint8_t plane = 0;    // 0 floor, 1 to 4 wall planes
    std::uint8_t surface = 0;  // kind of ground: 1 water, 2 deadly, 3 to 5 slippery, bit 6 not solid
};

// What changes about one corner of a face over time: water, scrolling and animated textures.
struct MovingVertex {
    std::uint32_t vertex;      // place in the list of its page
    std::uint8_t page;         //
    bool translucent;          // which of the two lists
    std::uint8_t u, v;         // texel in the file
    std::int8_t scroll_u = 0;  // speed, 0 stands still
    std::int8_t scroll_v = 0;  //
    std::int16_t wave = -1;    // water: index into Terrain::waves, -1 keeps the colour
    std::uint8_t point = 0;    // water: corner of the 16x16 brightness field, x + 16 * south
    std::uint8_t frames = 0;   // animated texture: number of pictures, 0 has none
    std::uint8_t corners = 0;  // texel pairs per picture
    std::uint16_t ticks = 0;   // per picture, in 1/300 s
    std::uint32_t first = 0;   // this corner's u in the first picture, index into Terrain::frame_texels
};

struct Terrain {
    std::vector<GroundFace> ground;
    std::string error;                                     // empty when every piece was understood
    int width = 0, depth = 0;                              // size of the map in cells
    int border = 0;                                        // cells along each edge that are seen but cannot be entered
    std::array<std::vector<std::uint32_t>, kPages> pages;  // kTextureSize squared, 0xAARRGGBB
    std::array<TerrainMesh, kTexturePages> meshes;         // by texture page
    std::size_t pieces = 0, faces = 0;                     // placed pieces and their faces
    std::vector<MovingVertex> moving;
    std::vector<TerrainChunk> chunks;        // by piece, runs of the lists of meshes
    std::vector<std::uint32_t> waves;        // the different water effects (SLFX) of the map
    std::vector<std::uint8_t> frame_texels;  // u, v pairs of the animated textures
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

// The texels of a Cbmp, kTextureSize squared. false when it is not one.
bool load_page(const Resource& r, std::vector<std::uint32_t>& out);

// The ground as it looks at second 0.
Terrain build_terrain(const MissionFile& mission, const TileShapes& shapes);

// Moves water and textures to where they are after the given time. Only the vertices in Terrain::moving change.
void animate_terrain(Terrain& terrain, float seconds);

}  // namespace fcop

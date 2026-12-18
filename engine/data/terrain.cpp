#include "data/terrain.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

namespace fcop {
namespace {

using Bytes = std::vector<std::uint8_t>;

std::uint32_t u16(const std::uint8_t* p) {
    return p[0] | (p[1] << 8);
}

std::uint32_t u32(const std::uint8_t* p) {
    return u16(p) | (u16(p + 2) << 16);
}

struct Chunk {
    const std::uint8_t* data = nullptr;  // behind tag and size
    std::size_t size = 0;
};

// The chunks inside a resource by tag in reading order. Empty when the sizes do not add up.
std::map<std::string, Chunk> chunks(const Bytes& bytes) {
    std::map<std::string, Chunk> out;
    for (std::size_t at = 0; at < bytes.size();) {
        if (bytes.size() - at < 8) return {};
        const std::uint8_t* c = bytes.data() + at;
        const std::size_t length = u32(c + 4);
        if (length < 8 || length > bytes.size() - at) return {};
        const std::string tag{static_cast<char>(c[3]), static_cast<char>(c[2]), static_cast<char>(c[1]),
                              static_cast<char>(c[0])};
        out[tag] = {c + 8, length - 8};
        at += length;
    }
    return out;
}

bool load_page(const Resource& r, std::vector<std::uint32_t>& out) {
    const auto found = chunks(r.data);
    const auto px = found.find("PX16");
    constexpr std::size_t kTexels = static_cast<std::size_t>(kTextureSize) * kTextureSize;
    if (px == found.end() || px->second.size != kTexels * 2) return false;
    out.resize(kTexels);
    for (std::size_t i = 0; i < kTexels; ++i) {
        const std::uint32_t v = u16(px->second.data + i * 2);
        const auto wide = [](std::uint32_t five) { return (five << 3) | (five >> 2); };
        const std::uint32_t alpha = v == 0 ? 0 : (v & 0x8000) ? kTexelBlend : 0xFF;
        out[i] = (alpha << 24) | (wide((v >> 10) & 31) << 16) | (wide((v >> 5) & 31) << 8) | wide(v & 31);
    }
    return true;
}

std::uint32_t rgb(std::uint32_t r, std::uint32_t g, std::uint32_t b) {
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

std::uint32_t grey(std::uint32_t v) {
    return rgb(v, v, v);
}

// A 15 bit colour of a piece's table; bit 15 doubles it.
std::uint32_t table_colour(std::uint32_t c) {
    if (c & 0x8000) return rgb((c >> 7) & 0xF8, (c >> 2) & 0xF8, (c << 3) & 0xF8);
    return rgb((c >> 8) & 0x7C, (c >> 3) & 0x7C, (c << 2) & 0x7C);
}

// A piece, checked against its size before anything is read.
struct Piece {
    const std::uint8_t* sect = nullptr;
    const std::uint8_t* tiles = nullptr;
    const std::uint8_t* uvs = nullptr;
    const std::uint8_t* colours = nullptr;
    const std::uint8_t* textures = nullptr;
    std::size_t tile_count = 0, uv_count = 0, colour_count = 0, texture_count = 0;
    std::uint32_t wave = 0x80;  // brightness of the animated faces (water), without their motion
};

constexpr std::size_t kTileList = 0x5C8;
// Four bytes, the kinds of ground a face of the piece picks with two bits; 0 picks none.
constexpr std::size_t kSurfaces = 0x368;

const char* open_piece(const Resource& r, Piece& p) {
    const auto found = chunks(r.data);
    const auto sect = found.find("Sect");
    if (sect == found.end() || sect->second.size < kTileList) return "has no Sect chunk";
    const std::uint8_t* b = sect->second.data;
    const std::size_t size = sect->second.size;
    p.sect = b;
    p.colour_count = u16(b);
    p.uv_count = u16(b + 2);
    p.tile_count = u16(b + 0x3C2);
    const std::size_t before = kTileList + p.tile_count * 4 + p.uv_count * 2 + p.colour_count * 2;
    if (before > size) return "is shorter than its lists";
    p.tiles = b + kTileList;
    p.uvs = p.tiles + p.tile_count * 4;
    p.colours = p.uvs + p.uv_count * 2;
    p.textures = p.colours + p.colour_count * 2;
    p.texture_count = (size - before) / 2;
    const auto slfx = found.find("SLFX");
    if (slfx != found.end() && slfx->second.size >= 4) p.wave = (u32(slfx->second.data) >> 8) & 0xFF;
    return nullptr;
}

struct Point {
    float x, y, z;
};

float facing(const TerrainVertex& a, const TerrainVertex& b, const TerrainVertex& c, const Point& side) {
    const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
    const float vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    return (uy * vz - uz * vy) * side.x + (uz * vx - ux * vz) * side.y + (ux * vy - uy * vx) * side.z;
}

// The triangles of a face, wound so that they show towards side.
void add_face(std::vector<TerrainVertex>& out, const TerrainVertex (&v)[4], int corners, const Point& side) {
    for (int i = 1; i + 1 < corners; ++i) {
        const bool front = facing(v[0], v[i], v[i + 1], side) >= 0;
        out.push_back(v[0]);
        out.push_back(v[front ? i : i + 1]);
        out.push_back(v[front ? i + 1 : i]);
    }
}

// One face of a piece at cell (x, z) of the piece whose first cell is (east, south). nullptr when understood.
const char* add_tile(Terrain& out, const TileShapes& shapes, const Piece& p, std::uint32_t tile, int x, int z, int east,
                     int south) {
    const std::size_t uv = (tile >> 1) & 0x3FF, shape = (tile >> 15) & 0x7F, texture = tile >> 22;
    if (shape >= TileShapes::kCount) return "uses an unknown face shape";
    if (texture >= p.texture_count) return "uses a texture entry it does not have";
    const std::uint32_t entry = u16(p.textures + texture * 2);
    const std::uint32_t mode = entry >> 13, page = (entry >> 8) & 7;
    const int corners = (mode & 1) ? 4 : 3;
    if (uv + corners > p.uv_count) return "uses texture coordinates it does not have";
    if (out.pages[page].empty()) return "uses a texture page the mission does not have";

    std::uint32_t colour[4];
    if (mode < 2) {
        std::fill(colour, colour + 4, grey(entry & 0xFC));
    } else if (mode < 4) {
        if (texture + 1 >= p.texture_count) return "uses a texture entry it does not have";
        const std::uint32_t next = u16(p.textures + texture * 2 + 2), both = (entry << 16) | next;
        colour[0] = grey(entry & 0xFC);
        colour[1] = grey(((both >> 12) & 0x3F) << 2);
        colour[2] = grey(((both >> 6) & 0x3F) << 2);
        colour[3] = grey((next & 0x3F) << 2);
    } else if (mode < 6) {
        const std::size_t words = corners == 4 ? 3 : 2;
        if (texture + words > p.texture_count) return "uses a texture entry it does not have";
        const std::uint32_t next = u16(p.textures + texture * 2 + 2);
        const std::uint32_t last = corners == 4 ? u16(p.textures + texture * 2 + 4) >> 8 : 0;
        const std::uint32_t index[4] = {entry & 0xFF, next >> 8, next & 0xFF, last};
        for (int i = 0; i < corners; ++i) {
            if (index[i] >= p.colour_count) return "uses a colour it does not have";
            colour[i] = table_colour(u16(p.colours + index[i] * 2));
        }
    } else {
        std::fill(colour, colour + 4, grey(p.wave));
    }

    TerrainVertex v[4] = {};
    for (int i = 0; i < corners; ++i) {
        const int corner = shapes.corner[shape][i];
        const int px = x + corner % 51 / 3, pz = z + corner / 51, level = corner % 3;
        const auto height = static_cast<std::int8_t>(p.sect[4 + (pz * 17 + px) * 3 + level]);
        v[i].x = static_cast<float>(east + px);
        v[i].y = static_cast<float>(height) / 32.0f;
        v[i].z = -static_cast<float>(south + pz);
        v[i].color = colour[i];
        v[i].u = (p.uvs[(uv + i) * 2] + 0.5f) / kTextureSize;
        v[i].v = (p.uvs[(uv + i) * 2 + 1] + 0.5f) / kTextureSize;
    }

    GroundFace face;
    face.corners = static_cast<std::uint8_t>(corners);
    face.plane = static_cast<std::uint8_t>(shapes.kind[shape] & 7);
    const std::size_t kind = (tile >> 13) & 3;
    face.surface = kind ? p.sect[kSurfaces + kind] : 0;
    for (int i = 0; i < corners; ++i) face.v[i] = {v[i].x, v[i].y, v[i].z};
    out.ground.push_back(face);

    TerrainMesh& mesh = out.meshes[page];
    std::vector<TerrainVertex>& list = (entry & 0x1000) ? mesh.translucent : mesh.solid;
    const int plane = shapes.kind[shape] & 7;
    if (plane == 0) {
        add_face(list, v, corners, {0, 1, 0});
        if (!(tile & 0x800)) add_face(list, v, corners, {0, -1, 0});
    } else {
        // Across the wall planes: north-south, east-west and the two diagonals.
        static constexpr Point kAcross[4] = {{0, 0, -1}, {1, 0, 0}, {1, 0, -1}, {-1, 0, -1}};
        const Point& n = kAcross[plane - 1];
        if (tile & 0x800) add_face(list, v, corners, {-n.x, -n.y, -n.z});
        if (tile & 0x1000) add_face(list, v, corners, n);
    }
    ++out.faces;
    return nullptr;
}

const char* add_piece(Terrain& out, const TileShapes& shapes, const Resource& r, int east, int south) {
    Piece p;
    if (const char* bad = open_piece(r, p)) return bad;
    for (int cell = 0; cell < 256; ++cell) {
        const std::uint32_t entry = u16(p.sect + 0x3C4 + cell * 2);
        const std::size_t first = entry >> 6, count = entry & 0x3F;
        if (first + count > p.tile_count) return "names faces it does not have";
        for (std::size_t i = first; i < first + count; ++i)
            if (const char* bad = add_tile(out, shapes, p, u32(p.tiles + i * 4), cell % 16, cell / 16, east, south))
                return bad;
    }
    ++out.pieces;
    return nullptr;
}

}  // namespace

bool find_tile_shapes(const std::uint8_t* exe, std::size_t size, TileShapes& out) {
    // The first two shapes of the table: the two halves of a flat cell.
    static constexpr std::uint8_t kStart[8] = {3, 54, 51, 3, 0, 3, 51, 0};
    constexpr std::size_t kTable = TileShapes::kCount * 5;
    const std::uint8_t* end = exe + size;
    const std::uint8_t* at = std::search(exe, end, kStart, kStart + sizeof(kStart));
    if (static_cast<std::size_t>(end - at) < kTable) return false;
    std::memcpy(out.corner, at, sizeof(out.corner));
    std::memcpy(out.kind, at + sizeof(out.corner), sizeof(out.kind));
    for (int shape = 0; shape < TileShapes::kCount; ++shape) {
        if ((out.kind[shape] & 7) > 4) return false;
        for (const std::uint8_t corner : out.corner[shape])
            if (corner >= 102 || corner % 51 >= 6) return false;
    }
    return true;
}

bool load_tile_shapes(const std::wstring& exe, TileShapes& out) {
    FILE* f = _wfopen(exe.c_str(), L"rb");
    if (!f) return false;
    // The program has under 1 MB.
    Bytes bytes(4u << 20);
    bytes.resize(std::fread(bytes.data(), 1, bytes.size(), f));
    std::fclose(f);
    return find_tile_shapes(bytes.data(), bytes.size(), out);
}

Terrain build_terrain(const MissionFile& mission, const TileShapes& shapes) {
    Terrain out;
    const auto fail = [&out](const std::string& what) {
        out.error = what;
        return out;
    };
    for (int page = 0; page < kTexturePages; ++page)
        if (const Resource* r = find_resource(mission.resources, "Cbmp", page + 1))
            if (!load_page(*r, out.pages[page])) return fail("Cbmp " + std::to_string(page + 1) + " is damaged");

    const Resource* map = nullptr;
    for (const Resource& r : mission.resources)
        if (r.type == "Cptc") map = &r;
    if (!map) return fail("the mission has no map (Cptc)");
    const auto found = chunks(map->data);
    const auto grdb = found.find("GRDB");
    constexpr std::size_t kGrid = 0x28;
    if (grdb == found.end() || grdb->second.size < kGrid) return fail("Cptc has no grid");
    const std::uint8_t* b = grdb->second.data;
    const std::size_t columns = u32(b + 8), rows = u32(b + 12);
    if (columns < 2 || rows < 2 || columns > 64 || rows > 64 || grdb->second.size != kGrid + columns * rows * 4)
        return fail("Cptc has an impossible size");
    // The last column and row of the grid are empty.
    out.width = static_cast<int>(columns - 1) * 16;
    out.depth = static_cast<int>(rows - 1) * 16;
    for (std::size_t row = 0; row < rows; ++row)
        for (std::size_t column = 0; column < columns; ++column) {
            const std::uint32_t cell = u32(b + kGrid + (row * columns + column) * 4);
            if (cell == 0) continue;
            const std::string name = "Ctil " + std::to_string(cell >> 2);
            const Resource* r = (cell & 3) ? nullptr : find_resource(mission.resources, "Ctil", cell >> 2);
            if (!r) return fail("Cptc names a piece the mission does not have: " + name);
            if (const char* bad = add_piece(out, shapes, *r, static_cast<int>(column) * 16, static_cast<int>(row) * 16))
                return fail(name + " " + bad);
        }
    return out;
}

}  // namespace fcop

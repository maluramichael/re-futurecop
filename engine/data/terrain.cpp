#include "data/terrain.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

#include "core/os.h"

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

// A 15 bit texel as 0xRRGGBB.
std::uint32_t colour_of(std::uint32_t v) {
    const auto wide = [](std::uint32_t five) { return (five << 3) | (five >> 2); };
    return (wide((v >> 10) & 31) << 16) | (wide((v >> 5) & 31) << 8) | wide(v & 31);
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
    const std::uint8_t* animations = nullptr;  // ScTA: entries of 16 bytes, their pictures behind them
    std::size_t animation_count = 0;
    bool water = false;
    std::uint32_t wave = 0;  // SLFX
};

constexpr std::size_t kTileList = 0x5C8;
// Every cell of the map may repeat the same piece. The real missions have at most about 121,000 faces.
constexpr int kMostFaces = 500000;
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
    if (slfx != found.end()) {
        if (slfx->second.size < 4) return "has a short SLFX chunk";
        p.water = true;
        p.wave = u32(slfx->second.data);
        if (p.wave >> 28 > 1) return "has an unknown water effect";
    }
    const auto scta = found.find("ScTA");
    if (scta != found.end()) {
        const std::uint8_t* a = scta->second.data;
        const std::size_t length = scta->second.size;
        if (length < 4 || u32(a) > (length - 4) / 16) return "has a short ScTA chunk";
        p.animations = a + 4;
        p.animation_count = u32(a);
        const std::size_t behind = 4 + p.animation_count * 16;
        for (std::size_t i = 0; i < p.animation_count; ++i) {
            const std::uint8_t* e = p.animations + i * 16;
            const std::size_t frames = e[0], corners = (e[3] & 1) ? 4 : 3;
            const std::size_t at = u32(e + 8), target = u32(e + 12);
            // Every animation on the CD runs backwards from its first picture.
            if (frames == 0 || e[1] != 0 || e[2] != 1 || (e[3] & 6) || u16(e + 4) == 0 || u16(e + 6) != 0)
                return "has an unknown texture animation";
            if (at > length - behind || frames * corners * 2 > length - behind - at || (target & 1) ||
                target / 2 + corners > p.uv_count)
                return "has a texture animation outside its data";
        }
    }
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

// The corners of the triangles of a face, wound so that they show towards side.
void add_face(std::vector<int>& out, const TerrainVertex (&v)[4], int corners, const Point& side) {
    for (int i = 1; i + 1 < corners; ++i) {
        const bool front = facing(v[0], v[i], v[i + 1], side) >= 0;
        out.push_back(0);
        out.push_back(front ? i : i + 1);
        out.push_back(front ? i + 1 : i);
    }
}

// What moves about corner i of a face, apart from its colour.
MovingVertex moving_corner(Terrain& out, const Piece& p, std::size_t pair) {
    MovingVertex m = {};
    m.wave = -1;
    for (std::size_t i = 0; i < p.animation_count; ++i) {
        const std::uint8_t* e = p.animations + i * 16;
        const std::size_t corners = (e[3] & 1) ? 4 : 3, target = u32(e + 12) / 2;
        if (pair < target || pair >= target + corners) continue;
        m.frames = e[0];
        m.corners = static_cast<std::uint8_t>(corners);
        m.ticks = static_cast<std::uint16_t>(u16(e + 4));
        m.first = static_cast<std::uint32_t>(out.frame_texels.size());
        const std::uint8_t* pictures = p.animations + p.animation_count * 16 + u32(e + 8);
        const std::size_t size = m.frames * corners * 2;
        // All corners of an animation share one copy of its pictures.
        const auto found = std::search(out.frame_texels.begin(), out.frame_texels.end(), pictures, pictures + size);
        if (found == out.frame_texels.end())
            out.frame_texels.insert(out.frame_texels.end(), pictures, pictures + size);
        else
            m.first = static_cast<std::uint32_t>(found - out.frame_texels.begin());
        m.first += static_cast<std::uint32_t>((pair - target) * 2);
    }
    return m;
}

// Which corner of the cell's brightness field corner i of a water face takes: bit 0 east, bit 1 south.
int water_corner(std::uint32_t entry, int i) {
    static constexpr int kQuad[4] = {0, 1, 3, 2};
    static constexpr int kTriangle[4][3] = {{0, 1, 2}, {1, 3, 2}, {0, 3, 2}, {0, 1, 3}};
    return (entry >> 13) == 7 ? kQuad[i] : kTriangle[std::min(entry & 7u, 3u)][i];
}

// One face of a piece at cell (x, z) of the piece whose first cell is (east, south). nullptr when understood.
const char* add_tile(Terrain& out, const TileShapes& shapes, const Piece& p, std::uint32_t tile, int x, int z, int east,
                     int south) {
    if (out.faces >= kMostFaces) return "is one face too many for a map";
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
        std::fill(colour, colour + 4, grey(0x80));  // water, see animate_terrain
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

    std::vector<int> order;
    const int plane = shapes.kind[shape] & 7;
    if (plane == 0) {
        add_face(order, v, corners, {0, 1, 0});
        if (!(tile & 0x800)) add_face(order, v, corners, {0, -1, 0});
    } else {
        // Across the wall planes: north-south, east-west and the two diagonals.
        static constexpr Point kAcross[4] = {{0, 0, -1}, {1, 0, 0}, {1, 0, -1}, {-1, 0, -1}};
        const Point& n = kAcross[plane - 1];
        if (tile & 0x800) add_face(order, v, corners, {-n.x, -n.y, -n.z});
        if (tile & 0x1000) add_face(order, v, corners, n);
    }

    std::int16_t wave = -1;
    if (mode >= 6 && p.water) {
        const auto found = std::find(out.waves.begin(), out.waves.end(), p.wave);
        wave = static_cast<std::int16_t>(found - out.waves.begin());
        if (found == out.waves.end()) out.waves.push_back(p.wave);
    }
    MovingVertex m[4] = {};
    bool moves[4] = {};
    for (int i = 0; i < corners; ++i) {
        m[i] = moving_corner(out, p, uv + i);
        m[i].page = static_cast<std::uint8_t>(page);
        m[i].translucent = (entry & 0x1000) != 0;
        m[i].u = p.uvs[(uv + i) * 2];
        m[i].v = p.uvs[(uv + i) * 2 + 1];
        if (entry & 0x800) {
            m[i].scroll_u = static_cast<std::int8_t>(p.sect[0x3C0]);
            m[i].scroll_v = static_cast<std::int8_t>(p.sect[0x3C1]);
        }
        if (wave >= 0) {
            const int corner = water_corner(entry, i);
            m[i].wave = wave;
            m[i].point = static_cast<std::uint8_t>(((x + (corner & 1)) & 15) + 16 * ((z + (corner >> 1)) & 15));
        }
        moves[i] = m[i].frames || m[i].scroll_u || m[i].scroll_v || m[i].wave >= 0;
    }
    TerrainMesh& mesh = out.meshes[page];
    std::vector<TerrainVertex>& list = (entry & 0x1000) ? mesh.translucent : mesh.solid;
    for (const int i : order) {
        if (moves[i]) {
            m[i].vertex = static_cast<std::uint32_t>(list.size());
            out.moving.push_back(m[i]);
        }
        list.push_back(v[i]);
    }
    ++out.faces;
    return nullptr;
}

const char* add_piece(Terrain& out, const TileShapes& shapes, const Resource& r, int east, int south) {
    Piece p;
    if (const char* bad = open_piece(r, p)) return bad;
    std::size_t before[kTexturePages][2];
    for (int page = 0; page < kTexturePages; ++page) {
        before[page][0] = out.meshes[page].solid.size();
        before[page][1] = out.meshes[page].translucent.size();
    }
    for (int cell = 0; cell < 256; ++cell) {
        const std::uint32_t entry = u16(p.sect + 0x3C4 + cell * 2);
        const std::size_t first = entry >> 6, count = entry & 0x3F;
        if (first + count > p.tile_count) return "names faces it does not have";
        for (std::size_t i = first; i < first + count; ++i)
            if (const char* bad = add_tile(out, shapes, p, u32(p.tiles + i * 4), cell % 16, cell / 16, east, south))
                return bad;
    }
    ++out.pieces;
    // Every list got the piece's faces in one run.
    for (int page = 0; page < kTexturePages; ++page)
        for (int list = 0; list < 2; ++list) {
            const std::vector<TerrainVertex>& vertices = list ? out.meshes[page].translucent : out.meshes[page].solid;
            if (vertices.size() == before[page][list]) continue;
            TerrainChunk chunk;
            chunk.page = static_cast<std::uint8_t>(page);
            chunk.translucent = list == 1;
            chunk.first = static_cast<std::uint32_t>(before[page][list]);
            chunk.count = static_cast<std::uint32_t>(vertices.size() - before[page][list]);
            for (int axis = 0; axis < 3; ++axis) chunk.lo[axis] = chunk.hi[axis] = (&vertices[chunk.first].x)[axis];
            for (std::size_t i = chunk.first; i < vertices.size(); ++i)
                for (int axis = 0; axis < 3; ++axis) {
                    chunk.lo[axis] = std::min(chunk.lo[axis], (&vertices[i].x)[axis]);
                    chunk.hi[axis] = std::max(chunk.hi[axis], (&vertices[i].x)[axis]);
                }
            out.chunks.push_back(chunk);
        }
    return nullptr;
}

// Texels a scrolling texture has moved by. Speeds up to 32 wrap after 28 texels, higher ones jump between two
// places, negative ones run the other way.
int scrolled(int speed, std::uint32_t ticks) {
    if (speed == 0) return 0;
    if (speed > 32) return ((speed - 32) * ticks & 0x400) ? 28 : 0;
    const int way = static_cast<int>((static_cast<std::uint32_t>(std::abs(speed)) * ticks >> 6) % 28);
    return speed > 0 ? way : 27 - way;
}

std::uint32_t scramble(std::uint32_t n) {
    n = (n ^ (n >> 16)) * 0x45D9F3Bu;
    n = (n ^ (n >> 16)) * 0x45D9F3Bu;
    return n ^ (n >> 16);
}

// The brightness of the 16x16 corners of a piece's water.
void water_field(std::uint32_t effect, std::uint32_t ticks, std::array<std::uint8_t, 256>& out) {
    const int base = (effect >> 8) & 0xFF;
    if (effect >> 28 == 0) {
        // A sine wave running over the piece: speed, length, height and whether it runs diagonally.
        const std::uint32_t length = (effect >> 16) & 0xF, step = 0x100u << length, turn = (0x1000u << length) - 1;
        const std::uint32_t height = ((effect >> 20) & 0xF) + 8;
        const bool diagonal = (effect >> 24) & 0xF;
        const std::uint32_t phase = (effect & 0xFF) * ticks;
        for (int z = 0; z < 16; ++z)
            for (int x = 0; x < 16; ++x) {
                const std::uint32_t angle = (phase + (15 - x + (diagonal ? 15 - z : 0)) * step) & turn;
                // Only the first of the turns a longer wave has holds a swell, the rest is flat.
                int swell = 0;
                if (angle < 0x1000)
                    swell = static_cast<int>(std::lround(std::sin(angle * 3.14159265358979 / 2048) * 32768)) * 2;
                out[z * 16 + x] = static_cast<std::uint8_t>(std::clamp(base + (swell >> height), 0, 255));
            }
    } else {
        // Every corner rises and falls on its own, one step each 4 ticks, up to a height of 64 to 127.
        // ponytail: the original draws a new height for every rise, here each corner keeps one, so that a time
        // always gives the same picture.
        const std::uint32_t shift = effect & 3;
        for (std::uint32_t i = 0; i < 256; ++i) {
            const std::uint32_t peak = 64 + (scramble(i + 1) & 0x3F);
            const std::uint32_t at = (scramble(i + 257) + ticks / 4) % (peak * 2);
            const std::uint32_t swell = at > peak ? peak * 2 - at : at;
            out[i] = static_cast<std::uint8_t>(std::min(255u, base + (swell >> shift)));
        }
    }
}

}  // namespace

bool load_page(const Resource& r, std::vector<std::uint32_t>& out) {
    const auto found = chunks(r.data);
    const auto px = found.find("PX16");
    constexpr std::size_t kTexels = static_cast<std::size_t>(kTextureSize) * kTextureSize;
    if (px == found.end() || px->second.size != kTexels * 2) return false;
    out.resize(kTexels);
    for (std::size_t i = 0; i < kTexels; ++i) {
        const std::uint32_t v = u16(px->second.data + i * 2);
        const std::uint32_t alpha = v == 0 ? 0 : (v & 0x8000) ? kTexelBlend : 0xFF;
        out[i] = (alpha << 24) | colour_of(v);
    }
    return true;
}

void animate_terrain(Terrain& terrain, float seconds) {
    const auto ticks = static_cast<std::uint32_t>(static_cast<double>(seconds) * 300);
    std::vector<std::array<std::uint8_t, 256>> fields(terrain.waves.size());
    for (std::size_t i = 0; i < fields.size(); ++i) water_field(terrain.waves[i], ticks, fields[i]);
    for (const MovingVertex& m : terrain.moving) {
        TerrainMesh& mesh = terrain.meshes[m.page];
        TerrainVertex& out = (m.translucent ? mesh.translucent : mesh.solid)[m.vertex];
        int u = m.u, v = m.v;
        if (m.frames) {
            const std::uint32_t picture = m.frames - 1 - (ticks / m.ticks) % m.frames;
            const std::size_t at = m.first + picture * m.corners * 2;
            u = terrain.frame_texels[at];
            v = terrain.frame_texels[at + 1];
        }
        u += scrolled(m.scroll_u, ticks);
        v += scrolled(m.scroll_v, ticks);
        out.u = (u + 0.5f) / kTextureSize;
        out.v = (v + 0.5f) / kTextureSize;
        if (m.wave >= 0) out.color = grey(fields[m.wave][m.point]);
    }
}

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

    out.pages[kVideoPage].assign(static_cast<std::size_t>(kTextureSize) * kTextureSize, 0);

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
    const std::size_t border = u32(b + 28);
    if (border > 64 || 2 * border >= std::min(columns, rows) - 1) return fail("Cptc has an impossible border");
    out.border = static_cast<int>(border) * 16;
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
    animate_terrain(out, 0);
    return out;
}

}  // namespace fcop

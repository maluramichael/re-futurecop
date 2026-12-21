#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "data/mission_file.h"
#include "data/terrain.h"
#include "platform/terrain_view.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

using Bytes = std::vector<std::uint8_t>;

void put16(Bytes& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v));
    out.push_back(static_cast<std::uint8_t>(v >> 8));
}

void put32(Bytes& out, std::uint32_t v) {
    put16(out, v);
    put16(out, v >> 16);
}

Bytes chunk(const char* tag, const Bytes& body) {
    Bytes out;
    for (int i = 3; i >= 0; --i) out.push_back(static_cast<std::uint8_t>(tag[i]));
    put32(out, static_cast<std::uint32_t>(body.size() + 8));
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

// One piece whose first cell holds a floor quad and a wall quad.
fcop::MissionFile small_mission() {
    Bytes px;
    put16(px, 0);       // see-through
    put16(px, 0x801F);  // mixing blue
    for (int i = 2; i < 256 * 256; ++i) put16(px, 0x7C00);

    Bytes grid(0x28, 0);
    grid[8] = grid[12] = 2;
    for (const std::uint32_t cell : {1u << 2, 0u, 0u, 0u}) put32(grid, cell);

    Bytes sect(0x5C8, 0);
    sect[0] = 1;  // colours
    sect[2] = 4;  // texture coordinate pairs
    sect[0x3C2] = 2;
    sect[4] = 32;     // height of the first point: one cell up
    sect[0x3C4] = 2;  // first cell: faces 0 and 1
    put32(sect, (0u << 22) | (0u << 15) | 0x800);
    put32(sect, (1u << 22) | (1u << 15) | 0x1800 | 1);
    for (int i = 0; i < 8; ++i) sect.push_back(static_cast<std::uint8_t>(i));
    put16(sect, 0x001F);           // colour 0: blue
    put16(sect, 0x2000 | 0x80);    // flat grey quad, page 1
    put16(sect, 0xA000 | 0x1000);  // translucent quad with colours from the table
    put16(sect, 0);
    put16(sect, 0);

    fcop::MissionFile m;
    m.resources.push_back({"Cbmp", 1, {}, chunk("PX16", px)});
    m.resources.push_back({"Cptc", 1, {}, chunk("GRDB", grid)});
    m.resources.push_back({"Ctil", 1, {}, chunk("Sect", sect)});
    return m;
}

fcop::TileShapes small_shapes() {
    fcop::TileShapes shapes = {};
    const std::uint8_t floor[4] = {0, 3, 54, 51}, wall[4] = {0, 51, 52, 1};
    for (int i = 0; i < 4; ++i) {
        shapes.corner[0][i] = floor[i];
        shapes.corner[1][i] = wall[i];
    }
    shapes.kind[1] = 2;
    return shapes;
}

// One piece with four floor quads in a row: water, scrolling, animated (three pictures) and standing still.
fcop::MissionFile moving_mission(std::uint32_t slfx, std::uint32_t animation_kind = 1) {
    fcop::MissionFile m = small_mission();
    Bytes sect(0x5C8, 0);
    sect[2] = 16;  // texture coordinate pairs
    sect[0x3C0] = 8;
    sect[0x3C1] = static_cast<std::uint8_t>(-8);
    sect[0x3C2] = 4;
    for (std::uint32_t cell = 0; cell < 4; ++cell) {
        sect[0x3C4 + cell * 2] = static_cast<std::uint8_t>((cell << 6) | 1);
        sect[0x3C5 + cell * 2] = static_cast<std::uint8_t>(cell >> 2);
    }
    for (std::uint32_t face = 0; face < 4; ++face) put32(sect, (face << 22) | ((face * 4) << 1) | 0x800 | 1);
    for (int i = 0; i < 32; ++i) sect.push_back(static_cast<std::uint8_t>(i));
    for (const std::uint32_t entry : {0xE000u, 0x2800u | 0x80, 0x2000u | 0x80, 0x2000u | 0x80}) put16(sect, entry);

    Bytes scta;
    put32(scta, 1);
    for (const std::uint32_t b : {3u, 0u, animation_kind, 1u}) scta.push_back(static_cast<std::uint8_t>(b));
    put16(scta, 200);  // ticks per picture
    put16(scta, 0);
    put32(scta, 0);      // pictures right behind the entry
    put32(scta, 8 * 2);  // the texel pairs of the third face
    for (int picture = 0; picture < 3; ++picture)
        for (int i = 0; i < 8; ++i) scta.push_back(static_cast<std::uint8_t>(100 + picture * 10 + i));

    Bytes piece = chunk("Sect", sect);
    Bytes word;
    put32(word, slfx);
    for (const Bytes& more : {chunk("SLFX", word), chunk("ScTA", scta)})
        piece.insert(piece.end(), more.begin(), more.end());
    m.resources[2].data = piece;
    return m;
}

// The first corner of the face in cell i.
const fcop::TerrainVertex& corner(const fcop::Terrain& t, int i) {
    return t.meshes[0].solid[static_cast<std::size_t>(i) * 6];
}

int texel(float at) {
    return static_cast<int>(at * fcop::kTextureSize);
}

bool same(const fcop::TerrainVertex& a, const fcop::TerrainVertex& b) {
    return a.u == b.u && a.v == b.v && a.color == b.color;
}

std::wstring game_root(const std::string& game_dir) {
    return fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
}

constexpr const wchar_t* kMaps[] = {L"ConFt", L"HK",   L"JOKE", L"LAX1", L"LAX2", L"M1A1", L"M2C", L"M3A",
                                    L"M3B",   L"M4A1", L"Mp",   L"OV",   L"OVMP", L"Slim", L"Un"};

bool load(const std::wstring& root, const wchar_t* name, const fcop::TileShapes& shapes, fcop::Terrain& out) {
    const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\" + name);
    out = fcop::build_terrain(mission, shapes);
    check(mission.error.empty() && out.error.empty(), fcop::test::utf8(name) + " loads: " + mission.error + out.error);
    return mission.error.empty() && out.error.empty();
}

// Pixels of the background colour, and how many different colours there are.
std::size_t sky(const fcop::Image& image, std::size_t& colours) {
    std::size_t n = 0;
    std::set<std::uint32_t> seen;
    for (const std::uint32_t p : image.pixels) {
        n += (p & 0xFFFFFF) == (fcop::kSky & 0xFFFFFF);
        seen.insert(p & 0xFFFFFF);
    }
    colours = seen.size();
    return n;
}

}  // namespace

RE_TEST(terrain_piece_becomes_triangles) {
    const fcop::Terrain t = fcop::build_terrain(small_mission(), small_shapes());
    check(t.error.empty(), "loads: " + t.error);
    check(t.width == 16 && t.depth == 16 && t.pieces == 1 && t.faces == 2, "one piece, two faces");
    if (!t.error.empty()) return;
    check(t.pages[0][0] >> 24 == 0 && t.pages[0][1] == ((fcop::kTexelBlend << 24) | 0x0000FF) &&
              t.pages[0][2] == 0xFFFF0000,
          "see-through, mixing and solid texels");
    const auto& floor = t.meshes[0].solid;
    const auto& wall = t.meshes[0].translucent;
    check(floor.size() == 6 && wall.size() == 12, "a floor culled from below, a wall with two sides");
    if (floor.size() != 6 || wall.size() != 12) return;
    check(floor[0].x == 0 && floor[0].y == 1 && floor[0].z == 0 && floor[0].color == 0xFF808080, "first corner");
    check(wall[0].color == 0xFF00007C, "colour from the table");
    for (std::size_t i = 0; i < floor.size(); i += 3) {
        const float ux = floor[i + 1].x - floor[i].x, uz = floor[i + 1].z - floor[i].z;
        const float vx = floor[i + 2].x - floor[i].x, vz = floor[i + 2].z - floor[i].z;
        check(uz * vx - ux * vz > 0, "the floor shows upwards");
    }
}

RE_TEST(free_camera_flies_where_it_looks) {
    fcop::Camera c;
    fcop::fly(c, 2, 0, 0);
    check(std::abs(c.z - 2) < 0.001f && std::abs(c.x) < 0.001f, "forward at yaw 0 is north");
    fcop::fly(c, 0, 3, 1, 90, -200);
    check(c.yaw == 90 && c.pitch == -90 && std::abs(c.y - 1) < 0.001f, "turns, and the pitch stops straight down");
    check(std::abs(c.z + 1) < 0.001f && std::abs(c.x) < 0.001f, "right of east is south");

    const fcop::Image black{64, 64, std::vector<std::uint32_t>(64u * 64u, 0)};
    fcop::Window window(L"test", 64, 64, black);
    SendMessageW(window.handle(), WM_KEYDOWN, 'W', 1);
    check(window.held('W'), "a key that is down is held");
    SendMessageW(window.handle(), WM_KEYUP, 'W', 1);
    check(!window.held('W'), "and released again");
}

RE_TEST(terrain_water_and_textures_move) {
    fcop::Terrain t = fcop::build_terrain(moving_mission(0x01416408), small_shapes());
    check(t.error.empty(), "loads: " + t.error);
    if (!t.error.empty()) return;
    check(t.meshes[0].solid.size() == 24 && t.moving.size() == 18, "three of four faces move");
    check(corner(t, 0).color == 0xFF646464, "water at rest where the wave is flat");
    check(texel(corner(t, 1).u) == 8 && texel(corner(t, 1).v) == 9 + 27, "second 0: scrolled v runs backwards");
    check(texel(corner(t, 2).u) == 120 && texel(corner(t, 2).v) == 121, "second 0: the last picture");
    const fcop::Terrain start = t;

    fcop::animate_terrain(t, 1.0f);  // 300 ticks
    check(texel(corner(t, 1).u) == 8 + 9 && texel(corner(t, 1).v) == 9 + 18, "scrolled by 9 texels after a second");
    check(texel(corner(t, 2).u) == 110, "the picture before after 200 ticks");
    check(same(corner(t, 3), corner(start, 3)), "the still face stays");
    bool water = false;
    for (std::size_t i = 0; i < 6; ++i) water |= !same(t.meshes[0].solid[i], start.meshes[0].solid[i]);
    check(water, "the water has moved");
    fcop::animate_terrain(t, 0);
    for (std::size_t i = 0; i < 24; ++i) check(same(t.meshes[0].solid[i], start.meshes[0].solid[i]), "back at 0");

    fcop::Terrain flicker = fcop::build_terrain(moving_mission(0x10009102), small_shapes());
    check(flicker.error.empty(), "loads: " + flicker.error);
    if (!flicker.error.empty()) return;
    std::set<std::uint32_t> greys;
    for (int i = 0; i < 40; ++i) {
        fcop::animate_terrain(flicker, i * 0.1f);
        const std::uint32_t v = corner(flicker, 0).color & 0xFF;
        check(v >= 0x91 && v <= 0x91 + 31, "flicker stays in its range: " + std::to_string(v));
        greys.insert(v);
    }
    check(greys.size() > 10, "flicker rises and falls");

    check(!fcop::build_terrain(moving_mission(0x20000000), small_shapes()).error.empty(), "unknown water effect");
    check(!fcop::build_terrain(moving_mission(0x01416408, 2), small_shapes()).error.empty(), "unknown animation");
}

RE_TEST(terrain_damage_is_reported) {
    fcop::MissionFile m = small_mission();
    m.resources[2].data.resize(100);
    check(!fcop::build_terrain(m, small_shapes()).error.empty(), "cut piece");
    m = small_mission();
    m.resources.pop_back();
    check(fcop::build_terrain(m, small_shapes()).error.find("Ctil 1") != std::string::npos, "missing piece");
    m = small_mission();
    m.resources.erase(m.resources.begin());
    check(!fcop::build_terrain(m, small_shapes()).error.empty(), "missing texture page");
    const Bytes junk(4096, 0);
    fcop::TileShapes shapes;
    check(!fcop::find_tile_shapes(junk.data(), junk.size(), shapes), "no shapes in zeros");
}

RE_TEST_DATA(terrain_of_all_maps_loads) {
    const std::wstring root = game_root(game_dir);
    fcop::TileShapes shapes;
    check(fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes), "face shapes from FCopLAPD.exe");
    for (const wchar_t* name : kMaps) {
        fcop::Terrain t;
        if (!load(root, name, shapes, t)) continue;
        check(t.pieces > 100 && t.faces > 40000, fcop::test::utf8(name) + " has its ground");
        if (std::wstring(name) == L"M2C")
            check(t.width == 208 && t.depth == 208 && t.pieces == 169 && t.faces == 53595, "M2C");
    }
}

// Two times of one view: only water, scrolling and animated faces may differ. Saved as moving-*.bmp.
RE_TEST_DATA(terrain_pictures_at_two_times) {
    const std::wstring root = game_root(game_dir), out = fcop::test::exe_folder() + L"\\test-terrain";
    CreateDirectoryW(out.c_str(), nullptr);
    fcop::TileShapes shapes;
    if (!fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes)) return check(false, "face shapes");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);

    // M2C has water and scrolling faces, LAX1 animated ones too.
    for (const wchar_t* name : {L"M2C", L"LAX1"}) {
        fcop::Terrain t;
        if (!load(root, name, shapes, t)) continue;
        const std::string label = fcop::test::utf8(name);
        std::size_t water = 0, scrolling = 0, animated = 0;
        std::array<std::set<std::uint32_t>, fcop::kTexturePages * 2> listed;
        for (const fcop::MovingVertex& m : t.moving) {
            water += m.wave >= 0;
            scrolling += m.scroll_u || m.scroll_v;
            animated += m.frames != 0;
            listed[m.page * 2 + m.translucent].insert(m.vertex);
        }
        check(water && scrolling && (std::wstring(name) == L"M2C" || animated), label + " has what moves");

        fcop::Terrain later = t;
        fcop::animate_terrain(later, 1.3f);
        std::size_t changed = 0, elsewhere = 0;
        for (int i = 0; i < fcop::kTexturePages * 2; ++i) {
            const auto& a = i % 2 ? t.meshes[i / 2].translucent : t.meshes[i / 2].solid;
            const auto& b = i % 2 ? later.meshes[i / 2].translucent : later.meshes[i / 2].solid;
            for (std::uint32_t at = 0; at < a.size(); ++at) {
                if (same(a[at], b[at])) continue;
                ++changed;
                elsewhere += !listed[i].count(at);
            }
        }
        check(changed > t.moving.size() / 2 && elsewhere == 0, label + " changes only what moves");

        // The runs of the chunks tile every list, and each box holds its vertices (what a view skips must not show).
        std::array<std::size_t, fcop::kTexturePages * 2> covered = {};
        bool boxes = true;
        for (const fcop::TerrainChunk& c : t.chunks) {
            const auto& list = c.translucent ? t.meshes[c.page].translucent : t.meshes[c.page].solid;
            std::size_t& next = covered[c.page * 2 + c.translucent];
            boxes = boxes && c.first == next && c.count > 0 && c.first + c.count <= list.size() && c.count % 3 == 0;
            next = c.first + c.count;
            for (std::size_t i = c.first; boxes && i < c.first + c.count; ++i)
                for (int axis = 0; axis < 3; ++axis) {
                    const float v = (&list[i].x)[axis];
                    boxes = boxes && v >= c.lo[axis] && v <= c.hi[axis];
                }
        }
        for (int i = 0; i < fcop::kTexturePages * 2; ++i) {
            const auto& list = i % 2 ? t.meshes[i / 2].translucent : t.meshes[i / 2].solid;
            boxes = boxes && covered[i] == list.size();
        }
        check(boxes, label + " chunks cover the lists and hold their vertices");

        // Above the first water face, looking straight down.
        const fcop::MovingVertex* first = nullptr;
        for (const fcop::MovingVertex& m : t.moving)
            if (!first && m.wave >= 0) first = &m;
        if (!first) continue;
        const auto& list = first->translucent ? t.meshes[first->page].translucent : t.meshes[first->page].solid;
        const fcop::Camera camera{list[first->vertex].x, list[first->vertex].y + 14, list[first->vertex].z, 0, -90};
        const auto picture = [&](const fcop::Terrain& terrain, const std::wstring& file) {
            const fcop::TerrainView view(window.device(), terrain);
            window.set_scene([&](int width, int height) { return view.draw(width, height, camera); });
            fcop::Image frame;
            check(window.capture(frame) && (file.empty() || fcop::save_bmp(out + L"\\" + file, frame)),
                  label + " is drawn");
            window.set_scene({});
            return frame.pixels;
        };
        const std::wstring stem = std::wstring(L"moving-") + name;
        check(picture(t, stem + L"-0.bmp") != picture(later, stem + L"-1.bmp"), label + " looks different later");
        // With the moving faces taken away both times give the same picture.
        for (fcop::Terrain* terrain : {&t, &later})
            for (const fcop::MovingVertex& m : terrain->moving) {
                auto& vertices = m.translucent ? terrain->meshes[m.page].translucent : terrain->meshes[m.page].solid;
                vertices[m.vertex] = {};
            }
        check(picture(t, L"") == picture(later, L""), label + " differs nowhere else");
    }
}

// Pictures from fixed camera points, kept in test-terrain next to the test for looking at them.
RE_TEST_DATA(terrain_pictures_from_fixed_camera_points) {
    const std::wstring root = game_root(game_dir), out = fcop::test::exe_folder() + L"\\test-terrain";
    CreateDirectoryW(out.c_str(), nullptr);
    fcop::TileShapes shapes;
    if (!fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes)) return check(false, "face shapes");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);

    const auto picture = [&](const fcop::Terrain& t, const fcop::Camera& camera, const std::wstring& name) {
        const fcop::TerrainView view(window.device(), t);
        window.set_scene([&](int width, int height) { return view.draw(width, height, camera); });
        fcop::Image frame;
        check(window.capture(frame) && fcop::save_bmp(out + L"\\" + name + L".bmp", frame),
              fcop::test::utf8(name) + " is drawn and saved");
        window.set_scene({});
        return frame;
    };

    // Every map from high above its middle.
    for (const wchar_t* name : kMaps) {
        fcop::Terrain t;
        if (!load(root, name, shapes, t)) continue;
        const float height = std::max(t.width, t.depth) * 0.88f;
        std::size_t colours = 0;
        const std::size_t open =
            sky(picture(t, {t.width / 2.0f, height, -t.depth / 2.0f, 0, -90}, std::wstring(L"map-") + name), colours);
        check(open < 640u * 480u / 2 && colours > 100, fcop::test::utf8(name) + " fills the view with textures");
    }

    // The first mission: straight down into the city the ground is closed, from the side the pictures show walls.
    // Single pixels of background stay: some wall textures are see-through at their edge, as in the files.
    fcop::Terrain t;
    if (!load(root, L"M2C", shapes, t)) return;
    const struct {
        const wchar_t* name;
        fcop::Camera camera;
        bool closed;
    } points[] = {
        {L"m2c-down-north-west", {92, 30, -92, 0, -90}, true},  {L"m2c-down-north-east", {120, 30, -92, 0, -90}, true},
        {L"m2c-down-south-west", {92, 30, -118, 0, -90}, true}, {L"m2c-down-south-east", {120, 30, -118, 0, -90}, true},
        {L"m2c-street", {104, 6, -150, 0, -25}, false},         {L"m2c-overview", {104, 24, -134, 0, -40}, false}};
    for (const auto& point : points) {
        std::size_t colours = 0;
        const std::size_t open = sky(picture(t, point.camera, point.name), colours);
        check(colours > 500, fcop::test::utf8(point.name) + " is textured");
        if (point.closed) check(open < 8, fcop::test::utf8(point.name) + " has no holes: " + std::to_string(open));
    }
}

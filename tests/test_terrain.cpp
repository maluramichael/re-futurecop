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

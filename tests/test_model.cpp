#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/chunks.h"
#include "data/mirror.h"
#include "data/mission_file.h"
#include "data/scene.h"
#include "data/speech.h"
#include "data/terrain.h"
#include "platform/terrain_view.h"
#include "platform/window.h"
#include "re/test.h"
#include "sim/effects.h"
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

void chunk(Bytes& out, const char* tag, const Bytes& body) {
    for (int i = 3; i >= 0; --i) out.push_back(static_cast<std::uint8_t>(tag[i]));
    put32(out, static_cast<std::uint32_t>(body.size() + 8));
    out.insert(out.end(), body.begin(), body.end());
}

Bytes words(std::initializer_list<std::uint32_t> list) {
    Bytes out;
    for (const std::uint32_t v : list) put32(out, v);
    return out;
}

// A face in flat colour, half a turn of the flags: see docs/formate.md.
const Bytes kTriangle = {0x10, 3, 0, 0, 0, 1, 2, 0, 0, 0, 0, 0};

// One untextured triangle on a skeleton of one bone that moves one cell up in its second frame. More faces can
// follow it; texture entries are at 0 (flat colour) and 4 (textured), the one size for effects is one cell.
Bytes small_model(const std::vector<Bytes>& more = {}) {
    Bytes info(0x34, 0);
    info[4] = 2;  // frames
    info[0x28] = 1;
    info[0x29] = info[0x2A] = info[0x2B] = 0xFF;

    Bytes types = words({1});
    types.insert(types.end(), {1, 0x40, 0x20, 0x10});
    types.insert(types.end(), {2, 0x80, 0x80, 0x80, 0, 0, 7, 0, 7, 7, 0, 7, 3, 0, 0, 0});

    Bytes faces = words({1, static_cast<std::uint32_t>(more.size() + 1)});
    faces.insert(faces.end(), kTriangle.begin(), kTriangle.end());
    for (const Bytes& face : more) faces.insert(faces.end(), face.begin(), face.end());

    Bytes sizes = words({1, 1});
    put16(sizes, 512);

    Bytes points = words({1, 3});
    for (const int v : {0, 0, 0, 0, 512, 0, 0, 0, 0, 0, 512, 0}) put16(points, static_cast<std::uint32_t>(v));

    Bytes bone = words({1});
    bone.insert(bone.end(), {1, 0, 0, 0, 3, 0, 0, 0x3F & ~16});  // position y is in motion
    for (const int v : {0, 0, 0, 0, 0, 0}) put16(bone, static_cast<std::uint32_t>(v));
    Bytes motion = words({1});
    put16(motion, 0);
    put16(motion, 512);

    Bytes track = words({1});
    track.insert(track.end(), {0, 1, 0, 0});
    put16(track, 0);
    put16(track, 1);
    put32(track, 0);
    put32(track, 30);

    Bytes out;
    chunk(out, "4DGI", info);
    chunk(out, "3DTL", types);
    chunk(out, "3DQL", faces);
    chunk(out, "3DRF", words({1, 0, 1, 1}));
    chunk(out, "4DVL", points);
    chunk(out, "3DRF", words({3, 0, 1, 1}));
    chunk(out, "3DRL", sizes);
    chunk(out, "3DHY", bone);
    chunk(out, "3DMI", motion);
    chunk(out, "AnmD", track);
    return out;
}

constexpr const wchar_t* kMaps[] = {L"ConFt", L"HK",   L"JOKE", L"LAX1", L"LAX2", L"M1A1", L"M2C", L"M3A",
                                    L"M3B",   L"M4A1", L"Mp",   L"OV",   L"OVMP", L"Slim", L"Un"};

std::wstring game_root(const std::string& game_dir) {
    return fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
}

bool close_to(const fcop::Vec3& a, float x, float y, float z) {
    return std::abs(a.x - x) < 0.001f && std::abs(a.y - y) < 0.001f && std::abs(a.z - z) < 0.001f;
}

// Whether a path follower stands on a node of its Cnet. Nodes: 12 bytes from byte 8, east and south at 6 and 8.
bool on_its_path(const fcop::MissionFile& mission, const fcop::Actor& a, std::uint32_t net) {
    const fcop::Resource* r = fcop::find_resource(mission.resources, "Cnet", net);
    if (!r) return false;
    const std::vector<fcop::Chunk> chunks = fcop::read_chunks(r->data);
    if (chunks.empty() || chunks.front().size < 8) return false;
    const fcop::Chunk& c = chunks.front();
    for (std::size_t at = 8; at + 12 <= c.size; at += 12)
        if (std::abs(static_cast<std::int16_t>(fcop::le16(c.data + at + 6)) / 32.0f - a.east) < 0.1f &&
            std::abs(static_cast<std::int16_t>(fcop::le16(c.data + at + 8)) / 32.0f - a.south) < 0.1f)
            return true;
    return false;
}

}  // namespace

RE_TEST(model_faces_skeleton_and_tracks) {
    const fcop::Model m = fcop::parse_model(small_model());
    check(m.error.empty(), "loads: " + m.error);
    if (!m.error.empty()) return;
    check(m.frames == 2 && m.faces.size() == 1 && m.faces[0].corners == 3 && m.faces[0].page == -1, "one triangle");
    check(m.faces[0].color == 0x402010 && m.faces[0].blend == fcop::Blend::Solid, "its colour");
    check(close_to(fcop::pose(m, 0)[1], 1, 0, 0) && close_to(fcop::pose(m, 1)[1], 1, 1, 0),
          "the bone lifts the vertices");
    check(close_to(fcop::mount(m, 0, 1), 1, 1, 0), "the mount goes with its vertex");
    check(fcop::frame_at(m, 0, 0.05f) == 0 && fcop::frame_at(m, 0, 0.15f) == 1 && fcop::frame_at(m, 0, 0.25f) == 0,
          "the track loops at ten frames a second");
    fcop::Model walk = m;
    walk.tracks = {{1, 1, 0, 0, 0, 30}, {0, 1, 0, 1, 1, 30}};  // two tracks in a circle, a frame each
    check(fcop::frame_at(walk, 0, 100.05f) == 0 && fcop::frame_at(walk, 0, 100.15f) == 1,
          "a circle of tracks still runs after a long time");

    fcop::SceneMesh mesh;
    fcop::Transform place;
    place.t = {10, 0, 0};
    fcop::add_model(mesh, m, place, 0.15f, {});
    const auto& list = mesh.pages[fcop::kPages].solid;
    check(list.size() == 3 && list[1].x == 11 && list[1].y == 1 && list[1].color == 0xFF804020,
          "an untextured face in twice its colour");

    Bytes cut = small_model();
    cut.resize(cut.size() - 4);
    check(!fcop::parse_model(cut).error.empty(), "cut model");
    check(!fcop::parse_model(Bytes(64, 0)).error.empty(), "no model");
}

RE_TEST(model_light_and_effects) {
    check(fcop::lit_color(0x808080, {0, 1, 0}) == 0x8F8F8F, "a face that looks up");
    check(fcop::lit_color(0x808080, {0, -1, 0}) == 0x202020, "a face that looks away keeps a quarter");

    const Bytes glow = {0x0B, 8, 4, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0};
    const Bytes line = {0xEC, 7, 4, 0, 0, 1, 0, 0, 0, 0, 0, 0};
    const Bytes billboard = {0xEC, 5, 4, 0, 0, 0xFF, 0, 0xFF, 0, 0, 0, 0};
    const Bytes other_group = {0x10, 3 | 0x10, 0, 0, 0, 1, 2, 0, 0, 0, 0, 0};
    const fcop::Model m = fcop::parse_model(small_model({glow, line, billboard, other_group}));
    check(m.error.empty(), "loads: " + m.error);
    if (!m.error.empty()) return;
    check(m.faces.size() == 2 && m.effects.size() == 3 && fcop::is_animated(m), "two faces and three effects");

    fcop::SceneMesh mesh;
    const fcop::Camera south{0.5f, 0, -5, 0, 0};           // looks north
    fcop::add_frame(mesh, m, {}, 0, 0, south, {}, false);  // the shapes, not where they sort
    check(mesh.pages[fcop::kPages].solid.size() == 3, "only the faces of group 0");
    const auto& fan = mesh.add[fcop::kPages];
    // Four triangles, and four more for what is past white.
    check(fan.size() == 24 && fan[0].color == 0xFFFF0000 && fan[1].color == 0xFF000000 && fan[2].x == 1 &&
              fan[12].color == 0xFF810000,
          "a glow from red to nothing");
    const auto& strips = mesh.add[3];
    check(strips.size() == 12, "a strip and a billboard on their page");
    if (strips.size() != 12) return;
    check(close_to({strips[0].x, strips[0].y, strips[0].z}, 0, -1, 0) &&
              close_to({strips[1].x, strips[1].y, strips[1].z}, 0, 1, 0) &&
              close_to({strips[2].x, strips[2].y, strips[2].z}, 1, -1, 0),
          "the strip is two cells wide and faces the eye");
    check(close_to({strips[6].x, strips[6].y, strips[6].z}, -1, 1, 0) &&
              close_to({strips[10].x, strips[10].y, strips[10].z}, 1, -1, 0),
          "the billboard stands upright before the eye");
}

// 3DAL: face number, speed and two colours. Speed 16 makes a round of 256/300 s, there and back.
RE_TEST(model_glow_swings_between_two_colors) {
    const Bytes glow = {0x0B, 8, 4, 0, 0, 0x40, 0, 0, 0, 0, 0, 0};
    Bytes data = small_model({glow});
    chunk(data, "3DAL", {1, 0, 0, 0, 1, 16, 0x40, 0, 0, 0, 0, 0x40});
    const fcop::Model m = fcop::parse_model(data);
    check(m.error.empty(), "loads: " + m.error);
    if (!m.error.empty()) return;
    const auto middle = [&m](float ticks) {
        fcop::SceneMesh mesh;
        fcop::add_frame(mesh, m, {}, 0, ticks / 300, {});
        return mesh.add[fcop::kPages].empty() ? 0u : mesh.add[fcop::kPages][0].color;
    };
    check(middle(0) == 0xFF800000, "starts with the first colour");
    check(middle(64.5f) == 0xFF420040, "half way");
    check(middle(128.5f) == 0xFF040080, "turns at the second colour");
    check(middle(256.5f) == 0xFF800000, "and is back after a round");
}

// Program: the reflected ray picks the texel from a disc of 126 texels at 1, 125 (0x429150).
RE_TEST(mirror_shows_what_lies_in_the_reflected_direction) {
    using Texel = std::array<std::uint8_t, 2>;
    const fcop::Vec3 up{0, 1, 0};
    check(fcop::mirror_texel({0, 3, 0}, up, {}) == Texel{65, 189}, "straight back up: the middle");
    check(fcop::mirror_texel({0, 0, 2}, up, {}) == Texel{126, 189}, "an eye in the north sees the south");
    check(fcop::mirror_texel({-2, 0, 0}, up, {}) == Texel{65, 250}, "an eye in the west sees the east");
    // The front of the model looks east, so an eye before it is in the east and sees the west.
    const Texel turned = fcop::mirror_texel({0, 0, 2}, up, fcop::stand({}, 3.14159265f / 2));
    check(std::abs(turned[0] - 65) <= 1 && turned[1] == 125, "it turns along");  // the quarter turn is not exact
}

// Program: the picture comes first and the face over it (DrawModelFaces 0x4284b0); bit 30 of the flags in 4DGI says
// that a model has such faces, bit 7 of the second byte which, bit 29 that the picture is half blended too.
RE_TEST(shiny_faces_get_a_picture_behind_them) {
    const Bytes shiny = {0xCC, 3 | 0x80, 4, 0, 0, 1, 2, 0, 0, 0, 0, 0};
    for (const int flags : {0x00, 0x40, 0x60}) {
        Bytes data = small_model({shiny});
        data[8 + 7] = static_cast<std::uint8_t>(flags);  // the flags follow the chunk's head at 4
        fcop::Model m = fcop::parse_model(data);
        check(m.error.empty(), "loads: " + m.error);
        if (!m.error.empty() || m.faces.size() != 2) return;
        m.normals = {{{0, 1, 0}}};
        check(m.mirrors == (flags != 0) && m.faces[1].mirrors == m.mirrors && !m.faces[0].mirrors, "which are shiny");
        fcop::SceneMesh mesh;
        fcop::add_frame(mesh, m, {}, 0, 0, {0, 5, -5});
        const fcop::TerrainMesh& picture = mesh.pages[fcop::kMirrorPage];
        check(picture.solid.size() == (flags == 0x40 ? 3u : 0u) && mesh.mirrors.size() == (flags == 0x60 ? 3u : 0u),
              "flags " + std::to_string(flags) + ": the picture");
        check(mesh.pages[3].solid.size() + mesh.pages[3].translucent.size() == 3, "the face itself stays");
    }
}

// Program: a model's faces are sorted half a cell nearer than they are (EmitModelFace 0x428690).
RE_TEST(model_covers_what_is_just_before_it) {
    const Bytes glow = {0x0B, 8, 4, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0};
    const fcop::Model m = fcop::parse_model(small_model({glow}));
    check(m.error.empty(), "loads: " + m.error);
    if (!m.error.empty()) return;
    const fcop::Camera eye{0, 0, -5, 0, 0};
    fcop::SceneMesh flat, mesh;
    fcop::add_frame(flat, m, {}, 0, 0, eye, {}, false);
    fcop::add_frame(mesh, m, {}, 0, 0, eye);
    constexpr int kPlain = fcop::kPages;
    const auto& solid = mesh.pages[kPlain].solid;
    check(flat.cover[kPlain].solid.empty() && flat.pages[kPlain].solid.size() == solid.size(),
          "a flat one covers nothing");
    check(solid.size() == 3 && mesh.cover[kPlain].solid.size() == 3 && !flat.add[kPlain].empty() &&
              flat.add[kPlain].size() == mesh.add[kPlain].size(),
          "a face, its cover and a glow");
    if (mesh.cover[kPlain].solid.size() != 3 || mesh.add[kPlain].size() != flat.add[kPlain].size()) return;
    const auto away = [&eye](const fcop::TerrainVertex& v) {
        return std::sqrt((v.x - eye.x) * (v.x - eye.x) + (v.y - eye.y) * (v.y - eye.y) + (v.z - eye.z) * (v.z - eye.z));
    };
    const auto half_a_cell_nearer = [&away](const fcop::TerrainVertex& from, const fcop::TerrainVertex& to) {
        return std::abs(away(from) - away(to) - 0.5f) < 0.001f;
    };
    for (std::size_t i = 0; i < 3; ++i)
        check(solid[i].z == flat.pages[kPlain].solid[i].z && half_a_cell_nearer(solid[i], mesh.cover[kPlain].solid[i]),
              "the face stays, its cover is nearer");
    check(half_a_cell_nearer(flat.add[kPlain][0], mesh.add[kPlain][0]), "its glow moves");
}

// Program: what stands still sorts the same way (DrawModelFaces 0x4284b0), a flying piece too (AddPolygonCommand
// 0x427dd0).
RE_TEST(standing_models_and_pieces_cover_too) {
    fcop::Model m = fcop::parse_model(small_model());
    check(m.error.empty(), "loads: " + m.error);
    if (!m.error.empty()) return;
    m.frames = 1;  // stands still
    fcop::Scene scene;
    scene.models[1] = m;
    m.faces[0].blend = fcop::Blend::Add;
    scene.models[2] = m;
    scene.instances.resize(3);
    scene.instances[0].model = 1;
    scene.instances[1].model = 2;
    scene.instances[2].model = 1;
    scene.instances[2].flat = true;

    const fcop::Camera eye{0, 0, -5, 0, 0};
    constexpr int kPlain = fcop::kPages;
    const auto away = [&eye](const fcop::TerrainVertex& v) {
        return std::sqrt((v.x - eye.x) * (v.x - eye.x) + (v.y - eye.y) * (v.y - eye.y) + (v.z - eye.z) * (v.z - eye.z));
    };
    const auto half_a_cell_nearer = [&away](const fcop::TerrainVertex& from, const fcop::TerrainVertex& to) {
        return std::abs(away(from) - away(to) - 0.5f) < 0.001f;
    };
    fcop::SceneMesh sorted, moving;
    const fcop::SceneMesh still = fcop::scene_mesh(scene, false, 0, eye, &sorted);
    check(still.pages[kPlain].solid.size() == 6 && still.cover[kPlain].solid.empty() && still.add[kPlain].empty() &&
              sorted.cover[kPlain].solid.size() == 3 && sorted.add[kPlain].size() == 3,
          "the flat one covers nothing, the light of the others waits in sorted");
    fcop::cover_standing(moving, sorted, eye);
    const bool moved = moving.cover[kPlain].solid.size() == 3 && moving.add[kPlain].size() == 3;
    check(moved && half_a_cell_nearer(sorted.cover[kPlain].solid[0], moving.cover[kPlain].solid[0]) &&
              half_a_cell_nearer(sorted.add[kPlain][0], moving.add[kPlain][0]),
          "a face's cover and a light, nearer to this eye");

    const auto body = std::make_shared<fcop::PosedBody>();
    body->faces = {{scene.models[1].faces[0], {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}}};
    const fcop::EffectDef look;
    fcop::Piece piece;
    piece.look = &look;
    piece.body = body;
    piece.count = 1;
    fcop::SceneMesh flying;
    fcop::add_pieces(flying, {piece}, eye);
    const auto &solid = flying.pages[kPlain].solid, &cover = flying.cover[kPlain].solid;
    check(solid.size() == 6 && cover.size() == 6 && half_a_cell_nearer(solid[0], cover[0]), "both sides of a piece");
}

RE_TEST(every_known_actor_class_has_a_name) {
    for (const int kind : {1, 5, 6, 8, 11, 26, 87, 95, 96, 99}) check(fcop::class_name(kind), std::to_string(kind));
    check(!fcop::class_name(0) && !fcop::class_name(200), "others are unknown");
}

// Every model of every map loads, every actor is understood, and the skeletons put the mounts where the files say.
RE_TEST_DATA(models_and_actors_of_all_maps_load) {
    const std::wstring root = game_root(game_dir);
    std::size_t models = 0, faces = 0, actors = 0, missing = 0, skeletons = 0, exact = 0, close = 0;
    std::size_t paths = 0, on_path = 0, odd = 0;
    int last_page = 0;
    std::set<int> unknown;
    std::size_t glows = 0, lines = 0, sprites = 0, swinging = 0;
    for (const wchar_t* name : kMaps) {
        const std::string map = fcop::test::utf8(name);
        const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\" + name);
        for (const fcop::Resource& r : mission.resources) {
            if (r.type != "Cobj") continue;
            const fcop::Model m = fcop::parse_model(r.data);
            if (!m.error.empty()) {
                check(false, map + " Cobj " + std::to_string(r.number) + " " + m.error);
                continue;
            }
            ++models;
            faces += m.faces.size();
            for (const fcop::ModelEffect& effect : m.effects) {
                glows += effect.shape == fcop::ModelEffect::Shape::Glow;
                lines += effect.shape == fcop::ModelEffect::Shape::Line;
                sprites += effect.shape == fcop::ModelEffect::Shape::Sprite;
                swinging += effect.speed > 0;
            }
            for (const fcop::ModelFace& face : m.faces) last_page = std::max(last_page, face.page);
            if (m.bones.empty() || m.mount_tracks.empty()) continue;
            float worst = 0;
            for (int frame = 0; frame < std::min<int>(m.frames, static_cast<int>(m.mount_tracks.size())); ++frame) {
                const std::vector<fcop::Vec3> points = fcop::pose(m, frame);
                for (int slot = 0; slot < 4; ++slot) {
                    if (m.mounts[slot] < 0) continue;
                    const fcop::Vec3 &a = points[m.mounts[slot]], &b = m.mount_tracks[frame][slot];
                    worst = std::max({worst, std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.z - b.z)});
                }
            }
            ++skeletons;
            exact += worst < 0.02f;
            close += worst < 0.1f;
        }
        const fcop::ActorList list = fcop::load_actors(mission);
        if (!list.error.empty()) check(false, map + " actors: " + list.error);
        actors += list.actors.size();
        for (const fcop::Actor& a : list.actors) {
            if (!fcop::class_name(a.kind)) unknown.insert(a.kind);
            const fcop::Resource* r = fcop::find_resource(mission.resources, a.spawner ? "Csac" : "Cact", a.number);
            const fcop::Chunk act = r ? fcop::find_chunk(fcop::read_chunks(r->data), "tACT") : fcop::Chunk{};
            // The resource number again, three zero bytes after the class, and no height.
            odd += !r || fcop::le32(act.data) != a.number || (fcop::le32(act.data + 4) >> 8) != 0 ||
                   fcop::le32(act.data + 12) != 0;
            for (const fcop::ActorSlot& slot : a.slots) {
                missing += slot.type == "Cobj" && !fcop::find_resource(mission.resources, "Cobj", slot.number);
                if (slot.type != "Cnet") continue;
                ++paths;
                on_path += on_its_path(mission, a, slot.number);
            }
        }
    }
    check(glows == 206 && lines == 112 && sprites == 10,
          "effects: " + std::to_string(glows) + " " + std::to_string(lines) + " " + std::to_string(sprites));
    check(swinging == 36, "glows with a colour animation: " + std::to_string(swinging));
    std::printf(
        "     %zu models, %zu faces, %zu actors; of %zu skeletons %zu put the mounts where 3DHS does and %zu "
        "within a tenth of a cell\n",
        models, faces, actors, skeletons, exact, close);
    check(models == 1209 && actors == 7506, "all models and actors: " + std::to_string(models));
    check(unknown.empty(), "every class is named");
    check(odd == 0, "number, zero bytes and height of every actor: " + std::to_string(odd) + " odd");
    check(paths > 600 && on_path + 2 > paths,
          "path followers stand on their path: " + std::to_string(on_path) + " of " + std::to_string(paths));
    check(last_page == fcop::kTexturePages - 1, "models use all texture pages: " + std::to_string(last_page));
    check(missing == 0, "every model an actor refers to is there: " + std::to_string(missing) + " missing");
    // All but the humanoids of 12 bones are exact; these stay close, three of them do not (docs/formate.md).
    check(skeletons == 56 && exact >= 44 && close >= 53, "the skeletons reproduce 3DHS: " + std::to_string(exact));
}

// Pictures of the first mission with its actors from fixed camera points, kept in test-scene next to the test.
RE_TEST_DATA(scene_pictures_from_fixed_camera_points) {
    const std::wstring root = game_root(game_dir), out = fcop::test::exe_folder() + L"\\test-scene";
    CreateDirectoryW(out.c_str(), nullptr);
    fcop::TileShapes shapes;
    if (!fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes)) return check(false, "face shapes");
    const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\M2C");
    const fcop::Terrain terrain = fcop::build_terrain(mission, shapes);
    const fcop::Scene scene = fcop::build_scene(mission, terrain);
    check(scene.error.empty(), "M2C scene: " + scene.error);
    if (!scene.error.empty()) return;
    check(scene.models.size() == 139 && scene.actors.size() == 822, "M2C: models and actors");
    check(scene.instances.size() > 450, "its actors are placed: " + std::to_string(scene.instances.size()));

    // The player starts on a floor, with legs, cockpit, two gun pods and light bar, without the pilot.
    const fcop::Ground ground(terrain);
    for (const fcop::Actor& a : scene.actors) {
        if (a.kind != 1) continue;
        const std::vector<float> floors = ground.heights(a.east, -a.south);
        check(!floors.empty(), "the player stands on the ground");
        std::size_t parts = 0;
        for (const fcop::Instance& i : scene.instances) parts += i.actor == a.number;
        check(parts == 5, "the walker has its parts: " + std::to_string(parts));
        // Where the running original lets two torpedoes go at the start, standing here and looking north.
        const fcop::Vec3 at{141.456f, -1.5f, -132.5f};
        const auto arms = fcop::walker_arms(scene, a, fcop::walker_parts(scene, a, fcop::stand(at, 0), 0, 0, 0));
        const auto near_to = [](const fcop::Vec3& p, float x) {
            return std::abs(p.x - x) < 0.03f && std::abs(p.y + 0.755f) < 0.04f && std::abs(p.z + 132.22f) < 0.06f;
        };
        check(arms && near_to((*arms)[0], 141.69f) && near_to((*arms)[1], 141.2f), "the guns of the arm pods");
        // And where its pilot is thrown out from, at the same spot.
        const std::vector<fcop::Part> whole = fcop::walker_parts(scene, a, fcop::stand(at, 0), 0, 0, 0);
        const fcop::Vec3 seat = fcop::apply(whole[1].place, scene.models.at(whole[1].model).bounds[0].centre);
        check(std::abs(seat.x - 141.462f) < 0.02f && std::abs(seat.y + 0.746f) < 0.02f &&
                  std::abs(seat.z + 132.378f) < 0.02f,
              "the middle of the cockpit");
        const std::vector<fcop::Part> kicked = fcop::walker_parts(scene, a, fcop::stand(at, 0), 0, 0, 0, {0.0625f, 0});
        const auto stood = fcop::walker_arms(scene, a, kicked);
        check(
            arms && stood && std::abs((*arms)[0].z - (*stood)[0].z - 0.0625f) < 0.005f && (*stood)[1].z == (*arms)[1].z,
            "a kicked arm stands back along its axis, the other one stays");
        // The solid faces once more into the depth, half a cell towards the eye.
        const fcop::Camera eye{at.x, at.y + 6, at.z - 10};
        fcop::SceneMesh mesh;
        for (const fcop::Part& part : kicked)
            fcop::add_frame(mesh, scene.models.at(part.model), part.place, part.frame, 0, eye, part.shift);
        const auto away = [&eye](const fcop::TerrainVertex& v) {
            return std::sqrt((v.x - eye.x) * (v.x - eye.x) + (v.y - eye.y) * (v.y - eye.y) +
                             (v.z - eye.z) * (v.z - eye.z));
        };
        std::size_t covered = 0;
        for (int page = 0; page < fcop::kModelPages; ++page) {
            const auto &solid = mesh.pages[page].solid, &cover = mesh.cover[page].solid;
            check(solid.size() == cover.size(), "as many faces cover as show");
            for (std::size_t i = 0; i < std::min(solid.size(), cover.size()); ++i, ++covered)
                if (std::abs(away(solid[i]) - away(cover[i]) - 0.5f) > 0.001f) return check(false, "the cover's depth");
        }
        check(covered > 0, "the walker covers");
        break;
    }

    const auto same = [](float a, float b) { return std::abs(a - b) < 0.001f; };
    std::size_t signs = 0;
    for (const fcop::Actor& a : scene.actors) signs += a.kind == 97 && !a.disabled;
    check(scene.decals.size() == signs && signs > 0, "every decal is laid: " + std::to_string(scene.decals.size()));
    // The sign by the start (actor 355) hangs upright on the wall and faces south.
    for (const fcop::Decal& d : scene.decals) {
        if (d.actor != 355) continue;
        check(same(d.corner[1].x - d.corner[0].x, 491 / 512.0f) && same(d.corner[0].y - d.corner[3].y, 286 / 512.0f) &&
                  same(d.corner[0].z, d.corner[2].z) && d.corner[0].x < d.corner[1].x && d.corner[0].y > d.corner[3].y,
              "the sign stands upright, left to right");
    }
    // Scenery: actor 189 is a tree at 44, 38 and 44 of 64 of its model, actor 391 looks west below the floor.
    for (const fcop::Instance& i : scene.instances) {
        const auto& m = i.place.m;
        if (i.actor == 189)
            check(same(std::hypot(m[0][0], m[2][0]), 44 / 64.0f) && same(m[1][1], 38 / 64.0f) &&
                      same(std::hypot(m[0][2], m[2][2]), 44 / 64.0f),
                  "the tree has its size");
        if (i.actor != 391) continue;
        const std::vector<float> floors = ground.heights(i.place.t.x, i.place.t.z);
        check(
            same(m[0][2], -1) && same(m[2][2], 0) && !floors.empty() && same(i.place.t.y, floors.back() - 287 / 512.0f),
            "heading and height of the scenery");
    }

    // Turrets and movers lean with the floor, parts ride on the mounts of their parents.
    std::size_t leaning = 0, riding = 0;
    for (const fcop::Instance& i : scene.instances) {
        riding += i.mount >= 0 && scene.models.at(i.parent).frames > 1;
        const float up = i.place.m[1][1];
        for (const fcop::Actor& a : scene.actors)
            if (a.number == i.actor && a.kind != 96) leaning += up < 0.999f;
    }
    check(leaning > 0, "some actors lean with the floor: " + std::to_string(leaning));
    check(riding > 0, "some parts ride along: " + std::to_string(riding));
    for (const fcop::Actor& a : scene.actors) {
        const bool turret = a.kind == 8 && a.u8(48) & 1, mover = (a.kind == 5 || a.kind == 6) && a.i16(32) & 0x300;
        if (a.disabled || !(turret || mover)) continue;
        for (const fcop::Instance& i : scene.instances) {
            if (i.actor != a.number) continue;
            const fcop::Vec3 n = ground.normal(i.place.t.x, i.place.t.z, i.place.t.y);
            check(std::abs(i.place.m[0][1] - n.x) < 0.02f && std::abs(i.place.m[2][1] - n.z) < 0.02f,
                  "actor " + std::to_string(a.number) + " stands square on its floor");
            break;
        }
    }

    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    const fcop::TerrainView view(window.device(), terrain);
    const fcop::SceneMesh still = fcop::scene_mesh(scene, false, 0, {});
    const auto picture = [&](const fcop::Camera& camera, float time, const fcop::SceneMesh* objects) {
        const fcop::SceneMesh moving = fcop::scene_mesh(scene, true, time, camera);
        window.set_scene([&](int width, int height) {
            return view.draw(width, height, camera, objects, objects ? &moving : nullptr);
        });
        fcop::Image frame;
        check(window.capture(frame), "drawn");
        window.set_scene({});
        return frame;
    };
    float east = 104, south = 170;
    for (const fcop::Actor& a : scene.actors)
        if (a.kind == 1) {
            east = a.east;
            south = a.south;
            break;
        }
    const struct {
        const wchar_t* name;
        fcop::Camera camera;
    } points[] = {{L"m2c-start", {east, 4, -south - 5, 0, -30}},
                  {L"m2c-overview", {104, 24, -134, 0, -40}},
                  {L"m2c-street", {104, 6, -150, 0, -25}},
                  {L"m2c-north-west", {70, 14, -92, 0, -45}},
                  {L"m2c-east", {140, 14, -110, 0, -45}}};
    for (const auto& point : points) {
        const fcop::Image bare = picture(point.camera, 0, nullptr), full = picture(point.camera, 0, &still);
        std::size_t changed = 0;
        for (std::size_t i = 0; i < full.pixels.size() && i < bare.pixels.size(); ++i)
            changed += full.pixels[i] != bare.pixels[i];
        check(changed > 500, fcop::test::utf8(point.name) + " shows actors: " + std::to_string(changed));
        check(fcop::save_bmp(out + L"\\" + point.name + L".bmp", full), "saved");
    }
    const fcop::Image now = picture(points[1].camera, 0, &still), later = picture(points[1].camera, 0.55f, &still);
    check(now.pixels != later.pixels, "something moves");
}

// Class 34 is a screen for the radio video; the first mission has none, M4A1 has eight.
RE_TEST_DATA(screens_show_only_the_radio_picture) {
    const std::wstring root = game_root(game_dir);
    fcop::TileShapes shapes;
    if (!fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes)) return check(false, "face shapes");
    const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\M4A1");
    const fcop::Terrain terrain = fcop::build_terrain(mission, shapes);
    const fcop::Scene scene = fcop::build_scene(mission, terrain);
    check(scene.screens.size() == 8, "M4A1 has its screens: " + std::to_string(scene.screens.size()));
    // Screen 444 from close by, looking north at it.
    const fcop::Camera camera{84, 3, -76, 0, 0};
    fcop::SceneMesh mesh = fcop::scene_mesh(scene, true, 0, camera);
    check(mesh.pages[fcop::kVideoPage].solid.empty(), "no screen without a radio picture");

    const std::vector<fcop::SpeechClip> clips = fcop::load_speech(mission);
    const fcop::SpeechClip* clip = nullptr;
    for (const fcop::SpeechClip& c : clips)
        if (c.frames > 9 && !clip) clip = &c;
    if (!clip) return check(false, "M4A1 has a radio video");
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    fcop::TerrainView view(window.device(), terrain);
    const fcop::SceneMesh still = fcop::scene_mesh(scene, false, 0, camera);
    const std::wstring out = fcop::test::exe_folder() + L"\\test-scene";
    CreateDirectoryW(out.c_str(), nullptr);
    const auto picture = [&](const wchar_t* name) {
        window.set_scene([&](int width, int height) { return view.draw(width, height, camera, &still, &mesh); });
        fcop::Image frame;
        check(window.capture(frame), "drawn");
        window.set_scene({});
        check(fcop::save_bmp(out + L"\\" + name, frame), "saved");
        return frame;
    };
    const fcop::Image off = picture(L"m4a1-screen-off.bmp");
    view.set_video(clip->picture.data() + static_cast<std::size_t>(9) * fcop::kVideoWidth * fcop::kVideoHeight);
    fcop::add_screens(mesh, scene);
    const fcop::Image on = picture(L"m4a1-screen-on.bmp");
    std::size_t changed = 0;
    for (std::size_t i = 0; i < on.pixels.size() && i < off.pixels.size(); ++i)
        changed += on.pixels[i] != off.pixels[i];
    // Two cells wide at four cells distance.
    check(changed > 10000, "the screen lights up: " + std::to_string(changed));
    size_t two_sided = 0;
    for (const fcop::VideoScreen& s : scene.screens) two_sided += s.two_sided;
    check(mesh.pages[fcop::kVideoPage].solid.size() == (scene.screens.size() + two_sided) * 6,
          "two triangles a side: " + std::to_string(mesh.pages[fcop::kVideoPage].solid.size()));
}

// The one place seen where the PC levels differ from the PlayStation ones (docs/spielablauf.md, mission 8).
RE_TEST_DATA(mission_8_boss_room_is_full_of_canisters) {
    const fcop::MissionFile mission = fcop::load_mission(game_root(game_dir) + L"\\missions\\M4A1");
    int inside = 0, all = 0;
    for (const fcop::Actor& a : fcop::load_actors(mission).actors) {
        if (a.kind != 11 || a.slots.empty() || a.slots[0].type != "Cobj" || a.slots[0].number != 96) continue;
        ++all;
        inside += a.east > 72 && a.east < 96 && a.south > 68 && a.south < 92;
    }
    check(all == 58 && inside == 58, "canisters: " + std::to_string(inside) + " of " + std::to_string(all));
}

// Flag 0x80000 of an actor asks for the dark octagon on the ground: the palms of M3A have it, not all of class 11.
RE_TEST_DATA(an_actor_that_asks_for_a_shadow_casts_an_octagon) {
    const fcop::MissionFile mission = fcop::load_mission(game_root(game_dir) + L"\\missions\\M3A");
    int shadowed = 0, items = 0;
    for (const fcop::Actor& a : fcop::load_actors(mission).actors)
        if (a.kind == 11) ++items, shadowed += (fcop::vitals(a).flags & fcop::kShadow) != 0;
    check(shadowed == 39 && items == 74, "class 11: " + std::to_string(shadowed) + " of " + std::to_string(items));

    fcop::Model box;
    box.bounds.push_back({{0, 0, 0}, 2, {1, 1, 0.5f}});
    fcop::Transform place;
    place.t = {10, 3, 20};
    fcop::SceneMesh mesh;
    fcop::add_shadow(mesh, box, place, 0, 3);
    check(mesh.shadows.size() == 24, "eight triangles");
    float wide = 0;
    for (const fcop::TerrainVertex& v : mesh.shadows) wide = std::max(wide, std::abs(v.x - 10));
    check(wide == 1.25f && mesh.shadows[0].color == 0xFF606060 && mesh.shadows[1].color == 0xFF000000,
          "a quarter wider than the box, taking 0x60 off in the middle and nothing at the rim");
    mesh.shadows.clear();
    fcop::add_shadow(mesh, box, place, 0, -5);
    check(mesh.shadows.empty(), "none from eight cells up");
}

// A broken game file must end in an error, never in a crash, a read out of bounds or a giant allocation. The cases
// damage made-up blocks and the files of the own copy at random places, always the same ones (seeded). They find most
// with the sanitizers (docs/cpp-rules.md of anvil). FUTURECOP_TEST_BROKEN_ROUNDS sets how often each block is damaged.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/settings.h"
#include "data/actors.h"
#include "data/chunks.h"
#include "data/effects.h"
#include "data/font.h"
#include "data/menu_art.h"
#include "data/mission_file.h"
#include "data/model.h"
#include "data/program_text.h"
#include "data/scene.h"
#include "data/scripts.h"
#include "data/speech.h"
#include "data/terrain.h"
#include "flow/save.h"
#include "gfx/image.h"
#include "hud/hud.h"
#include "platform/mixer.h"
#include "platform/sound.h"
#include "re/test.h"
#include "sim/world.h"
#include "support.h"

using re::test::check;

namespace {

using Bytes = std::vector<std::uint8_t>;
using Read = std::function<void()>;

// ---- Damage ----

std::uint32_t next(std::uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

std::uint32_t below(std::uint32_t& state, std::size_t limit) {
    const std::uint32_t value = next(state);
    return limit ? static_cast<std::uint32_t>((value >> 8) % limit) : 0;
}

// Overwrites a value of 1, 2 or 4 bytes with one that is likely to hurt: limits, small numbers, neighbours of the old.
void change_value(Bytes& bytes, std::size_t at, std::uint32_t& state) {
    static constexpr std::uint32_t kNasty[] = {0,      1,       2,          0x7f,       0xff,       0x7fff,
                                               0xffff, 0x10000, 0x7fffffff, 0x80000000, 0xfffffff0, 0xffffffff};
    static constexpr std::size_t kWidths[] = {1, 2, 4};
    if (at >= bytes.size()) return;
    const std::size_t width = std::min(kWidths[below(state, std::size(kWidths))], bytes.size() - at);
    std::uint32_t value = 0;
    std::memcpy(&value, bytes.data() + at, width);
    switch (below(state, 3)) {
        case 0:
            value = kNasty[below(state, std::size(kNasty))];
            break;
        case 1:
            value = next(state);
            break;
        default:
            value += below(state, 9) - 4u;
            break;
    }
    std::memcpy(bytes.data() + at, &value, width);
}

// One to four changes, half of them near a start where counts and offsets stand: of the block or of one of the chunks
// inside it. Now and then the block is cut off.
Bytes damaged(const Bytes& good, std::uint32_t& state) {
    Bytes bytes = good;
    const std::vector<fcop::Chunk> chunks = fcop::read_chunks(good);
    for (std::uint32_t n = below(state, 4) + 1; n > 0; --n) {
        std::size_t from = 0, size = good.size();
        if (!chunks.empty()) {
            const fcop::Chunk& c = chunks[below(state, chunks.size())];
            from = static_cast<std::size_t>(c.data - good.data());
            size = c.size;
        }
        if (below(state, 2)) size = std::min<std::size_t>(size, 0x80);
        change_value(bytes, from + below(state, size), state);
    }
    if (below(state, 8) == 0) bytes.resize(below(state, bytes.size()));
    return bytes;
}

int rounds(int normal) {
    const char* text = std::getenv("FUTURECOP_TEST_BROKEN_ROUNDS");
    return text ? std::atoi(text) : normal;
}

// The readers answer with false or an error text. Whatever they throw would end the game.
void survives(const std::string& what, const Read& read) {
    try {
        read();
    } catch (const std::exception& error) {
        check(false, what + ": " + error.what());
    }
}

void damage_many(const std::string& what, const Bytes& good, int count, const std::function<void(const Bytes&)>& read) {
    std::uint32_t state = 0x1234567u;
    for (int round = 0; round < count; ++round) {
        const Bytes bytes = damaged(good, state);
        survives(what + " round " + std::to_string(round), [&] { read(bytes); });
    }
}

// ---- Made-up blocks ----

void put16(Bytes& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value));
    out.push_back(static_cast<std::uint8_t>(value >> 8));
}

void put32(Bytes& out, std::uint32_t value) {
    put16(out, value);
    put16(out, value >> 16);
}

Bytes words(std::initializer_list<std::uint32_t> values) {
    Bytes out;
    for (const std::uint32_t v : values) put32(out, v);
    return out;
}

Bytes halves(std::initializer_list<int> values) {
    Bytes out;
    for (const int v : values) put16(out, static_cast<std::uint32_t>(v));
    return out;
}

Bytes operator+(Bytes a, const Bytes& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

void put_tag(Bytes& out, const char* tag) {
    for (int i = 3; i >= 0; --i) out.push_back(static_cast<std::uint8_t>(tag[i]));
}

Bytes chunk(const char* tag, const Bytes& body) {
    Bytes out;
    put_tag(out, tag);
    put32(out, static_cast<std::uint32_t>(body.size() + 8));
    return out + body;
}

// A quad on four vertices with an untextured and a textured entry, one bone, one box, one UV animation, a glow and a
// sprite. Every chunk the reader knows.
Bytes made_model() {
    Bytes info(0x2C, 0xFF);
    info[4] = 2;  // frames
    info[5] = 0;
    info[0x28] = 0;  // the first mount
    const Bytes points = words({1, 4}) + halves({0, 0, 0, 0, 512, 0, 0, 0, 512, 512, 0, 0, 0, 512, 0, 0});
    const Bytes textured = {2, 0, 0, 0, 0, 0, 8, 0, 8, 8, 0, 8, 0, 0, 0, 0};
    const Bytes types = words({1}) + Bytes{1, 200, 100, 50} + textured;
    const Bytes faces = words({0, 3}) + Bytes{0x20, 4, 0, 0, 0, 1, 2, 3, 0, 1, 2, 3} +  // quad, entry 0
                        Bytes{0x00, 8, 8, 0, 1, 9, 9, 9, 1, 0, 0, 0} +                  // glow
                        Bytes{0x00, 5, 4, 0, 2, 0, 0, 0, 0, 0, 0, 0};                   // sprite, entry 4
    Bytes bone = {1, 0, 4, 0, 4, 0, 0, 0x3E};  // the first of its six values moves
    bone = bone + halves({0, 0, 0, 0, 0, 0});
    const Bytes uvs = words({1}) + Bytes{2, 0, 0, 0, 100, 0, 0, 0} + words({0, 8}) + Bytes(16, 3);
    return chunk("4DGI", info) + chunk("4DVL", points) + chunk("4DNL", points) +
           chunk("3DRL", words({1, 4}) + halves({64, 64, 64, 64})) + chunk("3DRF", words({1, 0, 2, 1, 1})) +
           chunk("3DRF", words({2, 0, 2, 1, 1})) + chunk("3DRF", words({3, 0, 2, 1, 1})) + chunk("3DTL", types) +
           chunk("3DQL", faces) + chunk("3DAL", words({0}) + Bytes{1, 3, 1, 2, 3, 4, 5, 6}) + chunk("3DTA", uvs) +
           chunk("3DHY", words({0}) + bone) + chunk("3DMI", words({0}) + halves({0, 100, 200, 300})) +
           chunk("3DHS", words({1}) + halves({0, 512, 0, 0, 0, 512, 0, 0})) +
           chunk("AnmD", words({0}) + Bytes{0, 1, 0, 0} + halves({0, 1, 0}) + Bytes(2) + words({30})) +
           chunk("3DBB", words({1, 2}) + halves({0, 0, 0, 256, 256, 256, 512, 256, 0, 0, 0, 256, 256, 256, 512, 256}));
}

// An actor of this class at cell (8, 8) with the model 1 in its first slots and fields of noise.
Bytes made_actor(std::uint32_t number, int kind, std::uint32_t& state, std::size_t fields = 96) {
    Bytes act = words({number, static_cast<std::uint32_t>(kind), 8 * 8192, 0, 8 * 8192});
    for (std::size_t i = 0; i < fields; ++i) act.push_back(static_cast<std::uint8_t>(below(state, 256)));
    Bytes slots = words({0});
    for (int i = 0; i < 6; ++i) {
        put_tag(slots, i < 5 ? "Cobj" : "Cnet");
        put32(slots, 1);
    }
    return chunk("tACT", act) + chunk("aRSL", slots) + chunk("tSAC", halves({0, 0, 60, 2, 0, 4, 0, 0}));
}

fcop::Resource resource(const char* type, std::uint32_t number, Bytes data) {
    fcop::Resource r;
    r.type = type;
    r.number = number;
    r.data = std::move(data);
    return r;
}

fcop::TileShapes made_shapes() {
    fcop::TileShapes shapes = {};
    for (int i = 0; i < fcop::TileShapes::kCount; ++i) {
        const std::uint8_t corner[4] = {0, 3, 54, 51};
        std::memcpy(shapes.corner[i], corner, sizeof(corner));
        shapes.kind[i] = static_cast<std::uint8_t>(i % 5);
    }
    return shapes;
}

// One piece with a face in its first cell, with water and an animated texture.
Bytes made_piece() {
    Bytes sect(0x5C8, 0);
    sect[0] = 4;                                // colours
    sect[2] = 8;                                // texture coordinates
    sect[0x3C2] = 2;                            // faces
    sect[0x3C4] = 2;                            // the first cell has both
    sect = sect + words({1u << 15, 2u << 1}) +  // a face of shape 1, one of shape 0 from coordinate 2
           halves({0, 0x0808, 0x1010, 0x1818, 0, 0x0808, 0x1010, 0x1818}) + halves({0x7FFF, 1, 2, 3}) +
           halves({0xE000, 0x8100, 0x0203});
    const Bytes scta = words({1}) + Bytes{2, 0, 1, 1} + halves({10, 0}) + words({0, 0}) + Bytes(16, 5);
    return chunk("Sect", sect) + chunk("SLFX", words({0x00123456})) + chunk("ScTA", scta);
}

// A map of 2x2 pieces, one of them placed, with an actor of every kind of layout on it.
fcop::MissionFile made_mission() {
    fcop::MissionFile m;
    m.resources.push_back(resource("Cbmp", 1, chunk("PX16", Bytes(2 * 256 * 256, 0x21))));
    Bytes grid(0x28, 0);
    grid[8] = 2;
    grid[12] = 2;
    m.resources.push_back(resource("Cptc", 1, chunk("GRDB", grid + words({1u << 2, 0, 0, 0}))));
    m.resources.push_back(resource("Ctil", 1, made_piece()));
    m.resources.push_back(resource("Cobj", 1, made_model()));
    const Bytes nodes =
        Bytes(6, 0) + halves({2}) + words({1u << 2}) + halves({0, 256, 256, 5}) + words({0}) + halves({0, 512, 512, 0});
    m.resources.push_back(resource("Cnet", 1, chunk("RpNS", nodes)));
    m.resources.push_back(resource("Cdcs", 1, chunk("dcsn", words({1}) + Bytes{0, 0, 16, 16, 0, 0, 0, 1})));
    std::uint32_t state = 0x2468ace1u, number = 1;
    for (const int kind : {1, 5, 6, 8, 11, 14, 16, 26, 28, 29, 31, 32, 33, 34, 35, 36, 38, 95, 96, 97, 98, 99}) {
        fcop::Resource r = resource(number % 3 ? "Cact" : "Csac", number, made_actor(number, kind, state));
        r.header = words({0, 0, 0, 0, 0, 1, 2, 2, 2}) + Bytes{0x81, 0, 0x81, 0};
        m.resources.push_back(std::move(r));
        ++number;
    }
    return m;
}

// ---- What is read, and what the game then does with it ----

void use_model(const fcop::Model& m) {
    if (!m.error.empty()) return;
    fcop::SceneMesh mesh;
    const fcop::Camera eye = {};
    for (const int frame : {0, m.frames - 1, m.frames, -1}) {
        fcop::pose(m, frame);
        fcop::pose_normals(m, frame);
        fcop::bone_transforms(m, frame);
        for (int slot = 0; slot < 4; ++slot) fcop::mount(m, slot, frame);
    }
    for (const std::size_t track : {std::size_t{0}, m.tracks.size(), std::size_t{66}})
        for (const float time : {0.0f, 1.5f, 1e7f}) fcop::frame_at(m, track, time);
    fcop::add_frame(mesh, m, {}, fcop::frame_at(m, 0, 1), 1, eye);
    fcop::add_shadow(mesh, m, {}, m.frames, -1);
}

void use_actors(const fcop::MissionFile& mission, const fcop::Terrain& terrain) {
    fcop::Scene scene = fcop::build_scene(mission, terrain);
    if (!scene.error.empty()) return;
    const fcop::World world(terrain, scene);
    const fcop::Camera eye = {};
    fcop::scene_mesh(scene, false, 1, eye);
    fcop::scene_mesh(scene, true, 1, eye);
    for (const fcop::Actor& a : scene.actors) {
        fcop::falls(scene, a);
        fcop::vitals(a);
        fcop::markers(a);
        fcop::gun_block(a, 20);
        fcop::PlayerWeapon weapon;
        fcop::player_weapon(a, weapon);
        fcop::StationDef station;
        fcop::station_def(a, station);
        fcop::ItemDef item;
        fcop::item_def(a, item);
        if (a.kind == 1) fcop::walker_arms(scene, a, fcop::walker_parts(scene, a, {}, 0, 1, 1));
    }
    // A trigger that rides on a part of a model (sim/triggers.cpp).
    for (const fcop::TriggerBox& box : scene.triggers)
        for (const auto& [number, model] : scene.models)
            if (box.part >= 0) fcop::top_of(model, box.part, 0);
    if (!scene.actors.empty()) fcop::leave_wreck(scene, scene.actors.front().number);
}

void use_terrain(const fcop::MissionFile& mission, const fcop::TileShapes& shapes) {
    fcop::Terrain terrain = fcop::build_terrain(mission, shapes);
    if (terrain.error.empty()) fcop::animate_terrain(terrain, 12.5f);
}

void use_level(const fcop::MissionFile& mission, const fcop::TileShapes& shapes) {
    fcop::Terrain terrain = fcop::build_terrain(mission, shapes);
    if (!terrain.error.empty()) return;
    fcop::animate_terrain(terrain, 12.5f);
    use_actors(mission, terrain);
}

void use_scripts(const fcop::MissionFile& mission) {
    const fcop::MissionScripts scripts = fcop::load_scripts(mission);
    for (const auto& [number, actor] : scripts.actors) {
        for (const std::uint32_t at : actor.slot) fcop::disassemble(scripts.code, at);
        fcop::disassemble(actor.condition, 0);
        fcop::disassemble(actor.action, 0);
    }
    for (const fcop::ScriptTimer& t : scripts.timers) {
        fcop::disassemble(scripts.timer_code, t.condition);
        fcop::disassemble(scripts.timer_code, t.action);
    }
}

void use_wave(const Bytes& bytes) {
    fcop::Wave wave;
    if (!fcop::parse_wave(bytes, wave)) return;
    fcop::Mixer mixer(44100);
    mixer.play(&bytes, wave, 0, 1);
    mixer.play(&bytes, wave, 0, 1, 1);
    mixer.say(&bytes, wave);
    std::int16_t out[2 * 512];
    for (int i = 0; i < 4; ++i) mixer.render(out, 512);
}

// A file beside the test exe, for the readers that take a path.
struct TempFile {
    std::wstring path = fcop::test::exe_folder() + L"\\test-broken.tmp";
    TempFile() = default;
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
    ~TempFile() { DeleteFileW(path.c_str()); }
    void write(const Bytes& bytes) const {
        if (FILE* f = _wfopen(path.c_str(), L"wb")) {
            std::fwrite(bytes.data(), 1, bytes.size(), f);
            std::fclose(f);
        }
    }
};

Bytes read_all(const std::wstring& path) {
    Bytes out;
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return out;
    std::uint8_t part[65536];
    for (std::size_t n; (n = std::fread(part, 1, sizeof(part), f)) > 0;) out.insert(out.end(), part, part + n);
    std::fclose(f);
    return out;
}

Bytes made_bmp(int width, int height, int bits) {
    Bytes out = {'B', 'M'};
    out = out + words({0, 0, 54, 40, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)}) +
          halves({1, bits}) + words({0, 0, 0, 0, 0, 0});
    return out + Bytes(64, 0x42);
}

Bytes made_wave(int channels, int bits) {
    const Bytes format = halves({1, channels}) + words({22050, 22050}) + halves({channels * bits / 8, bits});
    const Bytes samples = Bytes{'d', 'a', 't', 'a'} + words({64}) + Bytes(64, 0x81);
    const Bytes body = Bytes{'W', 'A', 'V', 'E', 'f', 'm', 't', ' '} + words({16}) + format + samples;
    return Bytes{'R', 'I', 'F', 'F'} + words({static_cast<std::uint32_t>(body.size())}) + body;
}

Bytes made_font() {
    Bytes out = {'F', 'N', 'T', 'P'};
    out.resize(0x20, 0);
    out[0x0A] = 2;     // glyphs
    out[0x14] = 0x20;  // table
    out[0x1C] = 0x40;  // atlas
    out = out + Bytes{'a', 0, 4, 4, 0, 0, 0, 0, 5, 0, 0} + Bytes{'b', 0, 4, 4, 4, 0, 4, 0, 5, 0, 0};
    out.resize(0x40, 0);
    out = out + Bytes{'P', 'X', 0, 0, 8, 0, 8, 0} + Bytes(8, 0);
    return out + Bytes(32, 0x5A);
}

// A program of one section with the result table at its address and MenuSounds' resources nowhere.
Bytes made_program() {
    Bytes out(0x400, 0);
    const auto set = [&out](std::size_t at, std::uint32_t value) { std::memcpy(out.data() + at, &value, 4); };
    set(0x3C, 0x40);
    std::memcpy(out.data() + 0x40, "PE\0\0", 4);
    set(0x46, 1);      // sections
    set(0x54, 0xE0);   // size of the optional header
    set(0x58, 0x10B);  // 32 bit
    set(0x74, 0x400000);
    const std::size_t section = 0x40 + 24 + 0xE0;
    set(section + 12, 0x87000);  // address
    set(section + 16, 0x1000);   // size
    set(section + 20, 0x200);    // place in the file
    for (int i = 0; i < 32; ++i) set(0x200 + 0x160 + 4 * i, 0x487000);
    std::memcpy(out.data() + 0x200, "text", 5);
    return out;
}

}  // namespace

// ---- One case for each fault the damage found ----

RE_TEST(broken_model_frame_list_without_end) {
    // Every entry of a 3DRF copies a whole set of vertices: a short file asked for gigabytes.
    const Bytes set = words({1, 4096}) + Bytes(4096 * 8, 0);
    Bytes order = words({1, 0, 100000});
    for (int i = 0; i < 100000; ++i) put32(order, 1);
    const Bytes model = chunk("4DGI", Bytes(0x2C, 0)) + chunk("4DVL", set) + chunk("3DRF", order) +
                        chunk("3DTL", words({1})) + chunk("3DQL", words({0, 0}));
    survives("frame list", [&] { check(!fcop::parse_model(model).error.empty(), "so many frames are refused"); });
}

RE_TEST(broken_model_uv_frames_behind_the_end_of_memory) {
    // An offset near 4 GB wraps around in 32 bit and looks as if it were inside.
    Bytes model = made_model();
    const std::uint8_t tag[4] = {'A', 'T', 'D', '3'};
    const auto at = std::search(model.begin(), model.end(), tag, tag + 4);
    check(at != model.end(), "the made model has a 3DTA");
    if (at == model.end()) return;
    const std::uint32_t offset = 0xFFFFFFF0;
    std::memcpy(&*at + 8 + 4 + 8, &offset, 4);
    survives("uv frames", [&] { check(!fcop::parse_model(model).error.empty(), "offset outside 3DTA is refused"); });
}

RE_TEST(broken_model_pose_past_its_motion) {
    const fcop::Model model = fcop::parse_model(made_model());
    check(model.error.empty(), "the made model is read: " + model.error);
    if (!model.error.empty()) return;
    survives("bones", [&] { fcop::bone_transforms(model, 1000000); });
}

RE_TEST(broken_trigger_rides_on_a_part_no_model_has) {
    const fcop::Model model = fcop::parse_model(made_model());
    survives("part", [&] {
        for (const int part : {4, 126}) fcop::top_of(model, part, 0);
    });
}

RE_TEST(broken_timer_interval) {
    fcop::MissionFile mission;
    Bytes fun = words({0, 1, 0x80000000, 0, 0, 0, 1, 0x7FFFFFFF, 0, 0, 0});
    mission.resources.push_back(resource("Cfun", 1, chunk("tFUN", fun) + chunk("tEXT", words({0, 0}))));
    survives("interval", [&] {
        for (const fcop::ScriptTimer& t : fcop::load_scripts(mission).timers)
            check(t.interval >= 0, "no time runs back");
    });
}

RE_TEST(broken_picture_height) {
    fcop::Image image;
    const Bytes bmp = made_bmp(4, static_cast<int>(0x80000000u), 24);
    check(!fcop::decode_bmp(bmp.data(), bmp.size(), image), "the smallest number has no positive one");
}

// In 32 bit the old sums wrapped. No sanitizer sees that: the read lands in the padding of the big buffer.
RE_TEST(broken_program_header_offset) {
    TempFile file;
    Bytes program = made_program();
    const std::uint32_t beyond = 0xFFFFFFF0;
    std::memcpy(program.data() + 0x3C, &beyond, 4);
    file.write(program);
    fcop::ResultTexts texts;
    survives("header", [&] { check(!fcop::load_result_texts(file.path, texts), "no header there"); });
    program = made_program();
    // The entry of the table points to the last bytes of 4 GB.
    const std::uint32_t section = 0x40 + 24 + 0xE0, place = 0xFFFFFFFE - 0x160;
    std::memcpy(program.data() + section + 20, &place, 4);
    file.write(program);
    survives("table", [&] { fcop::load_result_texts(file.path, texts); });
}

// ---- Made-up blocks, no game data needed ----

RE_TEST(broken_blocks_of_noise) {
    std::uint32_t state = 0x13572468u;
    for (const std::size_t size : {0u, 1u, 4u, 8u, 20u, 44u, 128u, 1024u, 8192u}) {
        for (const int fill : {0, 0xFF, -1}) {
            Bytes bytes(size, static_cast<std::uint8_t>(fill));
            if (fill < 0)
                std::generate(bytes.begin(), bytes.end(), [&] { return static_cast<std::uint8_t>(below(state, 256)); });
            survives("noise of " + std::to_string(size), [&] {
                fcop::parse_mission(bytes.data(), bytes.size());
                use_model(fcop::parse_model(bytes));
                fcop::Font font;
                fcop::parse_font(bytes, font);
                fcop::MenuArt art;
                fcop::parse_menu_art(bytes.data(), bytes.size(), art);
                fcop::Image image;
                fcop::decode_bmp(bytes.data(), bytes.size(), image);
                std::vector<fcop::SoundEntry> sounds;
                fcop::read_sound_table(bytes, sounds);
                use_wave(bytes);
                std::vector<std::uint32_t> pictures;
                fcop::decode_canm(resource("canm", 1, bytes), pictures);
                Bytes wav;
                fcop::decode_snds(resource("snds", 1, bytes), wav);
                fcop::TileShapes shapes;
                fcop::find_tile_shapes(bytes.data(), bytes.size(), shapes);
            });
        }
    }
}

// Every group names the same entries.
RE_TEST(broken_sound_table_of_shared_entries) {
    constexpr int kGroups = 100, kEntries = 100;
    Bytes table = halves({4, kGroups});
    for (int g = 0; g < kGroups; ++g) table = table + halves({g, kEntries, 4 + kGroups * 6});
    table = table + Bytes(kEntries * 12, 1);
    std::vector<fcop::SoundEntry> sounds;
    check(!fcop::read_sound_table(table, sounds), "refused");
}

// Every cell of every piece of the grid repeats the same faces: 8 x 8 x 256 x 63 is about a million.
RE_TEST(broken_map_of_one_piece_repeated) {
    constexpr int kSide = 8, kPerCell = 63;
    Bytes sect(0x5C8, 0);
    sect[0] = 4;  // colours
    sect[2] = 8;  // texture coordinates
    sect[0x3C2] = kPerCell;
    for (int cell = 0; cell < 256; ++cell) sect[0x3C4 + cell * 2] = kPerCell;
    for (int i = 0; i < kPerCell; ++i) put32(sect, 2u << 1);
    sect = sect + halves({0, 0x0808, 0x1010, 0x1818, 0, 0x0808, 0x1010, 0x1818}) + halves({0x7FFF, 1, 2, 3}) +
           halves({0xE000, 0x8100, 0x0203});
    Bytes grid(0x28, 0);
    grid[8] = kSide;
    grid[12] = kSide;
    for (int i = 0; i < kSide * kSide; ++i) put32(grid, 1u << 2);
    fcop::MissionFile mission = made_mission();
    mission.resources[1] = resource("Cptc", 1, chunk("GRDB", grid));
    mission.resources[2] = resource("Ctil", 1, chunk("Sect", sect));
    const fcop::Terrain terrain = fcop::build_terrain(mission, made_shapes());
    check(terrain.error.find("too many") != std::string::npos, "refused: " + terrain.error);
}

// A mission container with a resource, a stream and a block of music.
RE_TEST(broken_made_container) {
    const auto sub_chunk = [](const char* tag, const char* kind, const Bytes& rest) {
        Bytes body = words({0, 0});
        put_tag(body, kind);
        return chunk(tag, body + rest);
    };
    const auto header = [&](const char* type, std::uint32_t size) {
        Bytes rest = words({2});
        put_tag(rest, type);
        return sub_chunk("SHOC", "SHDR", rest + words({1, size}));
    };
    const Bytes chunks = header("Cobj", 8) + sub_chunk("SHOC", "SDAT", words({1, 2})) +
                         sub_chunk("SWVR", "FILE", {'a', 0, 0, 0}) + header("snds", 4) +
                         sub_chunk("SHOC", "SDAT", words({3})) +
                         sub_chunk("MSIC", "MSIC", halves({1, 0}) + words({2, 4}));
    const Bytes good = chunk("CTRL", words({0, 0, 0, static_cast<std::uint32_t>(chunks.size() + 24)})) + chunks;
    check(fcop::parse_mission(good.data(), good.size()).error.empty(), "the made container is read");
    // Not damaged(): the file is read as a whole, and its first chunk says how long it is.
    std::uint32_t state = 0x1234567u;
    for (int round = 0; round < rounds(3000); ++round) {
        Bytes bytes = good;
        for (std::uint32_t n = below(state, 4) + 1; n > 0; --n) change_value(bytes, below(state, bytes.size()), state);
        if (below(state, 8) == 0) bytes.resize(below(state, bytes.size()));
        survives("container round " + std::to_string(round), [&] { fcop::parse_mission(bytes.data(), bytes.size()); });
    }
}

RE_TEST(broken_made_model) {
    const Bytes good = made_model();
    const fcop::Model model = fcop::parse_model(good);
    check(model.error.empty() && model.faces.size() == 1 && model.effects.size() == 2 && model.bones.size() == 1,
          "the made model is read: " + model.error);
    damage_many("model", good, rounds(4000), [](const Bytes& b) { use_model(fcop::parse_model(b)); });
}

RE_TEST(broken_made_level) {
    fcop::MissionFile mission = made_mission();
    const fcop::TileShapes shapes = made_shapes();
    const fcop::Terrain terrain = fcop::build_terrain(mission, shapes);
    check(terrain.error.empty() && terrain.faces == 2, "the made map is read: " + terrain.error);
    const fcop::Scene scene = fcop::build_scene(mission, terrain);
    check(scene.error.empty() && !scene.instances.empty(), "its actors stand on it: " + scene.error);
    for (fcop::Resource& r : mission.resources) {
        const Bytes good = r.data;
        const int count = r.type == "Cbmp" ? rounds(10) : rounds(100);
        damage_many(r.type + " " + std::to_string(r.number), good, count, [&](const Bytes& b) {
            r.data = b;
            use_level(mission, shapes);
            use_scripts(mission);
        });
        r.data = good;
    }
}

RE_TEST(broken_made_effects) {
    std::uint32_t state = 0x77777777u;
    fcop::MissionFile mission;
    for (const int kind : {86, 87, 88, 89, 90, 91, 92, 93, 94})
        mission.resources.push_back(resource("Cact", static_cast<std::uint32_t>(kind),
                                             made_actor(static_cast<std::uint32_t>(kind), kind, state)));
    Bytes csfx;
    for (const int kind : {86, 87, 93}) csfx = csfx + chunk("tACT", words({0, kind * 1u, 0, 0, 0}) + Bytes(96, 1));
    mission.resources.push_back(resource("Csfx", 1, csfx));
    const Bytes table = halves({4, 1, 7, 2, 10}) + Bytes{1, 0, 2, 0, 100, 1, 0, 1, 5, 6, 0, 0} + Bytes(12, 3);
    mission.resources.push_back(resource("Cshd", 1, table));
    const Bytes types = words({1}) + Bytes{5, 0, 1, 0, 0, 0, 0, 0, 16, 16, 0, 0};
    mission.resources.push_back(resource(
        "Cpyr", 1, chunk("PYDT", types) + chunk("PYPL", Bytes(516, 0x42)) + chunk("PIX8", Bytes(2 * 256 * 256, 7))));
    const fcop::MissionFile global;
    check(fcop::load_effects(global, mission).error.empty(), "the made effects are read");
    for (fcop::Resource& r : mission.resources) {
        const Bytes good = r.data;
        const int count = r.type == "Cpyr" ? rounds(100) : rounds(300);
        damage_many(r.type + " " + std::to_string(r.number), good, count, [&](const Bytes& b) {
            r.data = b;
            fcop::load_effects(global, mission);
        });
        r.data = good;
    }
}

RE_TEST(broken_made_scripts) {
    fcop::MissionFile mission;
    mission.resources.push_back(resource("RPNS", 1, {0x81, 0x14, 2, 0x82, 0, 0x04, 0, 0, 0, 9, 0}));
    mission.resources.push_back(resource(
        "Cfun", 1, chunk("tFUN", words({0, 1, 60, 0, 0, 2})) + chunk("tEXT", words({0}) + Bytes{0x81, 0, 0x82, 0})));
    mission.resources.push_back(resource("Ctos", 1, chunk("tTOS", words({0, 1, 0, 0, 0}))));
    fcop::Stream stream;
    stream.name = "a.stream";
    stream.resources.push_back(resource("snds", 1, words({4}) + Bytes(4, 0x80)));
    stream.resources.push_back(resource("canm", 1, words({1}) + Bytes(512 + 64 * 48, 9)));
    mission.streams.push_back(std::move(stream));
    check(fcop::load_scripts(mission).error.empty() && fcop::load_speech(mission).size() == 1,
          "the made script is read");
    const auto damage = [&](fcop::Resource& r) {
        const Bytes good = r.data;
        damage_many(r.type, good, rounds(150), [&](const Bytes& b) {
            r.data = b;
            use_scripts(mission);
            fcop::load_speech(mission);
        });
        r.data = good;
    };
    for (fcop::Resource& r : mission.resources) damage(r);
    for (fcop::Resource& r : mission.streams.front().resources) damage(r);
}

RE_TEST(broken_made_pictures_and_sounds) {
    damage_many("font", made_font(), rounds(2000), [](const Bytes& b) {
        fcop::Font font;
        if (!fcop::parse_font(b, font)) return;
        fcop::Image image{32, 32, std::vector<std::uint32_t>(32 * 32)};
        fcop::draw_text(image, font, -2, -2, 2, "abz", 0x808080);
    });
    for (const int bits : {16, 24, 32}) {
        const Bytes bmp = made_bmp(4, 4, bits);
        fcop::Image image;
        check(fcop::decode_bmp(bmp.data(), bmp.size(), image), "the made picture is read");
        const Bytes art = words({1}) + bmp;
        damage_many("picture", art, rounds(1000), [](const Bytes& b) {
            fcop::MenuArt pictures;
            fcop::parse_menu_art(b.data(), b.size(), pictures);
            if (b.size() <= 4) return;
            fcop::Image out;
            fcop::decode_bmp(b.data() + 4, b.size() - 4, out);
        });
    }
    for (const int bits : {8, 16})
        for (const int channels : {1, 2}) damage_many("sound", made_wave(channels, bits), rounds(1000), use_wave);
}

RE_TEST(broken_made_program_save_and_settings) {
    TempFile file;
    fcop::ResultTexts texts;
    file.write(made_program());
    check(fcop::load_result_texts(file.path, texts) && texts[0] == "text", "the made program is read");
    damage_many("program", made_program(), rounds(150), [&](const Bytes& b) {
        file.write(b);
        fcop::load_result_texts(file.path, texts);
        const fcop::MenuSounds sounds(file.path);
        sounds.has(0);
        fcop::TileShapes shapes;
        fcop::load_tile_shapes(file.path, shapes);
    });
    fcop::Choice choice;
    check(fcop::save_game(file.path, choice), "the save is written");
    damage_many("save", read_all(file.path), rounds(150), [&](const Bytes& b) {
        file.write(b);
        fcop::Choice loaded;
        fcop::load_game(file.path, loaded);
    });
    DeleteFileW(file.path.c_str());
    fcop::load_settings(file.path);  // writes the defaults
    damage_many("settings", read_all(file.path), rounds(100), [&](const Bytes& b) {
        file.write(b);
        fcop::load_settings(file.path);
    });
}

// ---- The files of the own copy ----

namespace {

std::wstring cd_file(const std::string& game_dir, const wchar_t* name) {
    return fcop::test::wide(game_dir) + L"\\FCopLAPD\\" + name;
}

// Damages one resource after the other of the mission, each type so often, and hands the mission to read.
void damage_resources(const std::string& what, fcop::MissionFile& mission, const char* type, int count,
                      const Read& read) {
    std::vector<fcop::Resource*> of_type;
    for (fcop::Resource& r : mission.resources)
        if (r.type == type) of_type.push_back(&r);
    for (fcop::Stream& s : mission.streams)
        for (fcop::Resource& r : s.resources)
            if (r.type == type) of_type.push_back(&r);
    check(!of_type.empty(), what + " has resources of type " + type);
    if (of_type.empty()) return;
    std::uint32_t state = 0x7654321u;
    for (int round = 0; round < count; ++round) {
        fcop::Resource& r = *of_type[below(state, of_type.size())];
        const Bytes good = r.data;
        r.data = damaged(good, state);
        survives(what + " " + type + " " + std::to_string(r.number) + " round " + std::to_string(round), read);
        r.data = good;
    }
}

}  // namespace

RE_TEST_DATA(broken_mission_containers) {
    // Every part of a small container, and the whole thing cut off.
    const Bytes good = read_all(cd_file(game_dir, L"missions\\M3A"));
    check(!good.empty(), "M3A is there");
    std::uint32_t state = 0x1234567u;
    Bytes bytes = good;
    for (int round = 0; round < rounds(100); ++round) {
        // Changed in place and put back: the file has megabytes.
        std::vector<std::pair<std::size_t, std::uint32_t>> old;
        for (std::uint32_t n = below(state, 4) + 1; n > 0; --n) {
            // Every chunk starts on a multiple of four and most with their sizes at the start of a block.
            const std::size_t block = below(state, bytes.size() / 0x6000 + 1) * 0x6000;
            const std::size_t at = std::min<std::size_t>(block + below(state, 0x80), bytes.size() - 4);
            std::uint32_t value = 0;
            std::memcpy(&value, &bytes[at], 4);
            old.emplace_back(at, value);
            change_value(bytes, at, state);
        }
        survives("M3A round " + std::to_string(round), [&] {
            fcop::parse_mission(bytes.data(), below(state, 8) ? bytes.size() : below(state, bytes.size()));
        });
        for (auto it = old.rbegin(); it != old.rend(); ++it) std::memcpy(&bytes[it->first], &it->second, 4);
    }
}

// A round builds the ground or the actors of a whole mission: under the sanitizers that takes seconds, so few rounds.
RE_TEST_DATA(broken_mission_ground_and_actors) {
    fcop::TileShapes shapes;
    check(fcop::load_tile_shapes(cd_file(game_dir, L"FCopLAPD.exe"), shapes), "face shapes");
    const fcop::MissionFile global = fcop::load_mission(cd_file(game_dir, L"missions\\GlblData"));
    fcop::MissionFile mission = fcop::load_mission(cd_file(game_dir, L"missions\\M2C"));
    check(mission.error.empty(), "mission read: " + mission.error);
    for (const char* type : {"Cptc", "Ctil", "Cbmp"})
        damage_resources("M2C", mission, type, rounds(3), [&] { use_terrain(mission, shapes); });
    const fcop::Terrain terrain = fcop::build_terrain(mission, shapes);
    damage_resources("M2C", mission, "Cnet", rounds(3), [&] { use_actors(mission, terrain); });
    damage_resources("M2C", mission, "Cact", rounds(6), [&] {
        use_actors(mission, terrain);
        use_scripts(mission);
        fcop::load_effects(global, mission);
    });
}

RE_TEST_DATA(broken_mission_scripts_and_sounds) {
    const fcop::MissionFile global = fcop::load_mission(cd_file(game_dir, L"missions\\GlblData"));
    for (const wchar_t* name : {L"missions\\M2C", L"missions\\M4A1"}) {
        fcop::MissionFile mission = fcop::load_mission(cd_file(game_dir, name));
        check(mission.error.empty(), "mission read: " + mission.error);
        const std::string what = fcop::test::utf8(name);
        for (const char* type : {"RPNS", "Cfun", "Ctos"})
            damage_resources(what, mission, type, rounds(60), [&] { use_scripts(mission); });
        damage_resources(what, mission, "snds", rounds(5), [&] { fcop::load_speech(mission); });
        damage_resources(what, mission, "Cshd", rounds(30), [&] { fcop::load_effects(global, mission); });
    }
}

RE_TEST_DATA(broken_models_and_effects) {
    fcop::MissionFile mission = fcop::load_mission(cd_file(game_dir, L"missions\\M2C"));
    std::uint32_t state = 0x2468ace1u;
    int seen = 0;
    for (const fcop::Resource& r : mission.resources) {
        if (r.type != "Cobj") continue;
        ++seen;
        for (int round = 0; round < rounds(20); ++round) {
            const Bytes bytes = damaged(r.data, state);
            survives("Cobj " + std::to_string(r.number) + " round " + std::to_string(round),
                     [&] { use_model(fcop::parse_model(bytes)); });
        }
    }
    check(seen > 0, "M2C has models");
    fcop::MissionFile global = fcop::load_mission(cd_file(game_dir, L"missions\\GlblData"));
    for (const char* type : {"Csfx", "Cpyr", "Cshd"})
        damage_resources("GlblData", global, type, rounds(30), [&] { fcop::load_effects(global, mission); });
    const Bytes* wave = nullptr;
    for (const fcop::Resource& r : global.resources)
        if (r.type == "Cwav") wave = &r.data;
    check(wave != nullptr, "GlblData has sounds");
    if (wave) damage_many("Cwav", *wave, rounds(100), use_wave);
    fcop::hud::Art art;
    for (const char* type : {"Cfnt", "Cbmp"})
        damage_resources("GlblData", global, type, rounds(30), [&] { fcop::hud::load_art(global, art); });
}

RE_TEST_DATA(broken_pictures_and_program) {
    damage_many("febmp", read_all(cd_file(game_dir, L"febmp.bin")), rounds(30), [](const Bytes& b) {
        fcop::MenuArt pictures;
        fcop::parse_menu_art(b.data(), b.size(), pictures);
    });
    damage_many("Load.BMP", read_all(cd_file(game_dir, L"missions\\Load.BMP")), rounds(200), [](const Bytes& b) {
        fcop::Image image;
        fcop::decode_bmp(b.data(), b.size(), image);
    });
    TempFile file;
    damage_many("FCopLAPD.exe", read_all(cd_file(game_dir, L"FCopLAPD.exe")), rounds(60), [&](const Bytes& b) {
        file.write(b);
        fcop::ResultTexts texts;
        fcop::load_result_texts(file.path, texts);
        fcop::TileShapes shapes;
        fcop::load_tile_shapes(file.path, shapes);
        const fcop::MenuSounds sounds(file.path);
        sounds.has(0);
    });
}

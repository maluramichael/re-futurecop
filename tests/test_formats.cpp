// Every statement about the data that docs/formate.md and docs/plan.md call verified, checked against the own copy.
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "data/mission_file.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

using Bytes = std::vector<std::uint8_t>;

const char* const kMissions[] = {"ConFt", "GlblData", "HK",   "JOKE", "LAX1", "LAX2", "M1A1", "M2C",
                                 "M3A",   "M3B",      "M4A1", "Mp",   "OV",   "OVMP", "Slim", "Un"};

Bytes read(const std::wstring& path) {
    Bytes out;
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return out;
    std::uint8_t part[65536];
    for (std::size_t n; (n = std::fread(part, 1, sizeof(part), f)) > 0;) out.insert(out.end(), part, part + n);
    std::fclose(f);
    return out;
}

// Reads past the end give 0: a failed check must not crash the run.
std::uint32_t u32(const Bytes& b, std::size_t at) {
    if (at + 4 > b.size()) return 0;
    return b[at] | (b[at + 1] << 8) | (b[at + 2] << 16) | (static_cast<std::uint32_t>(b[at + 3]) << 24);
}

std::uint32_t u16(const Bytes& b, std::size_t at) {
    return at + 2 > b.size() ? 0 : b[at] | (b[at + 1] << 8);
}

bool tag_at(const Bytes& b, std::size_t at, const char* tag) {
    if (at + 4 > b.size()) return false;
    for (int i = 0; i < 4; ++i)
        if (b[at + i] != static_cast<std::uint8_t>(tag[3 - i])) return false;
    return true;
}

struct Chunk {
    std::size_t at, size;
    bool is(const Bytes& b, const char* tag) const { return tag_at(b, at, tag); }
};

// The chunks inside a resource, empty when they do not fill it exactly.
std::vector<Chunk> chunks(const Bytes& b) {
    std::vector<Chunk> out;
    std::size_t at = 0;
    while (at + 8 <= b.size()) {
        const std::size_t size = u32(b, at + 4);
        if (size < 8 || size > b.size() - at) return {};
        out.push_back({at, size});
        at += size;
    }
    return at == b.size() ? out : std::vector<Chunk>{};
}

bool wave(const Bytes& b) {
    return b.size() > 36 && std::memcmp(b.data(), "RIFF", 4) == 0 && std::memcmp(b.data() + 8, "WAVEfmt ", 8) == 0 &&
           u16(b, 20) == 1 && u16(b, 22) == 1 && u32(b, 24) == 22050 && u16(b, 34) == 16 &&
           (u32(b, 4) + 8 == b.size() || u32(b, 4) + 10 == b.size());
}

bool texture(const Bytes& b) {
    const std::vector<Chunk> c = chunks(b);
    return c.size() == 4 && c[0].is(b, "CCB ") && c[0].size == 76 && c[1].is(b, "LkUp") && c[1].size == 1032 &&
           c[2].is(b, "PX16") && c[2].size == 8 + 256 * 256 * 2 && c[3].is(b, "PLUT") && c[3].size == 532;
}

bool model(const Bytes& b) {
    const std::vector<Chunk> c = chunks(b);
    if (c.empty() || !c[0].is(b, "4DGI")) return false;
    for (const Chunk& part : c) {
        const std::size_t each = part.is(b, "3DQL") ? 12 : part.is(b, "4DVL") || part.is(b, "4DNL") ? 8 : 0;
        if (each && part.size != 16 + u32(b, part.at + 12) * each) return false;
    }
    return true;
}

bool map_grid(const Bytes& b) {
    const std::vector<Chunk> c = chunks(b);
    return c.size() == 1 && c[0].is(b, "GRDB") && c[0].size == 8 + 0x24 + std::size_t{4} * u32(b, 16) * u32(b, 20) + 4;
}

bool terrain(const Bytes& b) {
    const std::vector<Chunk> c = chunks(b);
    if (c.empty() || !c[0].is(b, "Sect") || c[0].size < 8 + 0x5C8) return false;
    const std::size_t sect = 8, tiles = u16(b, sect + 0x5C4) >> 6;
    if (b[sect + 0x367] != 0 || 8 + 0x5C8 + 4 * tiles > c[0].size) return false;
    for (std::size_t cell = 0; cell < 256; ++cell) {
        const std::uint32_t v = u16(b, sect + 0x3C4 + 2 * cell);
        if ((v >> 6) + (v & 63) > tiles) return false;
    }
    return true;
}

bool holds(const fcop::Resource& r) {
    const Bytes& b = r.data;
    if (r.type == "Cwav") return wave(b);
    if (r.type == "snds") return b.size() >= 4 && u32(b, 0) == b.size() - 4;
    if (r.type == "canm") return b.size() == 4 + 512 + std::size_t{u32(b, 0)} * 64 * 48;
    if (r.type == "Cbmp") return texture(b);
    if (r.type == "Cobj") return model(b);
    if (r.type == "Cptc") return map_grid(b);
    if (r.type == "Ctil") return terrain(b);
    return true;
}

}  // namespace

RE_TEST_DATA(resource_layouts_of_the_cd) {
    const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
    for (const char* name : kMissions) {
        const fcop::MissionFile file = fcop::load_mission(missions + fcop::test::wide(name));
        std::set<std::pair<std::string, std::uint32_t>> seen;
        std::size_t twice = 0, odd = 0;
        for (const fcop::Resource& r : file.resources) {
            twice += !seen.insert({r.type, r.number}).second;
            odd += !holds(r);
        }
        for (const fcop::Stream& s : file.streams)
            for (const fcop::Resource& r : s.resources) odd += !holds(r);
        if (twice || odd) std::printf("  %s: %zu pairs twice, %zu odd layouts\n", name, twice, odd);
        check(!file.resources.empty() && odd == 0, "layouts as documented");
        check(twice == (std::string(name) == "GlblData" ? 1u : 0u), "type and number pairs");
    }
}

RE_TEST_DATA(mission_file_parts_of_the_cd) {
    const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
    for (const char* name : kMissions) {
        const Bytes b = read(missions + fcop::test::wide(name));
        check(!b.empty() && b.size() % 0x6000 == 0, "size is a multiple of the block");
        check(tag_at(b, 0, "CTRL") && u32(b, 4) == 24, "starts with CTRL");
        if (tag_at(b, 16, "SYNC")) {
            check(std::string(name) == "GlblData", "only the common file has no parts");
            continue;
        }
        // CTRL: music, stream and data size. The file holds them in the order data, streams, music.
        const std::size_t music = u32(b, 12), stream = u32(b, 16), data = u32(b, 20);
        check(music + stream + data == b.size(), "three parts fill the file");
        check(tag_at(b, data, "SWVR") && tag_at(b, data + stream, "SWVR") && tag_at(b, data + stream + 36, "MSIC"),
              "parts start with a stream name");
    }
}

RE_TEST_DATA(menu_pictures_of_the_cd) {
    const Bytes b = read(fcop::test::wide(game_dir) + L"\\FCopLAPD\\febmp.bin");
    std::size_t at = 4, count = 0;
    while (count < u32(b, 0) && at + 6 <= b.size() && b[at] == 'B' && b[at + 1] == 'M' && u32(b, at + 2) > 0) {
        at += u32(b, at + 2);
        ++count;
    }
    check(count == 178 && u32(b, 0) == 178 && at == b.size(), "febmp.bin is a count and whole BMP files");
}

// Speech streams are named <a>_<bb>_<cc>.stream, the arenas only have music streams m...
RE_TEST_DATA(speech_numbers_of_the_cd) {
    const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
    const std::pair<const char*, char> kNumbers[] = {
        {"M2C", '1'},  {"M3A", '2'},  {"OV", '3'},   {"M3B", '4'},  {"LAX1", '5'},
        {"LAX2", '5'}, {"Un", '6'},   {"M4A1", '7'}, {"M1A1", '8'}, {"ConFt", 'm'},
        {"HK", 'm'},   {"JOKE", 'm'}, {"Mp", 'm'},   {"OVMP", 'm'}, {"Slim", 'm'},
    };
    for (const auto& [name, number] : kNumbers) {
        const fcop::MissionFile file = fcop::load_mission(missions + fcop::test::wide(name));
        std::map<char, int> count;
        // The last stream is the music of the mission.
        for (std::size_t i = 0; i + 1 < file.streams.size(); ++i) ++count[file.streams[i].name[0]];
        char most = 0;
        for (const auto& [first, n] : count)
            if (!most || n > count[most]) most = first;
        if (most != number) std::printf("  %s: %c\n", name, most);
        check(most == number, "speech number of the file");
    }
}

// The table of FCopLAPD.exe that names what belongs to a mission file: briefing, intro film, loading picture.
RE_TEST_DATA(mission_table_of_the_exe) {
    const Bytes e = read(fcop::test::wide(game_dir) + L"\\FCopLAPD\\FCopLAPD.exe");
    const std::size_t pe = u32(e, 0x3C), sections = u16(e, pe + 6), first = pe + 24 + u16(e, pe + 20);
    const std::uint32_t base = u32(e, pe + 52);
    const auto text = [&](std::uint32_t address) -> std::string {
        for (std::size_t i = 0; i < sections; ++i) {
            const std::size_t s = first + 40 * i;
            const std::uint32_t rva = u32(e, s + 12), size = u32(e, s + 16), raw = u32(e, s + 20);
            if (address - base < rva || address - base - rva >= size) continue;
            std::string out;
            for (std::size_t at = raw + (address - base - rva); at < e.size() && e[at]; ++at)
                out += static_cast<char>(e[at]);
            return out;
        }
        return "";
    };
    // name, briefing film, intro film, loading picture; six arenas, then the eight missions in play order.
    const char* const kRows[][4] = {
        {"Slim", "multibrf.mpg", "po_slim.mpg", "LdSlim.bmp"}, {"ConFt", "multibrf.mpg", "po_jungle.mpg", "LdConF.bmp"},
        {"hk", "multibrf.mpg", "po_hk.mpg", "LdHk.bmp"},       {"Ovmp", "multibrf.mpg", "po_ovmp.mpg", "LdOVMP.bmp"},
        {"Mp", "multibrf.mpg", "po_mp.mpg", "Load.bmp"},       {"Joke", "multibrf.mpg", "po_joke.mpg", "LdJk.bmp"},
        {"M2c", "brief1.mpg", "po_griff.mpg", "LdGrf.bmp"},    {"M3a", "brief2.mpg", "po_zuma.mpg", "LdCuc.bmp"},
        {"M3b", "brief3.mpg", "po_walka.mpg", "LdMaw.bmp"},    {"Ov", "brief4.mpg", "po_venice.mpg", "LdOV.bmp"},
        {"M1a1", "brief5.mpg", "po_hell.mpg", "LdHg.bmp"},     {"Un", "brief6.mpg", "po_studio.mpg", "LdUN.bmp"},
        {"Lax1", "brief7.mpg", "po_space.mpg", "LdLAX1.bmp"},  {"M4a1", "brief8.mpg", "po_lbeach.mpg", "LdLb.bmp"},
    };
    std::size_t row = 0;
    for (const auto& expected : kRows) {
        for (std::size_t i = 0; i < 4; ++i) {
            const std::string found = text(u32(e, 0x86654 + 0x18 * row + 4 * i));
            if (found != expected[i]) std::printf("  row %zu: %s instead of %s\n", row, found.c_str(), expected[i]);
            check(found == expected[i], "mission table");
        }
        ++row;
    }
}

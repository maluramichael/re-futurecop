#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "data/mission_file.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

using Bytes = std::vector<std::uint8_t>;

void put32(Bytes& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
}

void put_tag(Bytes& out, const char* tag) {
    for (int i = 3; i >= 0; --i) out.push_back(static_cast<std::uint8_t>(tag[i]));
}

Bytes chunk(const char* tag, const Bytes& body) {
    Bytes out;
    put_tag(out, tag);
    put32(out, static_cast<std::uint32_t>(body.size() + 8));
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

// SHOC, SWVR and MSIC start with two zero words and a second tag.
Bytes sub(const char* tag, const char* kind, const Bytes& rest) {
    Bytes body(8, 0);
    put_tag(body, kind);
    body.insert(body.end(), rest.begin(), rest.end());
    return chunk(tag, body);
}

Bytes header(const char* type, std::uint32_t number, std::uint32_t size) {
    Bytes rest;
    put32(rest, 2);
    put_tag(rest, type);
    put32(rest, number);
    put32(rest, size);
    return sub("SHOC", "SHDR", rest);
}

Bytes operator+(Bytes a, const Bytes& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

// A container with CTRL sizes that match its length (all of it counted as data).
Bytes container(const Bytes& chunks) {
    Bytes body;
    put32(body, 0);
    put32(body, 0);
    put32(body, 0);
    put32(body, static_cast<std::uint32_t>(chunks.size() + 24));
    return chunk("CTRL", body) + chunks;
}

fcop::MissionFile parse(const Bytes& bytes) {
    return fcop::parse_mission(bytes.data(), bytes.size());
}

bool rejected(const Bytes& chunks) {
    return !parse(container(chunks)).error.empty();
}

Bytes sample_chunks() {
    Bytes name = {'a', '.', 's', 't', 'r', 'e', 'a', 'm', 0, 'x', 'x', 'x'};
    Bytes music = {1, 0, 0, 0, 2, 0, 0, 0, 10, 11, 12, 13};  // block 0 of 1, two stereo frames
    return header("Cobj", 7, 8) + sub("SHOC", "SDAT", {1, 2, 3, 4}) + chunk("FILL", {9, 9, 9, 9}) +
           sub("SHOC", "SDAT", {5, 6, 7, 8}) + sub("SWVR", "FILE", name) + header("snds", 1, 4) +
           sub("SHOC", "SDAT", {1, 1, 1, 1}) + sub("MSIC", "MSIC", music);
}

std::string summary(const fcop::MissionFile& file) {
    std::map<std::string, std::size_t> types;
    for (const fcop::Resource& r : file.resources) ++types[r.type];
    std::size_t music = 0;
    for (const fcop::Stream& s : file.streams) {
        for (const fcop::Resource& r : s.resources) ++types[r.type];
        music += s.samples.size();
    }
    std::string out;
    for (const auto& [type, count] : types) out += type + ":" + std::to_string(count) + " ";
    return out + "streams:" + std::to_string(file.streams.size()) + " music:" + std::to_string(music);
}

struct Expected {
    const char* name;
    const char* content;
};

// Counts of the US CD: resources per type (data part and streams together), streams, bytes of music.
const Expected kFiles[] = {
    {"ConFt",
     "Cact:263 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:2 Cobj:55 Cptc:1 Csac:111 Cshd:1 Ctil:35 Ctos:1 Cwav:20 RPNS:1 "
     "snds:86 streams:87 music:1960960"},
    {"GlblData", "Cbmp:1 Cctr:1 Cfnt:7 Cpyr:1 Csfx:2 Cshd:1 Cwav:94 RPNS:1 streams:0 music:0"},
    {"HK",
     "Cact:484 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:3 Cobj:59 Cptc:1 Csac:108 Cshd:1 Ctil:52 Ctos:1 Cwav:25 RPNS:1 "
     "snds:86 streams:87 music:2402176"},
    {"JOKE",
     "Cact:276 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:2 Cobj:73 Cptc:1 Csac:102 Cshd:1 Ctil:40 Ctos:1 Cwav:25 RPNS:1 "
     "snds:86 streams:87 music:1911936"},
    {"LAX1",
     "Cact:383 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:13 Cobj:94 Cptc:1 Csac:34 Cshd:1 Ctil:49 Ctos:1 Cwav:26 RPNS:1 canm:5 "
     "snds:54 streams:55 music:2083520"},
    {"LAX2",
     "Cact:368 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:9 Cobj:92 Cptc:1 Csac:11 Cshd:1 Ctil:50 Ctos:1 Cwav:33 RPNS:1 canm:4 "
     "snds:39 streams:40 music:2083520"},
    {"M1A1",
     "Cact:368 Cbmp:10 Cctr:1 Cfun:1 Cnet:23 Cobj:69 Cptc:1 Csac:118 Cshd:1 Ctil:60 Ctos:1 Cwav:33 RPNS:1 canm:6 "
     "snds:37 streams:38 music:2475712"},
    {"M2C",
     "Cact:767 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:29 Cobj:139 Cptc:1 Csac:55 Cshd:1 Ctil:38 Ctos:1 Cwav:33 RPNS:1 "
     "canm:8 snds:57 streams:58 music:2745344"},
    {"M3A",
     "Cact:329 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:22 Cobj:95 Cptc:1 Csac:53 Cshd:1 Ctil:37 Ctos:1 Cwav:34 RPNS:1 canm:7 "
     "snds:55 streams:56 music:2475712"},
    {"M3B",
     "Cact:446 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:21 Cobj:77 Cptc:1 Csac:33 Cshd:1 Ctil:48 Ctos:1 Cwav:45 RPNS:1 canm:6 "
     "snds:57 streams:58 music:2500224"},
    {"M4A1",
     "Cact:703 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:11 Cobj:103 Cptc:1 Csac:72 Cshd:1 Ctil:49 Ctos:1 Cwav:48 RPNS:1 "
     "canm:25 snds:134 streams:135 music:2353152"},
    {"Mp",
     "Cact:146 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:2 Cobj:47 Cptc:1 Csac:108 Cshd:1 Ctil:49 Ctos:1 Cwav:20 RPNS:1 "
     "snds:86 streams:87 music:6667264"},
    {"OV",
     "Cact:882 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:12 Cobj:88 Cptc:1 Csac:46 Cshd:1 Ctil:80 Ctos:1 Cwav:42 RPNS:1 "
     "canm:11 snds:60 streams:61 music:2157056"},
    {"OVMP",
     "Cact:146 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:2 Cobj:47 Cptc:1 Csac:119 Cshd:1 Ctil:94 Ctos:1 Cwav:17 RPNS:1 "
     "snds:86 streams:87 music:1985472"},
    {"Slim",
     "Cact:283 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:2 Cobj:76 Cptc:1 Csac:102 Cshd:1 Ctil:40 Ctos:1 Cwav:25 RPNS:1 "
     "snds:86 streams:87 music:2181568"},
    {"Un",
     "Cact:510 Cbmp:10 Cctr:1 Cdcs:1 Cfun:1 Cnet:21 Cobj:95 Cptc:1 Csac:80 Cshd:1 Ctil:44 Ctos:1 Cwav:43 RPNS:1 "
     "canm:11 snds:89 streams:90 music:2402176"},
};

}  // namespace

RE_TEST(mission_file_reads_resources_and_streams) {
    const fcop::MissionFile file = parse(container(sample_chunks()));
    check(file.error.empty(), "small container is read");
    check(file.resources.size() == 1 && file.streams.size() == 1, "one resource and one stream");
    if (file.resources.size() != 1 || file.streams.size() != 1) return;
    const fcop::Resource* r = fcop::find_resource(file.resources, "Cobj", 7);
    check(r && r->data == Bytes{1, 2, 3, 4, 5, 6, 7, 8}, "data chunks are joined across FILL");
    check(!fcop::find_resource(file.resources, "Cobj", 8) && !fcop::find_resource(file.resources, "snds", 1),
          "lookup by type and number");
    const fcop::Stream& s = file.streams[0];
    check(s.name == "a.stream" && s.resources.size() == 1 && s.samples == Bytes{10, 11, 12, 13}, "stream content");

    // A block ends after 0x6000 bytes: with four bytes left there is only the bare tag.
    Bytes to_end(0x6000 - 24 - 4 - 8, 0);
    Bytes tail;
    put_tag(tail, "FILL");
    check(parse(container(chunk("FILL", to_end) + tail + sample_chunks())).error.empty(), "bare FILL tag");
}

RE_TEST(mission_file_rejects_broken_sizes) {
    const Bytes good = container(sample_chunks());
    for (std::size_t n = 0; n < good.size(); ++n)
        check(!parse(Bytes(good.begin(), good.begin() + n)).error.empty(), "every cut file is rejected");
    // Any byte may be wrong: no crash and no read outside the buffer (AddressSanitizer in tools/check.ps1).
    for (std::size_t i = 0; i < good.size(); ++i)
        for (const int value : {0x00, 0x07, 0x7F, 0xFF}) {
            Bytes bad = good;
            bad[i] = static_cast<std::uint8_t>(value);
            parse(bad);
        }

    for (const std::uint32_t size : {0u, 7u, 0x6001u, 0xFFFFFFFFu}) {
        Bytes broken = chunk("FILL", {0, 0, 0, 0});
        Bytes field;
        put32(field, size);
        std::copy(field.begin(), field.end(), broken.begin() + 4);
        check(rejected(broken), "broken chunk size");
    }
    check(rejected(header("Cobj", 1, 0xFFFFFFFF)), "resource that never completes");
    check(rejected(header("Cobj", 1, 2) + sub("SHOC", "SDAT", {1, 2, 3, 4})), "too much data");
    check(rejected(sub("SHOC", "SDAT", {1, 2, 3, 4})), "data without header");
    check(rejected(sub("SHOC", "SHDR", {1, 2, 3, 4})), "short header");
    check(rejected(chunk("SHOC", {0, 0, 0, 0})), "short SHOC");
    check(rejected(sub("SWVR", "FILE", {'a', 'b'})), "name without end");
    check(rejected(sub("MSIC", "MSIC", {1, 0, 0, 0, 0, 0, 0, 0})), "music outside a stream");
    check(rejected(chunk("WHAT", {})), "unknown chunk");
    check(rejected(chunk("FILL", Bytes(0x6000 - 24 - 8 - 8, 0)) + chunk("FILL", Bytes(8, 0))), "chunk across a block");
    Bytes wrong_total = good;
    wrong_total.insert(wrong_total.end(), {'L', 'L', 'I', 'F', 8, 0, 0, 0});
    check(!parse(wrong_total).error.empty(), "file size differs from CTRL");
}

RE_TEST_DATA(mission_files_of_the_cd_are_read_completely) {
    const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
    check(std::size(kFiles) == 16, "all 16 files are listed");
    for (const Expected& expected : kFiles) {
        const fcop::MissionFile file = fcop::load_mission(missions + fcop::test::wide(expected.name));
        if (!file.error.empty()) std::printf("  %s: %s\n", expected.name, file.error.c_str());
        check(file.error.empty(), "file is read without unexplained bytes");
        const std::string content = summary(file);
        if (content != expected.content) std::printf("  {\"%s\", \"%s\"},\n", expected.name, content.c_str());
        check(content == expected.content, "resource counts");
    }
}

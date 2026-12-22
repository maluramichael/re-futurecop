#include "data/mission_file.h"

#include <cstdio>
#include <cstring>

#include "core/os.h"

namespace fcop {
namespace {

// Chunks never cross a block: the rest of a block is a FILL chunk, or its bare tag when no size field fits.
constexpr std::size_t kBlock = 0x6000;

std::uint32_t u32(const std::uint8_t* p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

// Tags are stored backwards.
std::string tag(const std::uint8_t* p) {
    return {static_cast<char>(p[3]), static_cast<char>(p[2]), static_cast<char>(p[1]), static_cast<char>(p[0])};
}

struct Parser {
    MissionFile file;
    std::size_t at = 0;        // offset of the chunk in work
    std::size_t expected = 0;  // data size the open resource still has to receive
    std::size_t blocks = 0;    // MSIC blocks the open stream still has to receive

    bool fail(const char* what) {
        char text[128];
        std::snprintf(text, sizeof(text), "%s at offset 0x%zx", what, at);
        file.error = text;
        return false;
    }

    std::vector<Resource>& resources() { return file.streams.empty() ? file.resources : file.streams.back().resources; }

    // CTRL gives the sizes of the music, stream and data part; the common file holds "SYNC" instead.
    bool ctrl(const std::uint8_t* c, std::size_t size, std::size_t total) {
        if (size != 24) return fail("CTRL of unknown size");
        if (tag(c + 16) == "SYNC") return true;
        const std::uint64_t sum = std::uint64_t{u32(c + 12)} + u32(c + 16) + u32(c + 20);
        return sum == total || fail("file size differs from CTRL");
    }

    bool shoc(const std::uint8_t* c, std::size_t size) {
        if (size < 20) return fail("short SHOC chunk");
        const std::string kind = tag(c + 16);
        if (kind == "SHDR") {
            if (size < 36) return fail("short SHDR chunk");
            if (expected) return fail("resource is incomplete");
            Resource r;
            r.type = tag(c + 24);
            r.number = u32(c + 28);
            r.header.assign(c + 20, c + size);
            expected = u32(c + 32);
            resources().push_back(std::move(r));
            return true;
        }
        if (kind != "SDAT") return fail("unknown SHOC chunk");
        if (size - 20 > expected) return fail("more data than the resource header says");
        expected -= size - 20;
        if (size > 20) resources().back().data.insert(resources().back().data.end(), c + 20, c + size);
        return true;
    }

    bool swvr(const std::uint8_t* c, std::size_t size) {
        if (size < 21 || tag(c + 16) != "FILE") return fail("unknown SWVR chunk");
        if (expected || blocks) return fail("stream or resource is incomplete");
        const char* name = reinterpret_cast<const char*>(c + 20);
        const void* end = std::memchr(name, 0, size - 20);
        if (!end) return fail("stream name without end");
        Stream stream;
        stream.name.assign(name, static_cast<const char*>(end));
        stream.at = at;
        file.streams.push_back(std::move(stream));
        return true;
    }

    bool msic(const std::uint8_t* c, std::size_t size) {
        if (size < 28 || tag(c + 16) != "MSIC") return fail("unknown MSIC chunk");
        if (file.streams.empty() || expected) return fail("music outside a stream");
        std::vector<std::uint8_t>& samples = file.streams.back().samples;
        const std::size_t total = c[20] | (c[21] << 8), index = c[22] | (c[23] << 8);
        if (index == 0 && !blocks) blocks = total;
        if (!blocks || index + blocks != total) return fail("music block out of order");
        if (u32(c + 24) * std::uint64_t{2} != size - 28) return fail("music block of wrong size");
        samples.insert(samples.end(), c + 28, c + size);
        --blocks;
        return true;
    }

    bool run(const std::uint8_t* bytes, std::size_t size) {
        while (at < size) {
            const std::size_t room = kBlock - at % kBlock, left = size - at;
            const std::uint8_t* c = bytes + at;
            if (room < 8) {
                if (room != 4 || left < 4 || tag(c) != "FILL") return fail("unexplained bytes at the end of a block");
                ++file.chunks["FILL"];
                at += 4;
                continue;
            }
            if (left < 8) return fail("unexplained bytes at the end of the file");
            const std::string name = tag(c);
            const std::size_t length = u32(c + 4);
            if (length < 8 || length > left || length > room) return fail("broken chunk size");
            if (at == 0 ? name != "CTRL" : name == "CTRL") return fail("CTRL is not the first chunk");
            if (name == "CTRL") {
                if (!ctrl(c, length, size)) return false;
            } else if (name == "SHOC") {
                if (!shoc(c, length)) return false;
            } else if (name == "SWVR") {
                if (!swvr(c, length)) return false;
            } else if (name == "MSIC") {
                if (!msic(c, length)) return false;
            } else if (name != "FILL") {  // FILL holds leftovers of the tool that wrote the CD
                return fail("unknown chunk");
            }
            ++file.chunks[name];
            at += length;
        }
        if (expected || blocks) return fail("file ends inside a resource");
        return size != 0 || fail("empty file");
    }
};

}  // namespace

MissionFile parse_mission(const std::uint8_t* bytes, std::size_t size) {
    Parser parser;
    parser.run(bytes, size);
    return std::move(parser.file);
}

MissionFile load_mission(const std::wstring& path) {
    MissionFile failed;
    failed.error = "cannot read the file";
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return failed;
    std::vector<std::uint8_t> bytes;
    // The largest mission file has 22 MB; anything far above that is not one.
    constexpr long kLimit = 64L << 20;
    if (std::fseek(f, 0, SEEK_END) == 0) {
        const long size = std::ftell(f);
        if (size > 0 && size <= kLimit && std::fseek(f, 0, SEEK_SET) == 0) {
            bytes.resize(static_cast<std::size_t>(size));
            if (std::fread(bytes.data(), 1, bytes.size(), f) != bytes.size()) bytes.clear();
        }
    }
    std::fclose(f);
    return bytes.empty() ? failed : parse_mission(bytes.data(), bytes.size());
}

const Resource* find_resource(const std::vector<Resource>& list, const char* type, std::uint32_t number) {
    for (const Resource& r : list)
        if (r.number == number && r.type == type) return &r;
    return nullptr;
}

}  // namespace fcop

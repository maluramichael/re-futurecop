#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// The chunks inside a resource: tag (stored backwards), u32 size including these 8 bytes, content.
namespace fcop {

inline std::uint32_t le16(const std::uint8_t* p) {
    return p[0] | (p[1] << 8);
}

inline std::uint32_t le32(const std::uint8_t* p) {
    return le16(p) | (le16(p + 2) << 16);
}

struct Chunk {
    std::string tag;                     // in reading order
    const std::uint8_t* data = nullptr;  // behind tag and size
    std::size_t size = 0;
};

// In file order. Empty when the sizes do not add up.
inline std::vector<Chunk> read_chunks(const std::vector<std::uint8_t>& bytes) {
    std::vector<Chunk> out;
    for (std::size_t at = 0; at < bytes.size();) {
        if (bytes.size() - at < 8) return {};
        const std::uint8_t* c = bytes.data() + at;
        const std::size_t length = le32(c + 4);
        if (length < 8 || length > bytes.size() - at) return {};
        out.push_back(
            {{static_cast<char>(c[3]), static_cast<char>(c[2]), static_cast<char>(c[1]), static_cast<char>(c[0])},
             c + 8,
             length - 8});
        at += length;
    }
    return out;
}

// The last chunk with this tag, or one without data.
inline Chunk find_chunk(const std::vector<Chunk>& chunks, const char* tag) {
    Chunk found;
    for (const Chunk& c : chunks)
        if (c.tag == tag) found = c;
    return found;
}

}  // namespace fcop

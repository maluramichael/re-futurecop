#include "data/font.h"

#include <cstring>

#include "data/chunks.h"

namespace fcop {

bool parse_font(const std::vector<std::uint8_t>& data, Font& out) {
    constexpr std::size_t kHead = 0x20, kGlyph = 11, kPixels = 0x10;
    if (data.size() < kHead || std::memcmp(data.data(), "FNTP", 4) != 0) return false;
    const std::size_t count = le16(&data[0x0A]), table = le32(&data[0x14]), atlas = le32(&data[0x1C]);
    if (table > data.size() || count * kGlyph > data.size() - table) return false;
    // 'D' marks one bit per texel, no font of the game has it.
    if (atlas > data.size() || data.size() - atlas < kPixels || data[atlas] == 'D') return false;
    const int width = static_cast<int>(le16(&data[atlas + 4])), height = static_cast<int>(le16(&data[atlas + 6]));
    if (width <= 0 || width > 1024 || height <= 0 || height > 1024) return false;
    const std::size_t stride = static_cast<std::size_t>((width * 4 + 31) / 32) * 4;
    if (stride * height > data.size() - atlas - kPixels) return false;

    out = {};
    for (std::size_t i = 0; i < count; ++i) {
        const std::uint8_t* g = &data[table + i * kGlyph];
        const Glyph glyph{g[2],
                          g[3],
                          static_cast<int>(le16(g + 4)),
                          static_cast<int>(le16(g + 6)),
                          g[8],
                          static_cast<std::int8_t>(g[9]),
                          static_cast<std::int8_t>(g[10])};
        if (glyph.x + glyph.width > width || glyph.y + glyph.height > height) return false;
        out.glyphs[g[0]] = glyph;
    }
    out.atlas.width = width;
    out.atlas.height = height;
    out.atlas.pixels.assign(static_cast<std::size_t>(width) * height, 0);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const int byte = data[atlas + kPixels + y * stride + x / 2];
            const int step = x & 1 ? byte & 15 : byte >> 4;  // the high half is the left texel
            if (!step) continue;
            const std::uint32_t grey = static_cast<std::uint32_t>((step + 1) * 255 / 16);
            out.atlas.pixels[static_cast<std::size_t>(y) * width + x] =
                (step <= 5 ? 0x7F000000u : 0xFF000000u) | grey * 0x010101u;
        }
    return true;
}

}  // namespace fcop

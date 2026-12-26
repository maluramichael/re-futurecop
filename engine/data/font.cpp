#include "data/font.h"

#include <algorithm>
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

int text_width(const Font& font, const std::string& text) {
    int width = 0;
    for (const char ch : text) width += font.glyphs[static_cast<unsigned char>(ch)].advance;
    return width;
}

std::uint32_t mix(std::uint32_t b, std::uint32_t a) {
    const std::uint32_t share = a >> 24;
    std::uint32_t out = 0;
    for (const int shift : {0, 8, 16})
        out |= ((((a >> shift) & 0xFF) * share + ((b >> shift) & 0xFF) * (255 - share)) / 255) << shift;
    return out;
}

void draw_text(Image& dst, const Font& font, float x, float y, float scale, const std::string& text,
               std::uint32_t color) {
    float at = 0;  // in pixels of the font
    for (const char ch : text) {
        const Glyph& g = font.glyphs[static_cast<unsigned char>(ch)];
        const int x0 = static_cast<int>(x + (at + g.left) * scale);
        const int x1 = static_cast<int>(x + (at + g.left + g.width) * scale);
        const int y0 = static_cast<int>(y + g.top * scale), y1 = static_cast<int>(y + (g.top + g.height) * scale);
        for (int j = std::max(y0, 0); j < std::min(y1, dst.height); ++j)
            for (int i = std::max(x0, 0); i < std::min(x1, dst.width); ++i) {
                const int u = std::min(static_cast<int>((i - x0) / scale), g.width - 1);
                const int v = std::min(static_cast<int>((j - y0) / scale), g.height - 1);
                const std::uint32_t texel =
                    font.atlas.pixels[static_cast<std::size_t>(g.y + v) * font.atlas.width + g.x + u];
                if (!(texel >> 24)) continue;
                std::uint32_t tinted = texel & 0xFF000000u;
                for (const int shift : {0, 8, 16})
                    tinted |= (((color >> shift) & 0xFF) * ((texel >> shift) & 0xFF) / 255) << shift;
                std::uint32_t& pixel = dst.pixels[static_cast<std::size_t>(j) * dst.width + i];
                pixel = mix(pixel, tinted);
            }
        at += g.advance;
    }
}

}  // namespace fcop

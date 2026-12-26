#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "gfx/image.h"

// The fonts of the game (Cfnt, in missions/GlblData). Layout in docs/formate.md.
namespace fcop {

struct Glyph {
    int width = 0, height = 0;
    int x = 0, y = 0;  // in the atlas
    int advance = 0, left = 0, top = 0;
};

struct Font {
    std::array<Glyph, 256> glyphs;  // by character code, width 0 where the font has none
    // Grey on transparent, the colour comes from the drawing. The faint steps mix half.
    Image atlas;
};

// false when the bytes are not a font.
bool parse_font(const std::vector<std::uint8_t>& data, Font& out);

// Width in pixels of the font.
int text_width(const Font& font, const std::string& text);
// The colour of a over b by the share in the top byte of a.
std::uint32_t mix(std::uint32_t b, std::uint32_t a);
// Into dst, the top left of the line at (x, y), each pixel of the font `scale` pixels wide, in color (ARGB).
void draw_text(Image& dst, const Font& font, float x, float y, float scale, const std::string& text,
               std::uint32_t color);

}  // namespace fcop

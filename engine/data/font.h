#pragma once
#include <array>
#include <cstdint>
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

}  // namespace fcop

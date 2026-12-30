#include "hud/hud.h"

#include <algorithm>
#include <cmath>

#include "core/octagonal.h"

namespace fcop {
namespace hud {
namespace {

constexpr float kPi = 3.14159265f;
constexpr std::uint32_t kWhite = 0xFFFFFFFF;
// Tints of textures and of the font: 0x80 shows the texel as it is.
constexpr std::uint32_t kPlain = 0xFF808080, kIcon = 0xFF606060, kIconBlink = 0xFFC0A0A0;
constexpr std::uint32_t kTextWhite = 0xFF808080, kTextYellow = 0xFF808000, kTextOrange = 0xFF644200;

// The colours of the program's font by their number, as tints: five bits a channel, 31 shows the texel as it is.
constexpr std::uint32_t tint(int r, int g, int b) {
    return 0xFF000000u | (static_cast<std::uint32_t>(r * 128 / 31) << 16) |
           (static_cast<std::uint32_t>(g * 128 / 31) << 8) | static_cast<std::uint32_t>(b * 128 / 31);
}
constexpr std::uint32_t kFont[] = {
    tint(0, 0, 0),   tint(31, 10, 10), tint(10, 31, 10), tint(10, 10, 31), tint(16, 16, 16), tint(31, 0, 0),
    tint(0, 31, 0),  tint(0, 0, 31),   tint(31, 31, 31), tint(31, 31, 0),  tint(31, 0, 31),  tint(0, 31, 31),
    tint(24, 16, 0), tint(20, 0, 20),  tint(0, 20, 20),  tint(19, 25, 25), tint(11, 23, 31)};
constexpr int kInkRed = 1, kInkGreen = 2, kInkBlue = 3, kInkWhite = 8, kInkYellow = 9;
// The dark red, blue, green and black behind the numbers. assumption: half see-through, as the program flags them.
constexpr std::uint32_t kShade = 0x80000008, kRedShade = 0x80600000, kBlueShade = 0x80000060, kGreenShade = 0x80006000;

// The colours of radar and map by the low five bits of a marker byte, as the program fills them; 0 is not shown.
constexpr std::uint32_t kPalette[32] = {0,        0xF80000, 0x0000F8, 0x00F800, 0x00F8F8, 0xF8F800, 0xF800F8, 0xF8F8F8,
                                        0xF87800, 0x780000, 0x000078, 0x007800, 0x007878, 0x787800, 0x780078, 0x787878,
                                        0x783800, 0xF80000, 0x0000F8, 0x00F800, 0xF88080, 0x7080F8, 0x80F880, 0xF80000,
                                        0x0000F8, 0x00F800, 0x00F8F8, 0xF8F800, 0xF800F8, 0xF8F8F8, 0xF87800, 0x787878};
constexpr int kBlinking = 23;          // on the radar this colour and those above it
constexpr int kPlayerByte = 0x20 | 7;  // a white triangle

std::uint32_t colour_of(int byte) {
    return 0xFF000000 | kPalette[byte & 31];
}

std::uint32_t half(std::uint32_t c) {
    return (c & 0xFF000000) | ((c >> 1) & 0x7F7F7F);
}

// The colours of a triangle on the map, at its back and at its tip. The program lets the double colour run out to the
// single one, and its software renderer cuts off what is above 255: a colour from 0x80 on runs out to black.
struct Shades {
    std::uint32_t back = 0xFF000000, tip = 0xFF000000;
};
Shades map_shades(int byte) {
    Shades out;
    for (const int shift : {0, 8, 16}) {
        const std::uint32_t v = (kPalette[byte & 31] >> shift) & 255;
        out.back |= std::min(255u, v * 2) << shift;
        if (v < 0x80) out.tip |= v << shift;
    }
    return out;
}

std::uint32_t rgb(float r, float g, float b) {
    const auto byte = [](float v) { return static_cast<std::uint32_t>(std::clamp(v, 0.0f, 255.0f)); };
    return 0xFF000000 | (byte(r) << 16) | (byte(g) << 8) | byte(b);
}

// Places of the 640x480 picture in the frame: scaled to fit, at the left edge (the radio window at the right one)
// and at the top or the bottom.
struct Frame {
    float scale, width, height;
    Frame(int frame_width, int frame_height)
        : scale(std::min(frame_width / 640.0f, frame_height / 480.0f)),
          width(static_cast<float>(frame_width)),
          height(static_cast<float>(frame_height)) {}
    float x(float v) const { return v * scale; }
    float right(float v) const { return width - (640 - v) * scale; }
    float top(float v) const { return v * scale; }
    float bottom(float v) const { return height - (480 - v) * scale; }
};

void blip_shape(Overlay& out, float x, float y, float s, int byte) {
    const std::uint32_t c = colour_of(byte);
    const int shape = byte >> 5;
    if (shape == 0) {
        constexpr float u = 128.0f / kTextureSize, v = 201.0f / kTextureSize, size = 3.0f / kTextureSize;
        const std::uint32_t tint = 0xFF000000 | (c & 0xFFFFFF);
        // The program puts it a pixel lower than the other two shapes (FCopLAPD.exe 0x44a950).
        out.rect(x - 3 * s, y - 2 * s, x + 3 * s, y + 4 * s, tint, kBlipPage, u, v, u + size, v + size);
    } else if (shape == 1) {
        out.triangle(0, {x, y - 4 * s, c, 0, 0}, {x + 8 * s, y + 4 * s, c, 0, 0}, {x - 8 * s, y + 4 * s, c, 0, 0});
    } else {
        out.quad(0,
                 {{x, y - 6 * s, c, 0, 0}, {x + 6 * s, y, c, 0, 0}, {x, y + 6 * s, c, 0, 0}, {x - 6 * s, y, c, 0, 0}});
    }
}

// The software renderer of the program drops a line that begins and ends in the same column or the same row of pixels
// (FCopLAPD.exe 0x40cc30), its path for 3D cards does not (0x456270). So the north stroke is missing while the player
// looks along an axis. x and y are its direction on the disc; the sums are those of 0x44a400, in pixels of the 640x480
// picture at any frame size.
bool north_shows(float x, float y) {
    const auto spans = [](float direction) {
        const long d = std::lround(direction * 0x10000);
        return (0x1E0000 + d * 24) >> 15 != (0x1E0000 + d * 30) >> 15;  // radius 48 and 60 around 60
    };
    return spans(x) && spans(y);
}

void radar(Overlay& out, const Art& art, const State& state, const Frame& f) {
    constexpr float kCentre = 60, kPixels = 3, kRange = 0x25555 / 8192.0f;  // pixels a cell, reach in cells
    const float s = f.scale;
    const float w = static_cast<float>(art.sheet.width), h = static_cast<float>(art.sheet.height);
    // The program draws the see-through disc twice.
    for (int i = 0; i < 2; ++i)
        out.rect(f.x(4), f.top(4), f.x(116), f.top(116), kPlain, kSheet, 0x8E / w, 1 / h, 0xFE / w, 0x71 / h);

    const float cos = std::cos(state.heading), sin = std::sin(state.heading);
    // A direction on the ground as the disc shows it, the player's heading up.
    const auto turn = [&](float east, float south, float& x, float& y) {
        x = -east * sin + south * cos;
        y = -(east * cos + south * sin);
    };
    // A white stroke at the rim marks north.
    float nx = 0, ny = 0;
    turn(0, -1, nx, ny);
    const auto stroke = [&](float radius, float aside) {
        return OverlayVertex{f.x(kCentre + nx * radius - ny * aside), f.top(kCentre + ny * radius + nx * aside),
                             0xFFF8F8F8, 0, 0};
    };
    if (north_shows(nx, ny)) out.quad(0, {stroke(48, 0), stroke(60, 0), stroke(60, 1), stroke(48, 1)});
    const bool blink = (state.ticks & 0x80) != 0;
    const auto blip = [&](float east, float south, int byte) {
        const float de = east - state.east, ds = south - state.south;
        if (!(byte & 31) || octagonal(de, ds) > kRange) return;
        if ((byte & 31) >= kBlinking && !blink) return;
        float x = 0, y = 0;
        turn(de, ds, x, y);
        blip_shape(out, f.x(kCentre + x * kPixels), f.top(kCentre + y * kPixels), s, byte);
    };
    for (const Marker& m : state.markers) {
        const float de = m.east - state.east, ds = m.south - state.south;
        if (!(m.flags & 1) || (std::abs(de) <= 1 && std::abs(ds) <= 1) || !(state.ticks & 0x180)) continue;
        // An arrow from radius 48 to 60 towards the mark.
        float x = 0, y = 0;
        turn(de, ds, x, y);
        const float length = std::hypot(x, y);
        x /= length;
        y /= length;
        const std::uint32_t c = colour_of(m.colour);
        const auto at = [&](float radius, float aside) {
            return OverlayVertex{f.x(kCentre + x * radius - y * aside), f.top(kCentre + y * radius + x * aside), c, 0,
                                 0};
        };
        out.triangle(0, at(48, -6), at(60, 0), at(48, 6));
    }
    // The player, a white triangle, is the first in the program's list, so all others lie on top of it.
    blip_shape(out, f.x(kCentre), f.top(kCentre), s, kPlayerByte);
    for (const Contact& c : state.contacts) blip(c.east, c.south, c.byte);
    for (const Marker& m : state.markers)
        if (m.flags & 4) blip(m.east, m.south, m.colour);
}

// x(v) places it at the left or the right edge.
void armour(Overlay& out, float value, int ticks, const Frame& f, bool right) {
    const auto x = [&](float v) { return right ? f.right(v + 604) : f.x(v); };
    const float a = std::clamp(value, 0.0f, 1.0f);
    out.rect(x(10), f.bottom(340), x(26), f.bottom(436), 0x80200000);
    const float length = std::floor(a * 96 + 0.5f);
    std::uint32_t full = rgb(0x7F - 0x3F * a, 0x1F + 0x60 * a, 0x40 * a);
    // A third and below blinks.
    if (a <= 1.0f / 3 && (ticks & 0xFF) > 0x7F) full = half(full);
    const std::uint32_t edge = half(half(full));
    const float y = f.bottom(436 - length), bottom = f.bottom(436);
    out.quad(
        0, {{x(10), y, edge, 0, 0}, {x(18), y, full, 0, 0}, {x(18), bottom, full, 0, 0}, {x(10), bottom, edge, 0, 0}});
    out.quad(
        0, {{x(18), y, full, 0, 0}, {x(26), y, edge, 0, 0}, {x(26), bottom, edge, 0, 0}, {x(18), bottom, full, 0, 0}});
    for (const float at : {340.0f, 388.0f, 434.0f}) out.rect(x(14), f.bottom(at), x(22), f.bottom(at + 2), kWhite);
    for (const float at : {364.0f, 412.0f}) out.rect(x(16), f.bottom(at), x(20), f.bottom(at + 2), kWhite);
}

void weapons(Overlay& out, const Art& art, const State& state, const Frame& f) {
    const float w = static_cast<float>(art.sheet.width), h = static_cast<float>(art.sheet.height);
    const auto icon = [&](float x, int column, std::uint32_t tint) {
        const float u = 1 + 34.0f * column;
        out.rect(f.x(x), f.bottom(440), f.x(x + 32), f.bottom(472), tint, kSheet, u / w, 1 / h, (u + 32) / w, 33 / h);
    };
    icon(4, 0, kIcon);  // the badge
    const bool blink = (state.ticks & 0x40) != 0;
    for (int slot = 0; slot < 3; ++slot) {
        const Slot& s = state.weapons[slot];
        icon(82.0f * slot + 48, slot + 1, s.power > 0 && blink ? kIconBlink : kIcon);
        const float x = 82.0f * (slot + 1);
        text(out, art, std::to_string(s.ammo), x, f.bottom(456), kTextWhite, f.scale);
        if (s.power > 0)
            text(out, art, std::to_string(s.power), x, f.bottom(436), blink ? kTextOrange : kTextYellow, f.scale);
    }
}

// The dispatcher at the bottom right: the picture twice its size from (508, 380).
void radio(Overlay& out, const std::uint32_t* picture, const Frame& f) {
    for (int y = 0; y < kVideoHeight; ++y)
        for (int x = 0; x < kVideoWidth; ++x) {
            const float left = 508 + 2.0f * x, top = 380 + 2.0f * y;
            out.rect(f.right(left), f.bottom(top), f.right(left + 2), f.bottom(top + 2), picture[y * kVideoWidth + x]);
        }
}

float width_of(const Art& art, const std::string& line) {
    float out = 0;
    for (const char c : line) {
        const auto code = static_cast<unsigned char>(c);
        if (code < 10 || code > 31) out += art.font.glyphs[code].advance;
    }
    return out;
}

// Points, tanks and jet choppers of both sides at the top right, the level and the opponent's armour below.
void score(Overlay& out, const Art& art, const State& state, const Frame& f) {
    const Score& s = *state.score;
    const bool blink = (state.ticks & 0x80) != 0;
    for (int side = 0; side < 2; ++side) {
        const float top = side ? 52.0f : 4.0f;
        const int colour = side ? kInkBlue : kInkRed;
        const bool call = s.outposts_free && s.points[side] >= 30 && blink;
        char line[32];
        out.rect(f.right(574), f.top(top), f.right(618), f.top(top + 20), kShade);
        std::snprintf(line, sizeof line, "%03d", s.points[side]);
        text(out, art, line, f.right(580) / f.scale, f.top(top), kFont[call ? kInkYellow : colour], f.scale);
        out.rect(f.right(558), f.top(top + 24), f.right(618), f.top(top + 44), kShade);
        std::snprintf(line, sizeof line, "%02d/%02d", s.tanks[side], s.jets[side]);
        text(out, art, line, f.right(564) / f.scale, f.top(top + 24), kFont[colour], f.scale);
    }
    // The opponent has its badge at the right, as the walker has at the left.
    const float w = static_cast<float>(art.sheet.width), h = static_cast<float>(art.sheet.height);
    out.rect(f.right(604), f.bottom(440), f.right(636), f.bottom(472), kIcon, kSheet, 1 / w, 1 / h, 33 / w, 33 / h);
    char level[16];
    std::snprintf(level, sizeof level, "L%02d", s.level);
    text(out, art, level, f.right(572) / f.scale, f.bottom(456), kFont[kInkWhite], f.scale);
}

void reticle(Overlay& out, const State& state, const Frame& f) {
    const float s = f.scale;
    if (state.line) {
        // A red glimmer one pixel wide from the gun.
        const float dx = state.target_x - state.gun_x, dy = state.target_y - state.gun_y;
        const float length = std::max(std::hypot(dx, dy), 1.0f);
        const float ox = -dy / length * s / 2, oy = dx / length * s / 2;
        constexpr std::uint32_t kRed = 0xFF400000;
        out.quad(0,
                 {{state.gun_x + ox, state.gun_y + oy, kRed, 0, 0},
                  {state.target_x + ox, state.target_y + oy, kRed, 0, 0},
                  {state.target_x - ox, state.target_y - oy, kRed, 0, 0},
                  {state.gun_x - ox, state.gun_y - oy, kRed, 0, 0}},
                 true);
    }
    constexpr float v = 210.0f / kTextureSize, size = 16.0f / kTextureSize;
    out.rect(state.target_x - 16 * s, state.target_y - 16 * s, state.target_x + 16 * s, state.target_y + 16 * s, kPlain,
             kReticlePage, 0, v, size, v + size);
}

// The overview at the top left of the map screen: the whole area, the player, the marks and the view over them. The
// program counts in 54 units an axis, two pixels each (ProjectToRadar, FCopLAPD.exe 0x455d30).
void overview(Overlay& out, const State& state, const MapView& view, const Frame& f) {
    constexpr float kUnits = 54, kViewEast = 32, kViewSouth = 24;  // the last two in cells
    constexpr std::uint32_t kGround = 0x80203050, kBrown = 0x80805000, kView = 0x80F8F8F8;
    const float east_scale = kUnits / std::max(view.high_east - view.low, 1.0f);
    const float south_scale = kUnits / std::max(view.high_south - view.low, 1.0f);
    const auto unit = [&](float at, float scale) {
        return std::clamp(std::floor((at - view.low) * scale + 0.5f), 0.0f, kUnits - 1);
    };
    const auto box = [&](float x, float y, float right, float bottom, std::uint32_t c) {
        out.rect(f.x(x), f.top(y), f.x(right), f.top(bottom), c);
    };
    box(6, 6, 114, 114, kGround);
    for (const float y : {4.0f, 114.0f}) box(4, y, 116, y + 2, kBrown);
    for (const float x : {4.0f, 114.0f}) box(x, 6, x + 2, 114, kBrown);

    const auto dot = [&](float east, float south, std::uint32_t c) {
        const float x = 2 * unit(east, east_scale) + 6, y = 2 * unit(south, south_scale) + 6;
        box(x, y, x + 4, y + 4, c);
    };
    dot(state.east, state.south, kWhite);
    for (const Marker& m : state.markers)
        if (m.flags & 2) dot(m.east, m.south, colour_of(m.colour));

    const float wide = std::floor(kViewEast * east_scale), tall = std::floor(kViewSouth * south_scale);
    const float x = std::min(unit(view.east - kViewEast / 2, east_scale), std::max(kUnits - 1 - wide, 0.0f));
    const float y = std::min(unit(view.south - kViewSouth / 2, south_scale), std::max(kUnits - 1 - tall, 0.0f));
    box(2 * x + 6, 2 * y + 6, 2 * (x + wide) + 6, 2 * (y + tall) + 6, kView);
}

}  // namespace

bool load_art(const MissionFile& common, Art& out) {
    const Resource* sheet = find_resource(common.resources, "Cbmp", 11);
    // The third font is the one the program uses at 640x480.
    const Resource* font = find_resource(common.resources, "Cfnt", 3);
    if (!sheet || !font) return false;
    out.sheet.width = out.sheet.height = kTextureSize;
    return load_page(*sheet, out.sheet.pixels) && parse_font(font->data, out.font);
}

void text(Overlay& out, const Art& art, const std::string& line, float x, float y, std::uint32_t color, float scale) {
    const float w = static_cast<float>(art.font.atlas.width), h = static_cast<float>(art.font.atlas.height);
    float at = x * scale;
    for (const char c : line) {
        const auto code = static_cast<unsigned char>(c);
        if (code >= 10 && code <= 31) {
            if (code - 10u < std::size(kFont)) color = kFont[code - 10];
            continue;
        }
        const Glyph& g = art.font.glyphs[code];
        const float left = at + g.left * scale, top = y + g.top * scale;
        if (g.width > 0)
            out.rect(left, top, left + g.width * scale, top + g.height * scale, color, kFontAtlas, g.x / w, g.y / h,
                     (g.x + g.width) / w, (g.y + g.height) / h);
        at += g.advance * scale;
    }
}

void draw(Overlay& out, const Art& art, const State& state, int width, int height) {
    const Frame f(width, height);
    if (state.flash > 0) {
        const std::uint32_t c = 0xFF000000u | static_cast<std::uint32_t>(std::min(state.flash, 255)) * 0x010101u;
        const float w = static_cast<float>(width), h = static_cast<float>(height);
        out.quad(0, {{0, 0, c, 0, 0}, {w, 0, c, 0, 0}, {w, h, c, 0, 0}, {0, h, c, 0, 0}}, true);
    }
    if (state.target) reticle(out, state, f);
    radar(out, art, state, f);
    armour(out, state.armour, state.ticks, f, false);
    if (state.score && state.score->opponent >= 0) armour(out, state.score->opponent, state.ticks, f, true);
    if (state.score) score(out, art, state, f);
    weapons(out, art, state, f);
    if (state.video) radio(out, state.video, f);
}

void draw_result(Overlay& out, const Art& art, const Result& result, int ticks, int width, int height) {
    // In the middle of the frame, the 640x480 picture scaled to fit.
    const float s = std::min(width / 640.0f, height / 480.0f);
    const float left = (width - 640 * s) / 2, above = (height - 480 * s) / 2;
    const auto panel = [&](float x, float y, float w, float h, std::uint32_t color) {
        out.rect(left + x * s, above + y * s, left + (x + w) * s, above + (y + h) * s, color);
    };
    // Centred on x.
    const auto put = [&](const std::string& line, float x, float y, int colour) {
        text(out, art, line, left / s + x - width_of(art, line) / 2, above + y * s, kFont[colour], s);
    };
    panel(20, 62, 600, 356, kShade);
    panel(20, 38, 300, 24, kRedShade);
    panel(320, 38, 300, 24, kBlueShade);
    panel(20, 418, 600, 24, kGreenShade);

    const ResultTexts& words = art.result;
    put(words[result.won ? 0 : 1], 170, 40, kInkWhite);
    put(words[result.won ? 1 : 0], 470, 40, kInkWhite);
    std::string level = words[2];
    if (level.size() > 2) {
        char number[8];
        std::snprintf(number, sizeof number, "%02d", result.level);
        level.replace(level.size() - 2, 2, number);
    }
    put(level, 320, 40, (ticks & 0x20) ? kInkWhite : kInkGreen);

    // Rows of the program's columns, in its 320x240 picture: a word in the middle, its two headers at the sides and
    // which value each side shows in the column left, middle and right of its half.
    struct Row {
        int y, word, value, column;  // column: 0 made or taken, 1 the middle one, 2 lost or broken
    };
    constexpr int kWords[][2] = {{42, 8},   {51, 9},   {60, 10},  {69, 11},  {92, 12},  {115, 14}, {129, 13},
                                 {138, 15}, {147, 16}, {161, 17}, {170, 18}, {179, 19}, {188, 20}, {197, 21}};
    constexpr int kHeads[][3] = {{33, 3, 4}, {83, 5, 4}, {106, 7, 6}};  // y, left word, right word
    constexpr Row kValues[] = {{42, 0, 1, 0},   {51, 0, 3, 0},   {60, 0, 5, 0},   {69, 0, 7, 0},   {92, 0, 9, 0},
                               {115, 0, 10, 0}, {42, 0, 0, 2},   {51, 0, 2, 2},   {60, 0, 4, 2},   {69, 0, 6, 2},
                               {92, 0, 8, 2},   {115, 0, 11, 2}, {129, 0, 12, 1}, {138, 0, 13, 1}, {147, 0, 14, 1},
                               {161, 0, 19, 1}, {170, 0, 15, 1}, {179, 0, 16, 1}, {188, 0, 17, 1}, {197, 0, 18, 1}};
    constexpr float kColumn[2][3] = {{80, 140, 200}, {560, 500, 440}};
    for (const auto& [y, word] : kWords) put(words[word], 320, 2.0f * y, kInkYellow);
    for (const auto& [y, made, lost] : kHeads)
        for (int side = 0; side < 2; ++side) {
            put(words[made], kColumn[side][0], 2.0f * y, kInkGreen);
            put(words[lost], kColumn[side][2], 2.0f * y, kInkGreen);
        }
    for (const Row& row : kValues)
        for (int side = 0; side < 2; ++side) {
            const int value = result.values[side][row.value];
            char number[16];
            if (row.value >= 15) {
                const int seconds = (value + 150) / 300;
                std::snprintf(number, sizeof number, "%02d:%02d", seconds / 60, seconds % 60);
            } else {
                std::snprintf(number, sizeof number, "%d", value);
            }
            put(number, kColumn[side][row.column], 2.0f * row.y, kInkWhite);
        }
    // The keys: to the next level after a win, the same one again after a loss.
    put(words[result.won ? 23 : 22], 320, 420, kInkWhite);
}

void draw_map(Overlay& out, const State& state, const MapView& view, int width, int height) {
    const Frame f(width, height);
    const float s = f.scale, scale = kMapScale * s;
    const auto screen_x = [&](float east) { return width / 2.0f + (east - view.east) * scale; };
    const auto screen_y = [&](float south) { return height / 2.0f + (south - view.south) * scale; };

    // Who is there: a triangle over the box of its model, `factor` its size.
    const auto arrow = [&](const Footprint& box, float heading, int byte, float factor) {
        const float cos = std::cos(heading), sin = std::sin(heading);
        const auto at = [&](float ahead, float right, std::uint32_t colour) {
            ahead *= box.half_length * factor;
            right *= box.half_width * factor;
            return OverlayVertex{screen_x(box.east + ahead * cos - right * sin),
                                 screen_y(box.south + ahead * sin + right * cos), colour, 0, 0};
        };
        const Shades c = map_shades(byte);
        out.triangle(0, at(1, 0, c.tip), at(-1, 1, c.back), at(-1, -1, c.back));
    };
    arrow(state.box, state.heading, kPlayerByte, 3);
    for (const Contact& c : state.contacts)
        if (c.byte & 31) arrow(c.box, c.heading, c.byte, 1);

    // Marks glow and grow again and again, adding twice their light to what lies under them, the triangles too.
    for (const Marker& m : state.markers) {
        if (!(m.flags & 2)) continue;
        const float x = screen_x(m.east), y = screen_y(m.south), radius = 2 * (state.ticks & 0xFF) / 4.0f * s;
        const std::uint32_t c = colour_of(m.colour);
        for (int i = 0; i < 2 * 32; ++i) {
            const float a = i * kPi / 16, b = (i + 1) * kPi / 16;
            out.triangle(0, {x, y, c, 0, 0}, {x + std::cos(a) * radius, y + std::sin(a) * radius, 0xFF000000, 0, 0},
                         {x + std::cos(b) * radius, y + std::sin(b) * radius, 0xFF000000, 0, 0}, true);
        }
    }

    overview(out, state, view, f);
}

}  // namespace hud
}  // namespace fcop

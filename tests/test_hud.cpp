#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/background.h"
#include "hud/hud.h"
#include "mission.h"
#include "platform/window.h"
#include "re/test.h"
#include "sim/combat.h"
#include "support.h"

using re::test::check;

namespace {

constexpr float kNorth = 3 * 3.14159265f / 2;  // the heading that shows north up: x is east, y south
constexpr int kRedDot = 9, kYellowTriangle = 0x25, kGreenDiamond = 0x43, kBlinkingDiamond = 0x59;

struct Corner {
    float x, y;
};

// Whether these corners stand one after the other in the overlay, all in this colour.
bool shows(const fcop::Overlay& out, std::uint32_t color, const std::vector<Corner>& corners) {
    return std::search(out.vertices.begin(), out.vertices.end(), corners.begin(), corners.end(),
                       [color](const fcop::OverlayVertex& v, const Corner& c) {
                           return v.color == color && std::abs(v.x - c.x) < 0.01f && std::abs(v.y - c.y) < 0.01f;
                       }) != out.vertices.end();
}

// The place of the first corner of this colour, the number of corners when there is none.
std::size_t first_of(const fcop::Overlay& out, std::uint32_t color) {
    const auto at = std::find_if(out.vertices.begin(), out.vertices.end(),
                                 [color](const fcop::OverlayVertex& v) { return v.color == color; });
    return static_cast<std::size_t>(at - out.vertices.begin());
}
bool has(const fcop::Overlay& out, std::uint32_t color) {
    return first_of(out, color) < out.vertices.size();
}

fcop::hud::Contact contact(float east, float south, int byte) {
    fcop::hud::Contact c;
    c.east = east;
    c.south = south;
    c.byte = byte;
    c.box = {east, south, 0.5f, 1};
    return c;
}

}  // namespace

// Shapes, places, reach and order of the radar as FCopLAPD.exe draws them (0x44a950, 0x43bfb0, 0x44a2b0), compared with
// pictures of the running original (docs/anzeige.md).
RE_TEST(radar_places_blips_and_marks_like_the_program) {
    fcop::hud::Art art;
    art.sheet.width = art.sheet.height = 256;
    const auto radar = [&](const std::vector<fcop::hud::Contact>& contacts, const std::vector<fcop::Marker>& markers,
                           int ticks) {
        fcop::hud::State state;
        state.east = state.south = 100;
        state.heading = kNorth;
        state.contacts = contacts;
        state.markers = markers;
        state.ticks = ticks;
        fcop::Overlay out;
        fcop::hud::draw(out, art, state, 640, 480);
        return out;
    };
    constexpr std::uint32_t kRed = 0xFF780000, kYellow = 0xFFF8F800, kGreen = 0xFF00F800, kWhite = 0xFFF8F8F8;

    const fcop::Overlay out =
        radar({contact(105, 96, kRedDot), contact(94, 103, kYellowTriangle), contact(100, 110, kGreenDiamond)}, {}, 0);
    check(shows(out, kRed, {{72, 46}, {78, 46}, {78, 52}}), "a dot is 6x6, one pixel lower than the other shapes");
    check(shows(out, kYellow, {{42, 65}, {50, 73}, {34, 73}}), "a triangle is 16x8");
    check(shows(out, kGreen, {{60, 84}, {66, 90}, {60, 96}}), "a diamond is 12x12");
    check(shows(out, kWhite, {{60, 56}, {68, 64}, {52, 64}}), "the player in the middle");
    check(first_of(out, kWhite) < first_of(out, kRed), "the others lie on top of the player");

    // The reach is a circle, as the program estimates distances: 18.67 cells also across.
    check(has(radar({contact(113.1f, 113.1f, kRedDot)}, {}, 0), kRed), "18.5 cells away across");
    check(!has(radar({contact(113.3f, 113.3f, kRedDot)}, {}, 0), kRed), "18.8 cells away across");
    check(has(radar({contact(104, 82.5f, kRedDot)}, {}, 0), kRed), "18 cells away, 4 aside");
    check(!has(radar({contact(100, 81, kRedDot)}, {}, 0), kRed), "19 cells away");
    check(radar({contact(102, 100, 0x20)}, {}, 0).vertices.size() == radar({}, {}, 0).vertices.size(),
          "colour 0 is not shown");

    const auto mark = [](float east, float south, int flags) {
        return std::vector<fcop::Marker>{{east, south, kBlinkingDiamond, flags}};
    };
    constexpr int kArrow = 1, kMap = 2, kBlip = 4;
    check(has(radar({}, mark(105, 100, kBlip), 0x80), kGreen), "colours from 23 on show in one half of the time");
    check(!has(radar({}, mark(105, 100, kBlip), 0x100), kGreen), "and not in the other");
    check(shows(radar({}, mark(140, 100, kArrow), 0x100), kGreen, {{108, 54}, {120, 60}, {108, 66}}),
          "an arrow at the rim, to the east");
    check(!has(radar({}, mark(140, 100, kArrow), 0x200), kGreen), "the arrow blinks");
    check(!has(radar({}, mark(100.5f, 100, kArrow), 0x100), kGreen), "no arrow for a mark within a cell");
    check(!has(radar({}, mark(105, 100, kMap), 0x180), kGreen), "a mark of the map only");
}

// The map screen as the program draws it (0x4516e0, 0x452770, 0x451a20, 0x44a5b0), on an area from 64 to 144.
RE_TEST(map_screen_shows_actors_and_marks) {
    fcop::hud::State state;
    state.east = state.south = 100;
    state.box = {100, 100, 0.25f, 0.3f};
    state.contacts = {contact(102, 99, kRedDot), contact(98, 104, kYellowTriangle), contact(105, 105, 0)};
    state.markers = {{90.6f, 100, kBlinkingDiamond, 2}, {110, 110, 3, 5}};
    state.ticks = 0x40;
    fcop::Overlay out;
    fcop::hud::draw_map(out, state, {100, 100, 64, 144, 144}, 640, 480);

    // All look east. The tip comes first, in the single colour, or black where the double one runs over.
    const auto triangle = [&](Corner tip, std::uint32_t tip_color, Corner back, Corner other, std::uint32_t color) {
        for (std::size_t i = 0; i + 2 < out.vertices.size(); i += 3) {
            const fcop::OverlayVertex* v = &out.vertices[i];
            const auto at = [](const fcop::OverlayVertex& a, const Corner& b) {
                return std::abs(a.x - b.x) < 0.01f && std::abs(a.y - b.y) < 0.01f;
            };
            if (at(v[0], tip) && at(v[1], back) && at(v[2], other))
                return v[0].color == tip_color && v[1].color == color && v[2].color == color;
        }
        return false;
    };
    check(triangle({380, 220}, 0xFF780000, {340, 230}, {340, 210}, 0xFFF00000), "an enemy, over the box of its model");
    check(triangle({300, 320}, 0xFF000000, {260, 330}, {260, 310}, 0xFFFFFF00), "a station");
    check(triangle({338, 240}, 0xFF000000, {302, 255}, {302, 225}, 0xFFFFFFFF), "the player, three times its box");

    // The mark: 32 slices of half a pixel a tick, twice, over the triangles; the other one is not for the map.
    const auto glow = std::find_if(out.runs.begin(), out.runs.end(), [](const auto& run) { return run.add; });
    if (glow == out.runs.end()) return check(false, "a mark glows");
    check(glow->count == 2 * 32 * 3 && glow->first == 3 * 3, "one glow, after the three triangles");
    const fcop::OverlayVertex &middle = out.vertices[glow->first], &rim = out.vertices[glow->first + 1];
    check(middle.color == 0xFF00F800 && std::abs(middle.x - 132) < 0.01f && std::abs(middle.y - 240) < 0.01f &&
              rim.color == 0xFF000000 && std::abs(rim.x - 164) < 0.01f,
          "it glows from its place to a radius of 32");

    // The overview counts in 54 units of two pixels, rounded; the view lies over the dots.
    check(shows(out, 0xFFFFFFFF, {{54, 54}, {58, 54}, {58, 58}}), "the player's dot");
    check(shows(out, 0xFF00F800, {{42, 54}, {46, 54}, {46, 58}}), "the dot of the mark");
    const std::size_t view = first_of(out, 0x80F8F8F8);
    check(view + 6 == out.vertices.size() && shows(out, 0x80F8F8F8, {{34, 38}, {76, 38}, {76, 70}}),
          "the view, on top of all");
}

// Mission 2 (M3A) at its start, against the actor list of the running original (tools/oracle, radar_zuma.txt): who has
// the flag 0x10 or 0x20 in the file is on neither radar nor map, a turret is there by its gun, stations are there too.
RE_TEST_DATA(the_radar_leaves_out_hidden_actors) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    Level level;
    if (!load_level(game, L"M3A", level).empty()) return check(false, "mission 2 loads");
    const std::vector<fcop::Actor> actors = level.scene.actors;
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    Mission mission(window, std::move(level), false, [](const std::string&) {});
    mission.hold(0, 1);
    const std::vector<fcop::hud::Contact> shown = mission.hud_state().contacts;
    const auto at = [&](float east, float south) {
        return std::find_if(shown.begin(), shown.end(), [&](const fcop::hud::Contact& c) {
            return std::abs(c.east - east) < 0.1f && std::abs(c.south - south) < 0.1f;
        });
    };
    int hidden = 0, stations = 0;
    for (const fcop::Actor& a : actors) {
        const std::string name = "actor " + std::to_string(a.number);
        if (a.kind == 32 && !a.disabled) {  // a disabled one comes only when a script calls it
            ++stations;
            const auto station = at(a.east, a.south);
            check(station != shown.end() && station->byte == 0x25 && station->box.half_length > 0.2f, name + " shows");
        } else if (a.kind == 8 && (a.u8(10) & 31) && (fcop::vitals(a).flags & (fcop::kUnlisted | fcop::kUnseen))) {
            ++hidden;
            check(at(a.east, a.south) == shown.end(), name + " is hidden");
        }
    }
    check(hidden == 11 && stations == 15,
          std::to_string(hidden) + " hidden turrets, " + std::to_string(stations) + " stations");
    // The player begins as a hover: a triangle of 79x37 pixels in the original's picture, three times its box.
    const fcop::hud::Footprint box = mission.hud_state().box;
    check(std::abs(box.half_length * 6 * fcop::hud::kMapScale - 79) < 2 &&
              std::abs(box.half_width * 6 * fcop::hud::kMapScale - 37) < 2,
          "the hover, " + std::to_string(box.half_length) + " by " + std::to_string(box.half_width));
    // Turret 363 on the wall: the small box of its gun, not that of its base.
    const auto turret = at(130.39f, 78.67f);
    check(turret != shown.end() && turret->byte == kRedDot && turret->box.half_length < 0.3f, "the gun of turret 363");
}

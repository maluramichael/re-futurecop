#pragma once
#include <array>
#include <string>
#include <vector>

#include "data/actors.h"
#include "data/font.h"
#include "data/mission_file.h"
#include "data/speech.h"
#include "data/terrain.h"
#include "gfx/overlay.h"

// The displays of a mission: armour, ammunition, the radar, the reticle and the map screen. Positions, colours and
// texels are read from the original program (docs/spielablauf.md 1.9), given here for a picture of 640x480 and
// scaled to the frame. What sits at the left edge stays there, what sits at the bottom too.
namespace fcop {
namespace hud {

// Overlay texture ids. The reticle and the radar dot are on the mission's ninth and tenth page.
constexpr int kReticlePage = 9, kBlipPage = 10, kSheet = kOverlayImages, kFontAtlas = kOverlayImages + 1;

struct Art {
    Font font;
    Image sheet;  // the one Cbmp of GlblData: badge, weapon icons, radar disc
    std::vector<Image> images() const { return {sheet, font.atlas}; }  // in the order of the ids
};
// false when the common file holds no sheet or no font.
bool load_art(const MissionFile& common, Art& out);

struct Slot {
    int ammo = 0, power = 0;  // power: boosted shots left
};

// An actor as radar and map show it. Cells, east and south.
struct Contact {
    float east = 0, south = 0;
    int byte = 0;                           // colour and shape, radar_byte()
    float heading = 0;                      // 0 east, a quarter turn south
    float half_width = 0, half_length = 0;  // of its model, cells
    bool on_map = false;                    // only what has hit points shows there
};

struct State {
    int ticks = 0;  // of 1/300 s, everything blinks by it
    float armour = 1;
    std::array<Slot, 3> weapons;
    float east = 0, south = 0, heading = 0;  // of the player
    std::vector<Contact> contacts;           // without the player
    std::vector<Marker> markers;
    // The reticle on the target and the line to it from the gun, in pixels of the frame.
    bool target = false, line = false;
    float target_x = 0, target_y = 0, gun_x = 0, gun_y = 0;
    // The picture of the radio message on show, kVideoWidth x kVideoHeight, or nullptr.
    const std::uint32_t* video = nullptr;
};

void draw(Overlay& out, const Art& art, const State& state, int width, int height);

// The map screen lies over a top-down view of the ground with kMapScale pixels a cell (at 640x480) around the
// centre. low and high are the corners of the area that can be entered.
constexpr float kMapScale = 20;
struct MapView {
    float east = 0, south = 0;  // centre
    float low = 0, high_east = 0, high_south = 0;
};
void draw_map(Overlay& out, const State& state, const MapView& view, int width, int height);

// A line of text from x of the 640x480 picture, its top at y pixels of the frame.
void text(Overlay& out, const Art& art, const std::string& line, float x, float y, std::uint32_t color, float scale);

}  // namespace hud
}  // namespace fcop

#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "data/actors.h"
#include "data/font.h"
#include "data/mission_file.h"
#include "data/program_text.h"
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
    Image sheet;         // the one Cbmp of GlblData: badge, weapon icons, radar disc
    ResultTexts result;  // of the program, empty when it could not be read
    std::vector<Image> images() const { return {sheet, font.atlas}; }  // in the order of the ids
};
// false when the common file holds no sheet or no font.
bool load_art(const MissionFile& common, Art& out);

struct Slot {
    int ammo = 0, power = 0;  // power: boosted shots left
};

// The box of a model seen from above: its middle and its half sizes, cells.
struct Footprint {
    float east = 0, south = 0, half_width = 0, half_length = 0;
};

// An actor as radar and map show it. Cells, east and south.
struct Contact {
    float east = 0, south = 0;
    int byte = 0;       // colour and shape, radar_byte()
    float heading = 0;  // 0 east, a quarter turn south
    Footprint box;      // the triangle on the map
};

// The score of a match of Precinct Assault, red (the player) first.
struct Score {
    int points[2] = {}, tanks[2] = {}, jets[2] = {};
    int level = 1;               // of the opponent, 1 to 10
    bool outposts_free = false;  // then 30 points and more blink
    float opponent = -1;         // its armour, negative while it is away
};

// The result screen of a match: what the program counts, in the order it numbers it. 0 to 7 tanks, jet choppers,
// dreadnoughts and flying fortresses lost and made, 8 and 9 turrets broken and taken, 10 and 11 walkers killed and
// lost, then outposts, points, points scored, and in ticks of 1/300 s first death, first outpost, time as walker and
// as hover, and the two together.
constexpr int kResultValues = 20;
struct Result {
    bool won = false;
    int level = 1;  // as it was played
    int values[2][kResultValues] = {};
};

struct State {
    int ticks = 0;  // of 1/300 s, everything blinks by it
    float armour = 1;
    std::array<Slot, 3> weapons;
    float east = 0, south = 0, heading = 0;  // of the player
    Footprint box;                           // of the player, which grows with the hover
    std::vector<Contact> contacts;           // without the player, the later ones lie on top
    std::vector<Marker> markers;
    // The reticle on the target and the line to it from the gun, in pixels of the frame.
    bool target = false, line = false;
    float target_x = 0, target_y = 0, gun_x = 0, gun_y = 0;
    // The picture of the radio message on show, kVideoWidth x kVideoHeight, or nullptr.
    const std::uint32_t* video = nullptr;
    std::optional<Score> score;  // Precinct Assault only
    int flash = 0;               // of a teleporter: white added under the displays, 255 and more full
};

void draw(Overlay& out, const Art& art, const State& state, int width, int height);
void draw_result(Overlay& out, const Art& art, const Result& result, int ticks, int width, int height);

// The map screen lies over a top-down view of the ground with kMapScale pixels a cell (at 640x480) around the
// centre. low and high are the corners of the area that can be entered.
constexpr float kMapScale = 20;
struct MapView {
    float east = 0, south = 0;  // centre
    float low = 0, high_east = 0, high_south = 0;
};
void draw_map(Overlay& out, const State& state, const MapView& view, int width, int height);

// A line of text from x of the 640x480 picture, its top at y pixels of the frame. Bytes 10 to 31 switch to the
// font colour that many above 10.
void text(Overlay& out, const Art& art, const std::string& line, float x, float y, std::uint32_t color, float scale);

}  // namespace hud
}  // namespace fcop

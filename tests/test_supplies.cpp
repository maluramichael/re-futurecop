#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>

#include "data/mission_file.h"
#include "hud/hud.h"
#include "re/test.h"
#include "sim/supplies.h"
#include "support.h"

using re::test::check;

namespace {

// The effect bits as the program reads them (field 24 of a station, field 32 of an item).
constexpr unsigned kGunAmmo = 0x1, kHeavyAmmo = 0x2, kSpecialAmmo = 0x4, kGunBoost = 0x10, kHeavyBoost = 0x20,
                   kSpecialBoost = 0x40, kArmourUp = 0x20000, kEverything = 0x20077;

// Normal and boosted block of the three start weapons as the map files hold them: type, flags, ammunition at most,
// shots until reload, reload, delay, damage, radius, speed, acceleration, range. start_weapon_boosts checks the
// values the boost depends on against the files.
struct Block {
    int type, flags, ammo, burst, reload, delay, damage, radius, speed, accel, range;
};
constexpr Block kMiniGun[2] = {{10, 0, 6000, 1, 0, 0, 1, 0, 8192, 0, 6144},
                               {10, 0, 600, 1, 0, 0, 2, 512, 8192, 0, 6144}};
constexpr Block kHellfire[2] = {{3, 1, 145, 1, 8, 0, 25, 0, 8192, 122, 8192},
                                {18, 1, 15, 1, 12, 0, 25, 0, 8192, 204, 8192}};
constexpr Block kMortar[2] = {{4, 1, 25, 1, 32, 32, 200, 1638, 4096, 0, 3072},
                              {20, 1, 10, 1, 16, 16, 100, 2048, 4096, 0, 3072}};

void put16(std::vector<std::uint8_t>& f, std::size_t at, int v) {
    f[at] = static_cast<std::uint8_t>(v);
    f[at + 1] = static_cast<std::uint8_t>(v >> 8);
}

void put32(std::vector<std::uint8_t>& f, std::size_t at, unsigned v) {
    put16(f, at, static_cast<int>(v));
    put16(f, at + 2, static_cast<int>(v >> 16));
}

fcop::Actor weapon(std::uint32_t number, int id, const Block (&blocks)[2]) {
    fcop::Actor a;
    a.number = number;
    a.kind = 99;
    a.fields.assign(68, 0);
    put16(a.fields, 0, id);
    for (std::size_t n = 0; n < 2; ++n) {
        const Block& b = blocks[n];
        const std::size_t at = 4 + 32 * n;
        a.fields[at] = static_cast<std::uint8_t>(b.type);
        a.fields[at + 1] = static_cast<std::uint8_t>(b.flags);
        put16(a.fields, at + 2, n ? 0 : b.ammo);  // nobody starts boosted
        put16(a.fields, at + 4, b.ammo);
        a.fields[at + 6] = static_cast<std::uint8_t>(b.burst);
        put16(a.fields, at + 8, b.reload);
        put16(a.fields, at + 10, b.delay);
        put16(a.fields, at + 12, b.damage);
        put16(a.fields, at + 14, b.radius);
        put16(a.fields, at + 18, b.speed);
        put16(a.fields, at + 20, b.accel);
        put16(a.fields, at + 22, b.range);
    }
    return a;
}

// A station as the files have it: opening radius 819 (3.6 cells), fill up (amount -1).
fcop::Actor station(unsigned effects, int respawn_seconds) {
    fcop::Actor a;
    a.number = 10;
    a.kind = 32;
    a.fields.assign(36, 0);
    put16(a.fields, 22, 819);
    put32(a.fields, 24, effects);
    put16(a.fields, 30, respawn_seconds);
    put16(a.fields, 32, -1);
    return a;
}

// An item of Precinct Assault: box of 819 x 819 x 2048, instant and gone after use.
fcop::Actor item(unsigned effects) {
    fcop::Actor a;
    a.number = 10;
    a.kind = 16;
    a.spawner = true;
    a.spawn_every = 15000;
    a.fields.assign(40, 0);
    put16(a.fields, 22, 819);
    put16(a.fields, 24, 819);
    put16(a.fields, 26, 2048);
    put32(a.fields, 32, effects | 0x3000000);
    put16(a.fields, 38, 1228);
    return a;
}

// 32x32 flat cells, the player of M2C with the start weapons and one supply thing.
struct Ground {
    fcop::Terrain terrain;
    fcop::Scene scene;

    Ground(const fcop::Actor& supply, float east) {
        terrain.width = terrain.depth = 32;
        fcop::GroundFace f;
        f.corners = 4;
        f.v[0] = {0, 0, -32};
        f.v[1] = {32, 0, -32};
        f.v[2] = {32, 0, 0};
        f.v[3] = {0, 0, 0};
        terrain.ground.push_back(f);
        // A box of one cell with the four tracks of a station: rest, opening, open, closing; 30 ticks a frame as
        // in the station model Cobj 127.
        fcop::Model box;
        box.bounds.push_back({{0, 0.5f, 0}, 1, {0.5f, 0.5f, 0.5f}, 0.75f});
        box.shapes.push_back({});
        for (int i = 0; i < 8; ++i)
            box.shapes[0].push_back({(i & 1) ? 0.5f : -0.5f, (i & 2) ? 1.0f : 0.0f, (i & 4) ? 0.5f : -0.5f});
        for (const auto& [from, to] : {std::pair{0, 0}, {0, 19}, {19, 19}, {19, 0}}) {
            fcop::Track t;
            t.from = static_cast<std::uint16_t>(from);
            t.to = static_cast<std::uint16_t>(to);
            t.frame_time = 30;
            box.tracks.push_back(t);
        }
        scene.models.emplace(1, box);
        fcop::Actor player;
        player.number = 1;
        player.kind = 1;
        player.fields.assign(12, 0);
        put16(player.fields, 4, 5000);
        player.fields[8] = 31;
        scene.actors = {player, weapon(2, 0, kMiniGun), weapon(3, 16, kHellfire), weapon(4, 32, kMortar), supply};
        scene.instances.push_back({1, 10, fcop::stand({east, 0, -16}, 0)});
    }
};

// The player at (4, -16) looking east.
struct Game {
    Ground ground;
    fcop::World world;
    fcop::Combat combat;
    fcop::Supplies supplies;
    fcop::Player player;

    Game(const fcop::Actor& supply, float east)
        : ground(supply, east), world(ground.terrain, ground.scene), combat(ground.scene), supplies(ground.scene) {
        player.place(4, -16, 0, world);
    }
    void hold(unsigned buttons, int steps) {
        for (int i = 0; i < steps; ++i) {
            supplies.step(ground.scene, buttons, player, combat);
            combat.step(buttons, player, world);
        }
    }
    fcop::Station::State state() const { return supplies.stations().at(0).state; }
    int ammo(int slot) const { return combat.weapon(slot).ammo; }
    int power(int slot) const { return combat.weapon(slot).power; }
    // Lets the station open, then presses the action key.
    void serve() {
        hold(0, 80);
        hold(fcop::kAction, 1);
        hold(0, 1);
    }
    // Some rounds of each of the three weapons.
    void spend() {
        hold(fcop::kGun | fcop::kHeavy | fcop::kSpecial, 40);
        hold(0, 200);
    }
};

}  // namespace

// Times: opening and closing are 20 frames of 30 ticks (model Cobj 127), in use 400 ticks (program), respawn in
// seconds of 300 ticks (field 30). Distances: opens within (field 22 + 1024) / 512 cells plus the walker's radius of
// 4528/8192, serves within the model's radius plus the walker's (program).
RE_TEST(station_opens_serves_and_closes) {
    using S = fcop::Station::State;
    Game g(station(kArmourUp, 120), 7);  // 3 cells away
    check(g.supplies.stations().size() == 1 && g.ground.scene.instances.empty(), "the station draws itself");
    g.player.health = 0.4f;
    g.hold(0, 1);
    check(g.state() == S::Opening, "opens on its own within 3.6 cells and the walker's radius");
    g.hold(0, 74);
    check(g.state() == S::Opening, "still opening after 592 ticks");
    g.hold(0, 1);
    check(g.state() == S::Open, "open after 600 ticks");
    g.hold(fcop::kAction, 1);
    check(g.state() == S::Open && g.player.health == 0.4f, "too far to be served");
    g.hold(0, 1);
    g.player.x = 6;
    g.hold(fcop::kAction, 1);
    check(g.state() == S::Serving && g.supplies.serving() && g.player.health == 1, "served at the key");
    g.hold(0, 49);
    check(g.state() == S::Serving, "holds the walker for 400 ticks");
    g.hold(0, 1);
    check(g.state() == S::Closing && !g.supplies.serving(), "closes");
    g.hold(0, 75);
    check(g.state() == S::Spent, "spent");
    g.player.health = 0.4f;
    g.hold(fcop::kAction, 1);
    check(g.player.health == 0.4f, "a spent station gives nothing");
    g.hold(0, 120 * 300 / fcop::kStepTicks);
    check(g.state() != S::Spent, "back after 120 seconds");

    Game once(station(kArmourUp, -1), 5);
    once.serve();
    once.hold(0, 20000);
    check(once.state() == S::Spent, "a negative time means never again");
}

RE_TEST(station_far_away_stays_closed) {
    Game g(station(kArmourUp, -1), 9);  // 5 cells, more than 3.6 and the walker's radius
    g.hold(0, 10);
    check(g.state() == fcop::Station::State::Closed, "closed");
}

RE_TEST(station_reach_on_level_ground) {
    using S = fcop::Station::State;
    Game g(station(kArmourUp, -1), 8);
    g.player.legs.centre = {0, 0.5f, 0};
    g.player.z = -15;
    g.hold(0, 1);
    check(g.state() == S::Closed, "octagonal distance 4.234 exceeds opening reach, even though the straight line fits");
    g.player.z = -16;
    g.hold(0, 80);
    check(g.state() == S::Open, "opens at four cells");
    g.player.x = 6.5f;
    g.player.radius = 0.5f;
    g.hold(fcop::kAction, 1);
    check(g.state() == S::Open, "touching at exactly the sum of the radii does not count");
    g.player.radius = 0.625f;
    g.serve();
    check(g.state() == S::Serving, "a larger player frame reaches the same station");
}

RE_TEST(station_reach_from_above) {
    using S = fcop::Station::State;
    Game g(station(kArmourUp, -1), 4);
    g.player.legs.centre = {0, 0.25f, 0};
    g.player.y = 4.5f;
    g.hold(0, 1);
    check(g.state() == S::Closed, "centres 4.25 cells apart");
    g.player.y = 4.25f;
    g.hold(0, 80);
    check(g.state() == S::Open, "centres four cells apart despite the higher feet");
    g.player.y = 1.75f;
    g.player.x = 4.5f;
    g.hold(fcop::kAction, 1);
    check(g.state() == S::Open, "half a cell sideways puts the player out of reach");
    g.player.x = 4;
    g.serve();
    check(g.state() == S::Serving, "centres 1.5 cells apart directly above");
}

// Refills fill the slot they name to the normal maximum, a quarter more at the normal difficulty (program): 6000,
// 145 and 25 in the files make 7500, 181 and 31.
RE_TEST(ammunition_refills_one_slot) {
    const unsigned bits[] = {kGunAmmo, kHeavyAmmo, kSpecialAmmo};
    const int full[] = {7500, 181, 31};
    for (int slot = 0; slot < 3; ++slot) {
        Game g(station(bits[slot], -1), 5);
        g.spend();
        for (int i = 0; i < 3; ++i) check(g.ammo(i) < full[i], "shots spent");
        g.serve();
        for (int i = 0; i < 3; ++i)
            check(i == slot ? g.ammo(i) == full[i] : g.ammo(i) < full[i], "slot " + std::to_string(i) +
                                                                              " after refill " + std::to_string(slot) +
                                                                              ": " + std::to_string(g.ammo(i)));
    }
}

// The boosts count shots, not time: "ammunition at most" of the boosted block, 600, 15 and 10, a quarter more. The
// shots use the boosted block and leave the normal ammunition alone; the same boost again fills up and does not add.
RE_TEST(boosts_count_shots) {
    const unsigned bits[] = {kGunBoost, kHeavyBoost, kSpecialBoost};
    const fcop::Button keys[] = {fcop::kGun, fcop::kHeavy, fcop::kSpecial};
    const int shots[] = {750, 18, 12};
    const int full[] = {7500, 181, 31};
    for (int slot = 0; slot < 3; ++slot) {
        const std::string name = "slot " + std::to_string(slot);
        Game g(station(bits[slot], 1), 5);
        g.serve();
        check(g.power(slot) == shots[slot], name + " boosted: " + std::to_string(g.power(slot)));
        check(g.combat.weapon(slot).used().damage == (slot == 0 ? 2 : slot == 1 ? 25 : 100), name + " boosted block");
        g.hold(keys[slot], 1);
        check(g.power(slot) == shots[slot] - 1 && g.ammo(slot) == full[slot], name + " fires a boosted shot");
        g.hold(0, 500);
        g.serve();
        check(g.power(slot) == shots[slot], name + " filled up again, not doubled");
        g.hold(keys[slot], 30000);
        check(g.power(slot) == 0 && g.ammo(slot) < full[slot], name + " over, the normal ammunition is used again");
        check(g.combat.weapon(slot).used().damage == (slot == 0 ? 1 : slot == 1 ? 25 : 200), name + " normal block");
    }
}

// Precinct Assault: walking into the box of an item takes it, a new one comes after tSAC's 15000 ticks.
RE_TEST(items_are_taken_by_walking_in) {
    Game g(item(kArmourUp | kHeavyAmmo), 9);
    g.player.health = 0.4f;
    g.spend();
    check(g.player.health == 0.4f && g.ammo(1) < 181, "5 cells away, the box reaches 4");
    g.player.x = 6;
    g.hold(0, 1);
    check(g.player.health == 1 && g.ammo(1) == 181 && g.ammo(0) < 7500, "armour and rockets at once");
    g.player.health = 0.4f;
    g.hold(0, 15000 / fcop::kStepTicks - 2);
    check(g.player.health == 0.4f, "nothing lies there meanwhile");
    g.hold(0, 4);
    check(g.player.health == 1, "back after 50 seconds");
}

// The boosted values of the start weapons and every station of the campaign, straight from the files.
RE_TEST_DATA(supplies_of_every_map) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    const fcop::ActorList m2c = fcop::load_actors(fcop::load_mission(root + L"M2C"));
    int found = 0;
    for (const fcop::Actor& a : m2c.actors) {
        fcop::PlayerWeapon w;
        if (!fcop::player_weapon(a, w) || (w.id != 0 && w.id != 16 && w.id != 32)) continue;
        ++found;
        const Block* blocks = w.id == 0 ? kMiniGun : w.id == 16 ? kHellfire : kMortar;
        const fcop::WeaponStats* stats[] = {&w.normal, &w.powered};
        for (int n = 0; n < 2; ++n)
            check(stats[n]->type == blocks[n].type && stats[n]->max_ammo == blocks[n].ammo &&
                      stats[n]->damage == blocks[n].damage,
                  "block " + std::to_string(n) + " of weapon " + std::to_string(w.id));
    }
    check(found == 3, "three start weapons");

    std::map<unsigned, int> mission1;
    for (const wchar_t* name : {L"LAX1", L"LAX2", L"M1A1", L"M2C", L"M3A", L"M3B", L"M4A1", L"OV", L"Un"}) {
        const std::string map = fcop::test::utf8(name);
        int stations = 0;
        for (const fcop::Actor& a : fcop::load_actors(fcop::load_mission(root + name)).actors) {
            check(a.kind != 16, map + ": items only in Precinct Assault");
            fcop::StationDef def;
            if (!fcop::station_def(a, def)) continue;
            ++stations;
            if (std::wstring(name) == L"M2C") ++mission1[def.effects];
            check((def.effects & ~kEverything) == 0 && def.amount == -1,
                  map + " station " + std::to_string(a.number) + ": effects " + std::to_string(def.effects) +
                      " amount " + std::to_string(def.amount));
            check(def.respawn == -1 || def.respawn >= 120 * 300, map + ": no station is back within two minutes");
        }
        check(stations > 0, map + " has stations");
    }
    check(mission1 == std::map<unsigned, int>{{kArmourUp, 5},
                                              {kHeavyAmmo, 3},
                                              {kSpecialAmmo, 3},
                                              {kGunBoost, 1},
                                              {kHeavyBoost, 2},
                                              {kSpecialBoost, 1}},
          "the 15 stations of mission 1");

    int items = 0;
    for (const wchar_t* name : {L"ConFt", L"HK", L"JOKE", L"Mp", L"OVMP", L"Slim"})
        for (const fcop::Actor& a : fcop::load_actors(fcop::load_mission(root + name)).actors) {
            check(a.kind != 32, fcop::test::utf8(name) + ": no stations");
            fcop::ItemDef def;
            if (!fcop::item_def(a, def)) continue;
            ++items;
            check((def.effects & 0x3000000) == 0x3000000 && a.spawner && a.spawn_every > 0,
                  "an item of " + fcop::test::utf8(name) + " is instant, taken once and made again");
        }
    check(items == 58, "58 items: " + std::to_string(items));
}

// The north stroke of the radar is there only where the original draws it: not while the player looks along an axis,
// and close to one it comes and goes with the pixels its ends fall on (docs/anzeige.md, seen on the running original).
RE_TEST(radar_north_stroke_as_the_original_draws_it) {
    fcop::hud::Art art;
    art.sheet.width = art.sheet.height = 256;
    const auto shows = [&](int heading, int width, int height) {
        fcop::hud::State state;
        state.heading = static_cast<float>(heading) * 6.28318531f / 4096;
        fcop::Overlay out;
        fcop::hud::draw(out, art, state, width, height);
        // The player's triangle has the same white: three corners, the stroke has six.
        const auto white = std::count_if(out.vertices.begin(), out.vertices.end(),
                                         [](const fcop::OverlayVertex& v) { return v.color == 0xFFF8F8F8; });
        check(white == 3 || white == 9, "white corners: " + std::to_string(white));
        return white == 9;
    };
    for (const auto& [width, height] : {std::pair{640, 480}, std::pair{1920, 1080}}) {
        for (const int heading : {0, 1024, 2048, 3068, 3072, 3088})
            check(!shows(heading, width, height), "no stroke at heading " + std::to_string(heading));
        for (const int heading : {512, 1994, 2560, 2596, 2952, 3060, 3084, 3096, 3584})
            check(shows(heading, width, height), "a stroke at heading " + std::to_string(heading));
    }
}

// What the displays need from the files: sheet and font of GlblData, the stations' radar byte and the one mark of
// mission 1 (a yellow triangle is colour 5 in shape 1; the mark is a green diamond on rim, map and radar).
RE_TEST_DATA(displays_read_from_the_files) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD\\missions\\";
    fcop::hud::Art art;
    check(fcop::hud::load_art(fcop::load_mission(root + L"GlblData"), art), "sheet and font");
    for (const char c : std::string("0123456789")) {
        const fcop::Glyph& g = art.font.glyphs[static_cast<unsigned char>(c)];
        check(g.width > 0 && g.height > 0 && g.advance > 0, std::string("digit ") + c);
    }
    int marks = 0;
    for (const fcop::Actor& a : fcop::load_actors(fcop::load_mission(root + L"M2C")).actors) {
        if (a.kind == 32) check(fcop::radar_byte(a) == 0x25, "a station is a yellow triangle");
        const std::vector<fcop::Marker> list = fcop::markers(a);
        for (const fcop::Marker& m : list) {
            ++marks;
            check(a.number == 631 && m.flags == 7 && m.colour == 0x59 && m.east == 0x741 / 16.0f && m.south == 128,
                  "the mark of mission 1");
        }
    }
    check(marks == 1, "one mark: " + std::to_string(marks));
}

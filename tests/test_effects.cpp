#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "data/effects.h"
#include "data/mission_file.h"
#include "data/scene.h"
#include "data/terrain.h"
#include "platform/sound.h"
#include "re/test.h"
#include "sim/effects.h"
#include "support.h"

using re::test::check;

namespace {

void put16(std::vector<std::uint8_t>& f, std::size_t at, int v) {
    f[at] = static_cast<std::uint8_t>(v);
    f[at + 1] = static_cast<std::uint8_t>(v >> 8);
}

// A definition as an actor holds it; offsets as the program counts them, 20 before the class's fields.
fcop::EffectDef def(int kind, const std::vector<std::pair<int, int>>& bytes) {
    fcop::Actor a;
    a.kind = static_cast<std::uint8_t>(kind);
    a.fields.assign(80, 0);
    for (const auto& [at, value] : bytes) a.fields[at - 20] = static_cast<std::uint8_t>(value);
    int id = 0;
    fcop::EffectDef d;
    check(fcop::effect_def(a, id, d), "class " + std::to_string(kind) + " is a definition");
    return d;
}

// A sound table with one group and these entries of {wave, most, bank, code}.
std::vector<std::uint8_t> table(const std::vector<std::vector<int>>& entries) {
    std::vector<std::uint8_t> t(10 + entries.size() * 12, 0);
    put16(t, 0, 4);
    put16(t, 2, 1);
    put16(t, 6, static_cast<int>(entries.size()));
    put16(t, 8, 10);
    for (std::size_t n = 0; n < entries.size(); ++n) {
        const std::size_t at = 10 + n * 12;
        put16(t, at + 2, entries[n][0]);
        t[at + 5] = static_cast<std::uint8_t>(entries[n][1]);
        t[at + 7] = static_cast<std::uint8_t>(entries[n][2]);
        t[at + 8] = static_cast<std::uint8_t>(entries[n][3]);
    }
    return t;
}

struct Loaded {
    fcop::EffectData data;
    std::vector<fcop::Actor> actors;
};

Loaded load(const std::string& game_dir, const wchar_t* map = L"M2C") {
    const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
    const fcop::MissionFile global = fcop::load_mission(missions + L"GlblData");
    const fcop::MissionFile mission = fcop::load_mission(missions + map);
    Loaded out{fcop::load_effects(global, mission), fcop::load_actors(mission).actors};
    check(global.error.empty() && mission.error.empty() && out.data.error.empty(), "loaded: " + out.data.error);
    return out;
}

// Effect 97 of the world is the soldiers' blood, effect 21 of the weapons the sparks of a mini-gun hit. Offsets as in
// docs/formate.md, the values are the files'.
RE_TEST_DATA(showers_fly_and_fade_as_their_definition_says) {
    const Loaded m = load(game_dir, L"M1A1");
    const fcop::EffectDef &blood = m.data.defs[0].at(97), &sparks = m.data.defs[1].at(21);
    check(blood.kind == 94 && blood.count == 80 && blood.dots == -2 && blood.shape == 0 && !blood.glows, "blood");
    check(blood.speed == 204 / 512.0f && blood.rise == 818 / 512.0f && blood.angle[0] == 0 && blood.angle[1] == 1024,
          "leaves between straight up and level");
    check(blood.lift == -4 && blood.drag == 0 && blood.fade == 3 && blood.life == 45869 / 65536.0f, "falls and fades");
    check(blood.from == 0x640000 && blood.to == 0, "dark red to black");
    check(sparks.kind == 94 && sparks.count == 3 && sparks.dots == 1 && sparks.from == 0x7F7F00 && sparks.drag == 1.5f,
          "three yellow sparks");

    // On a floor a cell below nothing sinks through: a point that reaches it is gone.
    fcop::Effects effects(m.data);
    effects.play({{1, 1, 1}, 97});
    check(effects.particles().size() == 80, "eighty points");
    float lowest = 1;
    for (int n = 0; n < 37; ++n) {
        effects.step();
        for (const fcop::Particle& p : effects.particles()) lowest = std::min(lowest, p.at.y);
    }
    check(lowest >= 0.4f, "no point sinks under the floor: " + std::to_string(lowest));
    check(effects.particles().empty(), "gone after its 0.7 s");
}

// A shower of fifty points at a cell a second, each two cells from the middle, for a second.
fcop::EffectData shower(int angle, int gravity, int mode) {
    std::vector<std::pair<int, int>> bytes{{0x22, 1}, {0x2b, 1}, {0x34, 50}, {0x5b, mode}};
    const std::pair<int, int> words[] = {{0x38, 512},   {0x3a, 512},   {0x3c, gravity}, {0x4a, 1024},
                                         {0x4c, angle}, {0x4e, angle}, {0x50, 1},       {0x5c, 1024}};
    for (const auto& [at, value] : words) {
        bytes.push_back({at, value & 255});
        bytes.push_back({at + 1, value >> 8});
    }
    fcop::EffectData data;
    data.defs[0][1] = def(94, bytes);
    return data;
}

bool near_to(float a, float b) {
    return std::abs(a - b) < 0.001f;
}

// Program (SpawnParticles 0x42b360): the angle counts from the axis of the shower, not from the level.
RE_TEST(points_of_a_shower_count_their_angle_from_straight_up) {
    const fcop::EffectData upward = shower(0, 0, 0), level = shower(1024, 0, 0);
    fcop::Effects up(upward), out(level);
    up.play({{5, 5, 5}, 1});
    out.play({{5, 5, 5}, 1});
    check(up.particles().size() == 50 && out.particles().size() == 50, "fifty points each");
    for (const fcop::Particle& p : up.particles())
        check(near_to(p.at.y, 7) && near_to(p.way.y, 1) && near_to(p.at.x, 5), "angle 0 starts above and rises");
    for (const fcop::Particle& p : out.particles())
        check(near_to(p.at.y, 5) && near_to(p.way.y, 0) && near_to(std::hypot(p.at.x - 5, p.at.z - 5), 2) &&
                  near_to(std::hypot(p.way.x, p.way.z), 1),
              "angle 1024 lies level");
}

// Program (0x42a6d0): with bit 1 of byte 0x5b a shower does not fall, its points are drawn to the place of its actor by
// gravity / 100 of the way there a second, each second.
RE_TEST(a_shower_can_draw_its_points_to_the_middle) {
    const fcop::EffectData data = shower(1024, 200, 1);
    check(data.defs[0].at(1).pull == 2 && data.defs[0].at(1).lift == 0, "pulls instead of falling");
    fcop::Effects effects(data);
    effects.hang(7, 1, {5, 5, 5}, 1, {}, {0, -1, 0});
    const std::vector<fcop::Particle> before = effects.particles();
    check(before.size() == 50, "fifty points");
    effects.step();
    constexpr float kStep = 8 / 300.0f;
    for (std::size_t n = 0; n < before.size(); ++n) {
        const fcop::Vec3 &from = before[n].way, &to = effects.particles()[n].way, &at = before[n].at;
        check(near_to(to.x - from.x, 2 * (5 - at.x) * kStep) && near_to(to.y - from.y, 2 * (4 - at.y) * kStep) &&
                  near_to(to.z - from.z, 2 * (5 - at.z) * kStep),
              "towards the place of the actor on every axis");
    }
    while (effects.particles().size() == before.size()) {
        effects.follow(fcop::kCarried | 7, {5, 5, 5}, {});
        effects.step();
    }
    const fcop::Particle &first = effects.particles()[49], &again = effects.particles().back();
    check(near_to(again.middle.y, 4), "and so do those it throws later");
    check(near_to(again.at.x, before[49].at.x) && near_to(again.at.z, before[49].at.z) && first.age > again.age,
          "which are the same points again");
}

// The magnet of the arena in M3A draws sparks in, and the ball lightning around it has a halo of beams.
RE_TEST_DATA(the_magnet_of_mission_2_draws_blue_sparks_in) {
    const Loaded m = load(game_dir, L"M3A");
    const auto from_the_start = [&](std::uint32_t number) -> const fcop::EffectDef& {
        const auto actor =
            std::find_if(m.actors.begin(), m.actors.end(), [&](const auto& a) { return a.number == number; });
        check(actor != m.actors.end(), "actor " + std::to_string(number));
        return m.data.defs[0].at(m.data.damage.at(actor->u8(12)).first);
    };
    const fcop::EffectDef& sparks = from_the_start(284);
    check(sparks.kind == 94 && sparks.count == 15 && sparks.pull == 1 && sparks.lift == 0 && sparks.radius == 6 &&
              sparks.from == 0x40007F && sparks.glows,
          "the magnet: fifteen points at a time, six cells out, drawn in");
    for (const std::uint32_t ball : {28u, 29u, 272u, 282u}) {
        const fcop::EffectDef& halo = from_the_start(ball);
        check(halo.kind == 88 && halo.from == 0x10207F, "a halo around ball " + std::to_string(ball));
    }
}

// The waves an event starts within three seconds, in order.
std::vector<int> waves(const fcop::EffectData& data, const fcop::EffectEvent& event) {
    fcop::Effects effects(data);
    effects.play(event);
    std::vector<int> out;
    for (int step = 0; step < 300; ++step) {  // long enough for a chain that waits for repeats
        for (const fcop::SoundStart& s : effects.take_sounds()) out.push_back(s.wave);
        effects.step();
    }
    return out;
}

std::string list(const std::vector<int>& numbers) {
    std::string out;
    for (const int n : numbers) out += std::to_string(n) + " ";
    return out;
}

}  // namespace

// The walker's heavy shot (weapon 16, muzzle effect 79): behind the shot the strip of smoke of Cbmp 10 in dark red
// (glow 80), behind the muzzle a short jet of the same that stays there (glow 79, bit 0x10 of word 0x56).
RE_TEST_DATA(walker_rocket_trail_is_dark_red_smoke) {
    const Loaded m = load(game_dir);
    const fcop::EffectDef &jet = m.data.defs[1].at(79), &trail = m.data.defs[1].at(80);
    check(jet.kind == 87 && jet.smoke && jet.rests, "effect 79");
    check(trail.kind == 87 && trail.smoke && !trail.rests && trail.from == 0x802000 && trail.to == 0x401000,
          "effect 80");
    check(!m.data.defs[1].at(110).smoke, "effect 110 is plain");

    fcop::Effects effects(m.data);
    fcop::EffectEvent flash;
    flash.effect = 79;
    flash.bank = 1;
    flash.shot = 7;
    flash.way = {1, 0, 0};
    effects.play(flash);
    fcop::Camera eye;
    eye.y = 100, eye.pitch = -90;
    int i = 0;
    const auto after = [&](int step) {
        while (i < step) {
            effects.step();
            effects.follow(7, {0.3f * ++i, 0, 0}, {1, 0, 0});
        }
        fcop::SceneMesh mesh;
        fcop::add_particles(mesh, effects, eye);
        return mesh;
    };
    const auto back_of = [](const fcop::SceneMesh& mesh) {
        float back = 0;
        for (const fcop::TerrainVertex& v : mesh.add.at(9)) back = std::min(back, v.x);
        return back;
    };
    // The one point of the jet in the running original (oracle step glows): 614 / 8192 cells a step, its red 15 less
    // each, on the 7th step the olive of the second colour, on the 8th black, then gone.
    const int measured[] = {113, 98, 83, 68, 53, 38, 32, 0};
    check(back_of(after(3)) < -0.1f, "a ribbon to the point while the emitter burns");
    for (int step = 3; step <= 8; ++step) {
        fcop::SceneMesh now = after(step);
        const std::vector<fcop::TerrainVertex>& puff = now.sprites[10];
        check(puff.size() == 6, "one picture at step " + std::to_string(step) + ": " + std::to_string(puff.size()));
        float x = 0;
        for (const fcop::TerrainVertex& v : puff) {
            x += v.x / 6;
            check(std::abs(static_cast<int>(v.color >> 16 & 0xFF) - measured[step - 1]) <= 1 &&
                      std::abs(static_cast<int>(v.color >> 8 & 0xFF) - (step < 8 ? 0x20 : 0)) <= 1 &&
                      (v.color & 0xFF) == 0,
                  "colour at step " + std::to_string(step) + ": " + std::to_string(v.color));
        }
        // The middle of the quad's six corners is its place.
        check(std::abs(x + step * 614 / 8192.0f) < 0.01f, "place at step " + std::to_string(step));
        check(step < 4 || back_of(now) > -0.1f, "no ribbon once the emitter stopped, step " + std::to_string(step));
    }
    check(after(9).sprites[10].empty(), "gone after the black one");

    fcop::SceneMesh mesh = after(9);
    const std::vector<fcop::TerrainVertex>& smoke = mesh.add[9];
    check(!smoke.empty() && smoke.size() % 6 == 0, "quads on page 10: " + std::to_string(smoke.size()));
    float front = 0, widest = 0;
    for (const fcop::TerrainVertex& v : smoke) {
        const int red = v.color >> 16 & 0xFF, green = v.color >> 8 & 0xFF, blue = v.color & 0xFF;
        check(red >= green && red <= 0x80 && green <= 0x20 && blue == 0, "dark red: " + std::to_string(v.color));
        check(v.u > 144.0f / 256 && v.u < 163.0f / 256 && v.v > 84.0f / 256 && v.v < 148.0f / 256, "the strip");
        front = std::max(front, v.x);
        if (v.x > 0.5f) widest = std::max(widest, std::abs(v.z));
    }
    check(front > 1.5f, "the trail goes with the shot: " + std::to_string(front));
    // Half as wide as word 0x34 of the definition says at the shot, growing from there: 39 / 512 cells.
    check(widest >= trail.radius && widest < 2 * trail.radius, "width " + std::to_string(widest));
}

RE_TEST(effect_definition_reads_the_fields_of_its_class) {
    const fcop::EffectDef sprite = def(
        93,
        {{0x15, 7}, {0x16, 9}, {0x34, 10}, {0x37, 2}, {0x41, 0x80}, {0x42, 0x30}, {0x45, 1}, {0x49, 0x12}, {0x22, 1}});
    check(sprite.chain == 7 && sprite.sound == 9 && sprite.sprite == 10, "chain, sound, sprite");
    check(sprite.size == 2 && sprite.from == 0x803000 && sprite.to == 0x010000, "size and colours");
    check(sprite.life == 1 && std::abs(sprite.fade - 0.96f) < 0.001f,
          "it lives by field 12 and fades by its own field");
}

RE_TEST(effect_offsets_use_both_angles_and_repeat_randomly) {
    fcop::EffectData data;
    data.defs[0][1] = def(93, {{0x18, 0}, {0x19, 4}, {0x1c, 0}, {0x1d, 2}});
    data.defs[0][2] = def(93, {{0x1a, 0}, {0x1b, 4}, {0x1c, 0}, {0x1d, 2}});
    data.defs[0][3] = def(93, {{0x18, 0}, {0x19, 0xFC}, {0x1a, 0}, {0x1b, 0xFE}, {0x1c, 0}, {0x1d, 2}});
    const fcop::EffectEvent place{{3, 5, 7}, 1};
    fcop::Effects sideways(data);
    sideways.play(place);
    check(sideways.particles().size() == 1 && std::abs(sideways.particles()[0].at.x - 4) < 0.001f &&
              std::abs(sideways.particles()[0].at.y - 5) < 0.001f &&
              std::abs(sideways.particles()[0].at.z - 7) < 0.001f,
          "yaw 1024 places it one cell along positive x");
    fcop::Effects upright(data);
    upright.play({{3, 5, 7}, 2});
    check(upright.particles().size() == 1 && std::abs(upright.particles()[0].at.x - 3) < 0.001f &&
              std::abs(upright.particles()[0].at.y - 6) < 0.001f && std::abs(upright.particles()[0].at.z - 7) < 0.001f,
          "pitch 1024 places it one cell up");
    fcop::Effects first(data), second(data);
    first.play({{3, 5, 7}, 3});
    second.play({{3, 5, 7}, 3});
    check(first.particles().size() == 1 && second.particles().size() == 1 &&
              std::abs(first.particles()[0].at.x - second.particles()[0].at.x) < 0.001f &&
              std::abs(first.particles()[0].at.y - second.particles()[0].at.y) < 0.001f &&
              std::abs(first.particles()[0].at.z - second.particles()[0].at.z) < 0.001f,
          "the same random angles repeat from the same seed");
}

RE_TEST_DATA(a_real_effect_definition_has_its_sideways_offset) {
    bool found = false;
    int found_id = 0, found_bank = 0;
    std::string where, listing;
    std::set<std::string> definitions;
    const std::pair<const wchar_t*, const char*> maps[] = {
        {L"ConFt", "ConFt"}, {L"HK", "HK"},   {L"JOKE", "JOKE"}, {L"LAX1", "LAX1"}, {L"LAX2", "LAX2"},
        {L"M1A1", "M1A1"},   {L"M2C", "M2C"}, {L"M3A", "M3A"},   {L"M3B", "M3B"},   {L"M4A1", "M4A1"},
        {L"Mp", "Mp"},       {L"OV", "OV"},   {L"OVMP", "OVMP"}, {L"Slim", "Slim"}, {L"Un", "Un"}};
    for (const auto& [map, name] : maps) {
        const Loaded mission = load(game_dir, map);
        for (int bank = 0; bank < fcop::kEffectBanks; ++bank)
            for (const auto& [id, look] : mission.data.defs[bank]) {
                if (look.offset_length != 0 && (look.offset_angle[0] || look.offset_angle[1] < 0))
                    definitions.insert(
                        std::to_string(bank) + ":" + std::to_string(id) + "(" + std::to_string(look.offset_angle[0]) +
                        "," + std::to_string(look.offset_angle[1]) + "," + std::to_string(look.offset_length) + ")");
                if (found || look.kind != 93 || look.offset_length == 0 || !look.offset_angle[0] ||
                    std::abs(std::cos(look.offset_angle[1] * 6.2831853f / 4096)) < 0.01f)
                    continue;
                fcop::Effects effects(mission.data);
                effects.play({{4, 6, 8}, id, bank});
                if (effects.particles().empty()) continue;
                const fcop::Vec3& at = effects.particles()[0].at;
                check(std::hypot(at.x - 4, at.z - 8) > 0.01f, "the real class 93 definition moves sideways");
                found = true, found_id = id, found_bank = bank,
                where = std::string(name) + " bank " + std::to_string(bank) + " effect " + std::to_string(id);
                for (const fcop::Actor& actor : mission.actors) {
                    int weapon = 0;
                    fcop::WeaponStats stats;
                    if (fcop::weapon_def(actor, weapon, stats) && stats.muzzle == id)
                        where += ", enemy weapon " + std::to_string(weapon);
                    fcop::PlayerWeapon player;
                    if (fcop::player_weapon(actor, player))
                        for (const fcop::WeaponStats& gun : {player.normal, player.powered})
                            if (gun.muzzle == id) where += ", player weapon " + std::to_string(player.id);
                }
            }
    }
    for (const std::string& definition : definitions) listing += (listing.empty() ? "" : ", ") + definition;
    const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
    const fcop::ActorList global = fcop::load_actors(fcop::load_mission(missions + L"GlblData"));
    for (const fcop::Actor& actor : global.actors) {
        int weapon = 0;
        fcop::WeaponStats stats;
        if (fcop::weapon_def(actor, weapon, stats) && found_bank == 1 && stats.muzzle == found_id)
            where += ", enemy weapon " + std::to_string(weapon);
        fcop::PlayerWeapon player;
        if (fcop::player_weapon(actor, player))
            for (const fcop::WeaponStats& gun : {player.normal, player.powered})
                if (found_bank == 1 && gun.muzzle == found_id) where += ", player weapon " + std::to_string(player.id);
    }
    check(found && !definitions.empty(), "real sideways class 93: " + where + "; definitions: " + listing);
}

namespace {

// What the effects 1 of bank 0 draw, seen from 100 cells above the place they were played at.
std::vector<fcop::TerrainVertex> shape(const fcop::EffectDef& d, int steps = 0, const fcop::Vec3& way = {}) {
    fcop::EffectData data;
    data.defs[0][1] = d;
    fcop::Effects effects(data);
    fcop::EffectEvent event{{}, 1};
    event.way = way;
    effects.play(event);
    for (int i = 0; i < steps; ++i) effects.step();
    fcop::SceneMesh mesh;
    fcop::Camera eye;
    eye.y = 100, eye.pitch = -90;
    fcop::add_particles(mesh, effects, eye);
    return mesh.add[fcop::kModelPages - 1];
}

// The farthest any of them is from the upright line through the middle.
float reach(const std::vector<fcop::TerrainVertex>& drawn) {
    float out = 0;
    for (const fcop::TerrainVertex& v : drawn) out = std::max(out, std::sqrt(v.x * v.x + v.z * v.z));
    return out;
}

}  // namespace

// 89: radius 0x34 (512 a cell), sides 0x36, colours 0x3e (middle) and 0x44 (rim), spike 0x52, shape flags 0x56.
RE_TEST(effect_class_89_is_one_disc_of_light) {
    // One cell, 16 sides, orange in the middle, black at the rim, a second long. No channel goes below 7.
    std::vector<std::pair<int, int>> bytes{{0x22, 1}, {0x35, 2}, {0x36, 16}, {0x3e, 0xFF}, {0x3f, 0x6F}};
    const auto disc = shape(def(89, bytes));
    check(disc.size() == 16 * 3 * 2, "sixteen wedges, added twice: " + std::to_string(disc.size()));
    check(std::abs(reach(disc) - 1) < 0.02f, "one cell: " + std::to_string(reach(disc)));
    check(disc[0].color == 0xFFFF6F07u && disc[1].color == 0xFF070707u, "bright middle, black rim");
    check(shape(def(89, bytes), 40).empty(), "gone after its life");
    bytes.push_back({0x56, 4});
    bytes.push_back({0x52, 3});
    bytes[2] = {0x36, 4};
    const auto star = shape(def(89, bytes));
    check(star.size() == 4 * 3 * 2, "four spikes: " + std::to_string(star.size()));
    check(star[0].color == 0xFF070707u && star[1].color == 0xFFFF6F07u, "black tips, bright base");
}

// 92: speed 0x34, end 0x38, width 0x3a, segments 0x40, colours 0x42 and 0x45, start 0x4c, fade 0x48, flags 0x52; the
// angle 0x3e (1024 level) tips the ring.
RE_TEST(effect_class_92_is_a_growing_ring_or_ball) {
    // One cell wide at the start, grows by 600/256 cells a second to four, one band of a quarter cell, 24 segments.
    std::vector<std::pair<int, int>> bytes{{0x35, 4},    {0x39, 8}, {0x3a, 0x80}, {0x40, 24}, {0x42, 0x40},
                                           {0x45, 0x20}, {0x4d, 2}, {0x49, 0x10}, {0x3f, 4}};
    const auto ring = shape(def(92, bytes));
    check(ring.size() == 24 * 12, "one band all around: " + std::to_string(ring.size()));
    check(std::abs(reach(ring) - 1.25f) < 0.03f, "radius and width: " + std::to_string(reach(ring)));
    check(std::abs(ring[0].y - ring[1].y) < 0.01f &&
              std::abs(reach(shape(def(92, bytes), 10)) - reach(ring) - 0.625f) < 0.03f,
          "level, and it grows");
    check(shape(def(92, bytes), 60).empty(), "gone at its end");
    bytes.push_back({0x52, 0x10});
    check(shape(def(92, bytes)).size() == 24 * 2 * 12, "two bands");
    bytes.back() = {0x53, 2};
    check(shape(def(92, bytes)).size() == 8 * 12, "dashed: one of three pieces in every eighth");
    bytes.back() = {0x52, 0x40};
    const std::size_t whole = shape(def(92, bytes)).size();
    bytes.back() = {0x52, 0xC0};
    check(whole > 0 && shape(def(92, bytes)).size() * 2 == whole, "a ball, or its upper half");
    // Tipped 0 it stands upright, and with flag 4 across the way of what made it, as at the muzzle of a turret.
    bytes.back() = {0x52, 0};
    bytes.push_back({0x3f, 0});
    const auto thin = [](const std::vector<fcop::TerrainVertex>& ring, float fcop::TerrainVertex::* axis) {
        return std::all_of(ring.begin(), ring.end(),
                           [axis](const fcop::TerrainVertex& v) { return std::abs(v.*axis) < 0.02f; });
    };
    using V = fcop::TerrainVertex;
    check(thin(shape(def(92, bytes), 0, {0, 0, 1}), &V::x), "upright, the way not asked for");
    bytes.push_back({0x32, 4});
    const auto across = shape(def(92, bytes), 0, {0, 0, 1});
    check(thin(across, &V::z) && !thin(across, &V::x) && !thin(across, &V::y), "upright across the way");
    // It leans with a way that goes down: its points then keep their place along that way, not across the floor.
    const auto spread = [&](float y, float z) {
        float low = 1e9f, high = -1e9f;
        for (const V& v : shape(def(92, bytes), 0, {0, -1, 1})) {
            const float at = v.y * y + v.z * z;
            low = std::min(low, at), high = std::max(high, at);
        }
        return high - low;
    };
    check(spread(-0.7071f, 0.7071f) < 0.05f && spread(0, 1) > 1, "leaning with the way");
}

// 93 whose picture the data do not have: a round glow, black at its rim.
RE_TEST(effect_class_93_without_a_picture_is_round) {
    const auto glow = shape(def(93, {{0x34, 2}, {0x37, 2}, {0x41, 0x80}, {0x49, 0x10}}));
    check(glow.size() == 10 * 9, "ten sides: " + std::to_string(glow.size()));
    check(glow[0].color == 0xFF800000u && glow[4].color == 0xFF000000u, "bright middle, black rim");
}

// The flame pictures of a glow and the sprites of class 93: the program counts a channel over 127 as 127.
RE_TEST(pictures_face_the_camera_and_stop_at_half_colour) {
    fcop::EffectData data;
    data.sprites[10] = {8, 8, 8, std::vector<std::uint32_t>(64, 0xFFFFFFFFu)};
    data.defs[0][1] = def(87, {{0x35, 1},
                               {0x38, 0xFF},
                               {0x39, 0x80},
                               {0x3a, 0x20},
                               {0x43, 0x10},
                               {0x49, 1},
                               {0x56, 0x06}});  // half a cell wide, lives 1 s, gap half a cell, with pictures
    data.defs[0][2] = def(93, {{0x34, 10}, {0x37, 2}, {0x41, 0xFF}, {0x42, 0x80}, {0x43, 0x20}, {0x49, 0x10}});

    for (int effect : {1, 2}) {
        fcop::Effects effects(data);
        fcop::EffectEvent event{{0, 1, 0}, effect};
        event.shot = 7;
        event.way = {1, 0, 0};
        effects.play(event);
        fcop::SceneMesh mesh;
        fcop::Camera eye;
        eye.y = 100, eye.pitch = -90;
        fcop::add_particles(mesh, effects, eye);
        const std::vector<fcop::TerrainVertex>& quad = mesh.sprites[10];
        check(quad.size() == 6, "one quad: " + std::to_string(quad.size()));
        for (const fcop::TerrainVertex& v : quad) {
            check(v.color == 0xFF7F7F20u, "colour of effect " + std::to_string(effect));
            // Program: drawn half a cell nearer than it is, over the wall a shot struck, as large on the screen.
            check(std::abs(v.y - 1.5f) < 0.01f, "it faces the camera above: " + std::to_string(v.y));
            const float across = std::hypot(v.x, v.z) / (100 - v.y);
            if (effect == 1) check(std::abs(across - 0.5f * std::sqrt(2.0f) / 99) < 0.0001f, "as wide as it");
        }
    }
}

// 88 as the program reads it: life 0x20, repeats 0x28, every 0x2a, flags 0x32, range 0x34, pieces, lines, colour 0x3b,
// fade 0x3e, spread, drift, hold, width 0x48, flags 0x4a.
RE_TEST(effect_class_88_is_a_beam) {
    const fcop::EffectDef d = def(88, {{0x22, 2},
                                       {0x28, 20},
                                       {0x2b, 0x10},
                                       {0x33, 0x19},
                                       {0x35, 2},
                                       {0x36, 6},
                                       {0x38, 3},
                                       {0x3b, 0x40},
                                       {0x3c, 0x20},
                                       {0x3f, 3},
                                       {0x41, 0x40},
                                       {0x42, 0},
                                       {0x43, 0xf0},
                                       {0x44, 30},
                                       {0x48, 0x80},
                                       {0x4a, 0x0a}});
    check(d.life == 2 && d.again == 20 && d.pause == 1 && d.follows && d.beam.ends && d.closes, "times, flags");
    check(d.beam.range == 1 && d.beam.pieces == 6 && d.count == 3 && d.from == 0x402000, "lines and colour");
    check(d.fade == 0.16f && d.spread == 0.25f && d.beam.drift == -1 && d.beam.hold == 0.1f && d.size == 0.5f, "look");
    check(d.beam.waits && d.beam.pointed, "waits until it is black, thin at the far end");
}

RE_TEST(beam_strikes_fades_and_goes_with_its_shot) {
    fcop::EffectData data;
    // 1: half a second, one cell far, three lines of four pieces, black after a tenth of a second, then anew.
    fcop::EffectDef beam;
    beam.kind = 88, beam.life = 0.5f, beam.count = 3, beam.from = 0x404000, beam.fade = 0.1f, beam.spread = 0.1f;
    beam.size = 0.1f;
    beam.beam.pieces = 4, beam.beam.range = 1, beam.beam.drift = -1, beam.beam.waits = true;
    data.defs[0][1] = beam;
    beam.follows = beam.beam.ends = true;
    beam.life = 0;
    data.defs[0][2] = beam;

    fcop::Effects still(data);
    still.play({{5, 0, 0}, 1});
    check(still.arcs().size() == 1 && still.arcs()[0].strips.size() == 3, "one beam of three lines");
    for (const fcop::Arc::Strip& s : still.arcs()[0].strips) {
        const fcop::Vec3 &a = s.at.front(), &b = s.at.back();
        const float span = (b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) + (b.z - a.z) * (b.z - a.z);
        check(s.at.size() == 5 && a.x == 5 && std::abs(span - 1) < 1e-4f, "from the middle one cell out");
    }
    std::vector<fcop::TerrainVertex> drawn;
    fcop::add_arc(drawn, still.arcs()[0], {5, 0, -8});
    check(drawn.size() == 3 * 4 * 12 && drawn[0].color == 0xFF808000u, "bright in the middle");
    int steps = 0, anew = 0;
    for (float light = 1; !still.arcs().empty() && steps < 100; ++steps) {
        still.step();
        if (still.arcs().empty()) break;
        const float now = still.arcs()[0].strips[0].light;
        anew += now > light;
        light = now;
    }
    check(steps == 18 && anew > 0, "half a second: " + std::to_string(steps) + ", anew " + std::to_string(anew));

    fcop::Effects carried(data);
    fcop::EffectEvent event;
    event.effect = 2, event.shot = 7;
    carried.play(event);
    for (int i = 0; i < 60; ++i) {
        carried.step();
        carried.follow(7, {static_cast<float>(i), 0, 0}, {1, 0, 0});
    }
    check(carried.arcs().size() == 1 && carried.arcs()[0].centre.x == 59, "it lasts as long as the shot");
    carried.step();
    carried.step();  // the first one without the shot
    check(carried.arcs().empty(), "and ends with it");
}

RE_TEST(effect_chain_repeats_and_waits) {
    fcop::EffectData data;
    // 1: a beam made three times, every tenth of a second, then 2: one point of light, sound 5, then 3 half a second
    // later.
    data.defs[0][1] = def(88, {{0x15, 2}, {0x28, 3}, {0x2a, 0x9a}, {0x2b, 1}, {0x33, 8}, {0x38, 1}, {0x3f, 1}});
    data.defs[0][2] = def(93, {{0x15, 3}, {0x16, 5}, {0x25, 0x80}, {0x49, 0x10}});
    data.defs[0][3] = def(93, {{0x16, 6}, {0x49, 0x10}});
    data.sounds = {{5, false, 50, 1}, {6, false, 60, 1}};
    check(data.defs[0][2].delay == 0.5f, "delay");
    const std::vector<int> started = waves(data, {{}, 1});
    check(started == std::vector<int>({50, 60}), "started: " + list(started));
    fcop::Effects effects(data);
    effects.play({{}, 1});
    int made = 0;
    for (std::size_t step = 0, before = 0; step < 60; ++step) {
        const std::size_t now = effects.arcs().size();
        made += now > before;
        before = now;
        effects.step();
    }
    check(made == 3 && effects.arcs().empty(), "three beams: " + std::to_string(made));
    fcop::EffectEvent alone;
    alone.effect = 1, alone.alone = true;
    check(waves(data, alone).empty(), "without its chain");
}

// Fields 20 (repeats, 0 without end) and 22 (their distance) and flag 0x800 also count for what is made at a place.
RE_TEST(an_effect_made_at_a_place_repeats_by_its_definition) {
    fcop::EffectData data;
    // Class 93 with sound 5: 1 three times a quarter of a second apart, then 2 as flag 0x800 says; 3 without end.
    data.defs[0][1] = def(93, {{0x15, 2}, {0x16, 5}, {0x28, 3}, {0x2b, 4}, {0x33, 8}, {0x49, 0x10}});
    data.defs[0][2] = def(93, {{0x16, 6}, {0x49, 0x10}});
    data.defs[0][3] = def(93, {{0x15, 2}, {0x16, 5}, {0x28, 0}, {0x2b, 4}, {0x33, 8}, {0x49, 0x10}});
    data.sounds = {{5, false, 50, 1}, {6, false, 60, 1}};
    check(data.defs[0][1].closes && data.defs[0][3].again == 0, "the fields");
    const std::vector<int> three = waves(data, {{}, 1});
    check(three == std::vector<int>({50, 50, 50, 60}), "three times with its sound, then the chain: " + list(three));
    const std::vector<int> once = waves(data, {{}, 3});
    check(once == std::vector<int>({50}), "without end at a place: once, and no chain: " + list(once));
    // With a shot it goes on as long as the shot does.
    fcop::Effects effects(data);
    fcop::EffectEvent event{{}, 3};
    event.shot = 7;
    effects.play(event);
    std::size_t started = effects.take_sounds().size();
    for (int i = 0; i < 100; ++i) {
        effects.follow(7, {}, {1, 0, 0});
        effects.step();
        started += effects.take_sounds().size();
    }
    check(started == 11, "a repeat every tenth step: " + std::to_string(started));
    for (int i = 0; i < 100; ++i) effects.step();
    check(effects.take_sounds().empty() && effects.particles().empty(), "and ends with it");
}

// 89: a radius below 0 is that many 4096ths of half the height of its owner, 0 is half the height. All three channels
// run from the middle to the rim (discs drawn by the running original itself, blue among them), none below 7.
RE_TEST(a_disc_is_as_wide_as_its_owner) {
    const auto wide = [](const std::vector<std::pair<int, int>>& bytes) {
        fcop::EffectData data;
        data.defs[0][1] = def(89, bytes);
        fcop::Effects effects(data);
        effects.hang(7, 1, {}, 2);
        return effects.discs().empty() ? 0.0f : effects.discs()[0].radius;
    };
    check(wide({{0x35, 0xE8}, {0x36, 16}}) == 3, "-6144: one and a half times half the height");
    check(wide({{0x36, 16}}) == 2, "0: half the height");
    check(wide({{0x35, 2}, {0x36, 16}}) == 1, "one cell");
    const auto disc = shape(def(89, {{0x22, 1}, {0x35, 2}, {0x36, 16}, {0x46, 0x60}}));
    check(disc.size() == 16 * 3 * 2 && disc[0].color == 0xFF070707u && disc[1].color == 0xFF070760u,
          "black in the middle, blue at the rim");
}

// Effect 234 of M3A, the blue shields of the four generators of the lockdown (seen at the running original): a disc
// that hangs on its actor from the start and lasts as long as that does.
RE_TEST_DATA(the_generators_of_mission_2_stand_in_blue_discs) {
    const Loaded m = load(game_dir, L"M3A");
    int shields = 0;
    for (const fcop::Actor& a : m.actors) {
        const auto table = m.data.damage.find(a.u8(12));
        shields += !a.spawner && a.kind == 8 && table != m.data.damage.end() && table->second.first == 234;
    }
    check(shields == 4, "four actors: " + std::to_string(shields));
    const fcop::EffectDef& disc = m.data.defs[0].at(234);
    check(disc.kind == 89 && disc.life == 0 && disc.sides == 20 && disc.radius == -1.5f && disc.rim_from == 0x60 &&
              disc.offset_angle[0] == 0 && disc.offset_angle[1] == 1024 && disc.offset_length == 204 / 512.0f,
          "a blue disc of one and a half times their radius, 204 / 512 cells up");
}

// The beams of GlblData: all sane, and three of them exactly.
RE_TEST_DATA(beams_of_the_game_data_are_plausible) {
    const Loaded m = load(game_dir);
    int found = 0;
    for (const auto& bank : m.data.defs)
        for (const auto& [id, d] : bank) {
            if (d.kind != 88) continue;
            ++found;
            check(d.beam.pieces >= 2 && d.beam.pieces <= 24 && d.count >= 1 && d.count <= 10 && d.from &&
                      d.fade > 0.02f && d.fade < 0.31f && d.life >= 0 && d.life <= 5 &&
                      std::abs(d.beam.range) > 0.05f && std::abs(d.beam.range) <= 2 && d.size > 0.02f && d.size < 1 &&
                      d.spread <= 0.5f && d.beam.drift >= -1 && d.beam.drift < 0 && d.beam.hold < 0.2f,
                  "beam " + std::to_string(id));
        }
    check(found == 15, "beams: " + std::to_string(found));
    const fcop::EffectDef& served = m.data.defs[1].at(200);
    check(served.beam.pieces == 12 && served.count == 5 && served.from == 0x404000 && served.beam.range == 1 &&
              served.size == 408 / 512.0f && served.spread == 1 / 16.0f && served.follows && served.chain == 201,
          "200, a supply station");
    const fcop::EffectDef& hurt = m.data.defs[0].at(212);
    check(hurt.life == 5 && hurt.count == 2 && hurt.beam.pieces == 4 && !hurt.beam.waits && hurt.beam.ends,
          "212, a badly damaged machine");
    const fcop::EffectDef& torpedo = m.data.defs[1].at(122);
    check(torpedo.again == 20 && torpedo.closes && torpedo.chain == 123 && torpedo.beam.waits,
          "122, behind the torpedo");
}

// The flags no weapon has, with the beams of the data that have them: LAX1's 251 starts at a vertex of its actor and
// goes for the player nearby, Un's 235 starts at a vertex and ends on the floor below it, OV's 230 reaches as far as a
// tenth of its owner's half height.
RE_TEST_DATA(beams_start_at_the_owner_and_end_on_the_floor_or_at_the_player) {
    const Loaded lax = load(game_dir, L"LAX1"), un = load(game_dir, L"Un"), ov = load(game_dir, L"OV");
    const fcop::EffectDef &seeker = lax.data.defs[0].at(251), &drip = un.data.defs[0].at(235);
    check(seeker.beam.rooted && seeker.beam.seeks && !seeker.beam.grounded && seeker.beam.range == -0.5f, "251");
    check(drip.beam.rooted && drip.beam.grounded && !drip.beam.seeks && drip.beam.range == 408 / 512.0f, "235");
    check(un.data.defs[0].at(236).beam.grounded, "236, its chain");

    unsigned seed = 1;
    const fcop::Chance chance = [&seed] {
        seed = seed * 1103515245u + 12345u;
        return (seed >> 16 & 32767) / 32768.0f;
    };
    const fcop::Vec3 centre{10.5f, 0, 10.5f};
    const auto shape =
        std::make_shared<const std::vector<fcop::Vec3>>(std::vector<fcop::Vec3>{{0.2f, 0.5f, 0}, {0, 1, 0.2f}});
    const auto near_to = [](const fcop::Vec3& a, const fcop::Vec3& b) {
        return std::abs(a.x - b.x) < 1e-4f && std::abs(a.y - b.y) < 1e-4f && std::abs(a.z - b.z) < 1e-4f;
    };
    const auto at_a_vertex = [&](const fcop::Vec3& p) {
        return near_to(p, {10.7f, 0.5f, 10.5f}) || near_to(p, {10.5f, 1, 10.7f});
    };
    const auto away = [&centre](const fcop::Vec3& p) {
        return std::hypot(p.x - centre.x, p.y - centre.y, p.z - centre.z);
    };

    // Half height 1: the range is 0.5 cells, the player is struck from within 2 * (0.5 + 0.4).
    fcop::Around near_player;
    near_player.player = true, near_player.at = {10.5f, 0, 12}, near_player.half = 0.4f;
    fcop::Around far_player = near_player;
    far_player.at.z = 12.5f;
    for (const bool close : {true, false}) {
        int struck = 0, missed = 0;
        for (int n = 0; n < 20; ++n) {
            const fcop::Arc arc = fcop::strike(seeker, centre, 0, chance, close ? near_player : far_player, 1, shape);
            check(arc.range == 0.5f, "half of the owner's half height");
            for (const fcop::Arc::Strip& s : arc.strips) {
                check(at_a_vertex(s.at.front()), "from a vertex");
                if (near_to(s.at.back(), close ? near_player.at : far_player.at))
                    ++struck;
                else
                    missed += std::abs(away(s.at.back()) - 0.5f) < 1e-4f;
            }
        }
        check(struck + missed == 100 && (close ? struck > 30 && missed > 30 : struck == 0),
              "half of the lines: " + std::to_string(struck));
    }
    check(at_a_vertex(centre) == false, "the middle is no vertex");
    const fcop::Arc bare = fcop::strike(seeker, centre, 0, chance);
    check(near_to(bare.strips[0].at.front(), centre) && bare.range == 0.25f, "without an owner: from the middle");
    check(fcop::strike(ov.data.defs[0].at(230), centre, 0, chance, {}, 2).range == 410 / 4096.0f * 2, "230");

    // Two floors under the whole cell, the far end is on the one or the other.
    fcop::Terrain terrain;
    for (const float y : {-1.0f, -3.0f})
        for (const auto& [x, z] : {std::pair{10.0f, 10.0f}, std::pair{12.0f, 10.0f}, std::pair{10.0f, 12.0f}})
            terrain.meshes[0].solid.push_back({x, y, z, 0, 0, 0});
    const fcop::Ground ground(terrain);
    fcop::Around floors;
    floors.ground = &ground;
    int high = 0, low = 0;
    for (int n = 0; n < 20; ++n)
        for (const fcop::Arc::Strip& s : fcop::strike(drip, centre, 0, chance, floors, 0, shape).strips) {
            const fcop::Vec3 &a = s.at.front(), &b = s.at.back();
            check(at_a_vertex(a) && std::abs(b.x - a.x) < 1e-4f && std::abs(b.z - a.z) < 1e-4f, "straight down");
            high += std::abs(b.y + 1) < 1e-4f;
            low += std::abs(b.y + 3) < 1e-4f;
        }
    check(high + low == 60 && high > 10 && low > 10, "either floor: " + std::to_string(high));

    // Hung on an actor the shape and the floors reach the beam, and its chain.
    fcop::Effects effects(un.data);
    effects.surroundings(floors);
    effects.hang(5, 235, centre, 1, shape);
    check(!effects.arcs().empty() && at_a_vertex(effects.arcs()[0].strips[0].at.front()), "hung");
    check(effects.arcs()[0].strips[0].at.back().y < -0.9f, "down to the floor");
}

RE_TEST(dead_actor_leaves_what_its_slots_name) {
    fcop::Scene scene;
    fcop::Actor a, b;
    a.number = 7;
    a.slots = {{"Cobj", 1}, {"Cobj", 2}};
    b.number = 8;
    b.slots = {{"Cobj", 1}, {"NULL", 0}};
    scene.actors = {a, b};
    scene.models[1];
    scene.models[2];
    scene.instances = {{1, 7}, {1, 8}, {1, 0x10007}};  // the last one a spawner's copy
    fcop::leave_wreck(scene, 7);
    fcop::leave_wreck(scene, 8);
    fcop::leave_wreck(scene, 0x10007);
    check(scene.instances.size() == 2, "what names nothing goes");
    for (const fcop::Instance& i : scene.instances) check(i.model == 2 && i.actor == ~0u, "the rest stays, nobody's");
}

RE_TEST(sound_table_picks_the_bank_and_clamps) {
    std::vector<fcop::SoundEntry> sounds;
    check(fcop::read_sound_table(table({{11, 9, 0, 26}, {12, 0, 1, 26}}), sounds) && sounds.size() == 2, "two");
    fcop::EffectData data;
    data.sounds = sounds;
    check(data.sound(26, false)->wave == 11 && data.sound(26, false)->most == 4, "the world's, at most four at once");
    check(data.sound(26, true)->wave == 12 && data.sound(26, true)->most == 1, "the player's, at least one");
    check(!data.sound(27, false), "nobody's code");
    std::vector<std::uint8_t> cut = table({{11, 1, 0, 26}});
    cut.pop_back();
    check(!fcop::read_sound_table(cut, sounds), "a cut table");
}

// A soldier torn apart, falling, lying there. Without an entry only the first shows the plain blast (91).
RE_TEST(soldiers_die_with_the_effects_of_their_table) {
    fcop::EffectData data;
    for (const int n : {40, 41, 42, 91}) {
        data.defs[0][n] = def(93, {{0x16, n}, {0x49, 0x10}});
        data.sounds.push_back({n, false, n, 1});
    }
    fcop::DamageTable full;
    full.torn = 40, full.falls = 41, full.effect[0][0] = 42;
    data.damage[7] = full;
    const auto shows = [&](int table, int column) {
        fcop::EffectEvent e;
        e.table = table, e.column = column;
        return list(waves(data, e));
    };
    check(shows(7, fcop::kTorn) == "40 " && shows(7, fcop::kFalls) == "41 " && shows(7, 0) == "42 ",
          "from the table: " + shows(7, fcop::kTorn) + shows(7, fcop::kFalls) + shows(7, 0));
    check(shows(0, fcop::kTorn) == "91 ", "torn without a table: " + shows(0, fcop::kTorn));
    check(shows(0, fcop::kFalls).empty() && shows(0, 0).empty(), "falling without a table is quiet");
}

// Group 0 of a damage table is for any damage, group n for the kind 1 << n. Every kind the actor took shows its own.
RE_TEST(the_kind_of_damage_picks_the_effect) {
    fcop::EffectData data;
    for (const int n : {40, 41, 42, 43, 91}) {
        data.defs[0][n] = def(93, {{0x16, n}, {0x49, 0x10}});
        data.sounds.push_back({n, false, n, 1});
    }
    fcop::DamageTable t;
    t.effect[0][0] = 40, t.effect[1][0] = 41, t.effect[3][0] = 43, t.effect[0][2] = 42;
    data.damage[7] = t;
    const auto shows = [&](int table, int effect, int column, int kinds) {
        fcop::EffectEvent e;
        e.table = table, e.effect = effect, e.column = column, e.kinds = kinds;
        return list(waves(data, e));
    };
    check(shows(7, 0, 0, 0) == "40 " && shows(7, 0, 0, 2) == "41 " && shows(7, 0, 0, 8) == "43 ", "one kind");
    check(shows(7, 0, 0, 10) == "41 43 ", "two kinds: " + shows(7, 0, 0, 10));
    check(shows(7, 0, 0, 4) == "40 " && shows(7, 0, 2, 8) == "42 ", "a group that names nothing leaves it to group 0");
    check(shows(0, 0, 0, 0).empty() && shows(9, 0, 0, 8).empty(), "no table, or one the mission lacks: quiet");
    check(shows(0, 91, 0, 0) == "91 " && shows(0, 91, 2, 0).empty(), "an effect of its own, only at the end");
}

// Byte 1 the fall, 2 bit 0 no draw, 5 torn apart, 8 on the groups (M2C, the tables 20 and 26 of the shared file).
RE_TEST_DATA(damage_tables_are_read_as_the_program_does) {
    const Loaded m = load(game_dir);
    const fcop::DamageTable& t = m.data.damage.at(26);
    check(t.effect[0][0] == 9 && t.effect[0][2] == 150 && t.effect[0][3] == 152, "any damage");
    check(t.effect[1][0] == 0 && t.effect[1][1] == 190 && t.effect[3][2] == 212, "flames and electricity");
    check(t.falls == 17 && t.torn == 0 && t.either, "fall and draw");
    check(m.data.damage.at(20).effect[0][0] == 183 && m.data.damage.at(20).falls == 186, "table 20");
    check(!m.data.damage.at(28).either, "table 28 does not draw");
}

// Which sound each weapon and explosion of the first mission starts, without playing any.
RE_TEST_DATA(effect_sounds_of_the_first_mission) {
    const Loaded m = load(game_dir);
    check(m.data.sprites.size() == 8 && m.data.waves.size() == 127, "8 sprite types, 127 sounds");
    for (const auto& [number, wav] : m.data.waves) {
        fcop::Wave wave;
        check(fcop::parse_wave(wav, wave) && wave.format.nSamplesPerSec == 22050, "Cwav " + std::to_string(number));
    }
    // Player weapons by number (class 99): the wave of firing, without and with power-up.
    std::map<int, std::vector<int>> mine, theirs;
    for (const fcop::Actor& a : m.actors) {
        fcop::PlayerWeapon w;
        if (fcop::player_weapon(a, w))
            for (const fcop::WeaponStats& s : {w.normal, w.powered}) {
                const fcop::SoundEntry* sound = m.data.sound(s.sound, true);
                mine[w.id].push_back(sound ? sound->wave : 0);
            }
        int id = 0;
        fcop::WeaponStats s;
        if (fcop::weapon_def(a, id, s)) {
            const fcop::SoundEntry* sound = m.data.sound(s.sound, false);
            theirs[id] = {sound ? sound->wave : 0};
        }
    }
    std::string text = "player:";
    for (const auto& [id, w] : mine) text += " " + std::to_string(id) + "=" + list(w);
    text += "; enemies:";
    for (const auto& [id, w] : theirs) text += " " + std::to_string(id) + "=" + list(w);
    check(mine == std::map<int, std::vector<int>>{{0, {63, 64}},
                                                  {1, {65, 66}},
                                                  {2, {67, 67}},
                                                  {3, {69, 69}},
                                                  {5, {71, 72}},
                                                  {16, {68, 39}},
                                                  {18, {78, 78}},
                                                  {19, {77, 80}},
                                                  {20, {81, 81}},
                                                  {21, {84, 84}},
                                                  {32, {39, 40}},
                                                  {33, {90, 90}},
                                                  {34, {92, 92}},
                                                  {35, {63, 26}},
                                                  {36, {94, 94}}},
          text);
    check(theirs == std::map<int, std::vector<int>>{{1, {137}},
                                                    {2, {135}},
                                                    {3, {0}},
                                                    {4, {138}},
                                                    {5, {0}},
                                                    {6, {142}},
                                                    {7, {0}},
                                                    {8, {140}},
                                                    {9, {142}},
                                                    {10, {154}},
                                                    {11, {136}},
                                                    {12, {140}}},
          text);
    // Explosions: what the damage table of every destructible actor starts when it is destroyed.
    std::map<int, std::vector<int>> blasts;
    for (const fcop::Actor& a : m.actors) {
        const int table_number = fcop::vitals(a).effects;
        // Each wave once: how often a repeating effect sounds is in an_effect_made_at_a_place_repeats...
        if (m.data.damage.count(table_number)) {
            std::vector<int>& heard = blasts[table_number];
            for (const int wave : waves(m.data, {{}, 0, 0, 0, false, table_number, 0}))
                if (std::find(heard.begin(), heard.end(), wave) == heard.end()) heard.push_back(wave);
        }
    }
    text = "explosions:";
    for (const auto& [number, w] : blasts) text += " " + std::to_string(number) + "=" + list(w);
    check(blasts == std::map<int, std::vector<int>>{{10, {}},
                                                    {22, {30, 28}},
                                                    {23, {30, 27}},
                                                    {24, {43}},
                                                    {25, {41, 43}},
                                                    {26, {28}},
                                                    {28, {35}},
                                                    {50, {31}},
                                                    {100, {27, 41, 43}},
                                                    {101, {30, 26}},
                                                    {102, {32, 29}},
                                                    {109, {}},
                                                    {110, {}},
                                                    {200, {139, 27}},
                                                    {201, {46, 54, 44, 28, 43}},
                                                    {202, {53, 46, 27, 41, 43}},
                                                    {203, {50, 46, 54, 44, 28, 43}},
                                                    {204, {28, 54, 43}}},
          text);
}

// What hangs on an actor (message 100, byte 4 of its damage table) repeats as its definition says, goes along and ends
// with the actor or when it is taken down.
RE_TEST(an_effect_that_hangs_on_an_actor_repeats_until_it_is_taken_down) {
    fcop::EffectData data;
    // Class 92: a ring that stands still, three times, a quarter of a second apart; it starts at half the height.
    const fcop::EffectDef ring = def(92, {{0x28, 3}, {0x2b, 4}, {0x4d, 0xF8}, {0x38, 0}, {0x39, 6}, {0x45, 0x60}});
    check(ring.again == 3 && ring.pause == 0.25f && ring.start == -0.5f && ring.swell == 0, "the fields of the ring");
    data.defs[0][9] = ring;
    // Class 93: a picture that shows for ever, every half second.
    data.defs[0][10] = def(93, {{0x28, 0}, {0x2b, 8}});
    check(data.defs[0][10].again == 0 && data.defs[0][10].pause == 0.5f, "0 is without end");

    fcop::Effects effects(data);
    const auto run = [&](int steps, bool there) {
        int most = 0;
        for (int i = 0; i < steps; ++i) {
            if (there) effects.follow(fcop::kCarried | 7, {2, 1, 0}, {});
            effects.step();
            most = std::max(most, static_cast<int>(effects.particles().size()));
        }
        return most;
    };
    effects.hang(7, 9, {1, 1, 0}, 2);
    check(effects.halos().size() == 1 && effects.halos()[0].radius == 1, "one ring at once, half of half the height");
    run(200, true);
    check(effects.halos().size() == 3 && effects.halos()[2].centre.x == 2, "three rings that go along");
    fcop::SceneMesh mesh;
    fcop::add_particles(mesh, effects, {});
    check(!mesh.add[fcop::kModelPages - 1].empty(), "they are drawn");
    effects.take_down(7, 9);
    check(effects.halos().empty(), "message 101 takes them all");
    run(200, true);
    check(effects.halos().empty(), "for good");

    effects.hang(7, 10, {1, 1, 0}, 2);
    run(400, true);
    check(run(40, true) > 0, "the picture still comes after ten seconds");
    run(60, false);
    check(run(60, false) == 0, "and ends with its actor");
}

RE_TEST_DATA(the_idol_of_mission_3_stands_in_rings_of_light) {
    const Loaded m = load(game_dir, L"M3B");
    int table = 0;
    for (const fcop::Actor& a : m.actors)
        if (a.number == 346 && !a.spawner) table = a.u8(12);
    check(m.data.damage.count(table) && m.data.damage.at(table).first == 232, "its table names effect 232");
    const fcop::EffectDef& ring = m.data.defs[0].at(232);
    check(ring.kind == 92 && ring.again == 10 && ring.pause == 0.25f && ring.swell == 0 && ring.turn[0] == 1300,
          "ten rings that turn");
}

RE_TEST(sprite_and_glow_fields_move_a_flame) {
    const fcop::EffectDef glow = def(87, {{0x53, 0x08}, {0x56, 0x06}, {0x22, 0x05}});
    check(glow.puffs && glow.lasts == 5 && std::abs(glow.lift - 5.493f) < 0.01f,
          "a glow with flame pictures that rises and burns five seconds");
    const fcop::EffectDef smoke = def(93, {{0x37, 0xFF},
                                           {0x36, 0x00},
                                           {0x3b, 0x04},
                                           {0x3d, 0x01},
                                           {0x3f, 0x08},
                                           {0x49, 0x12},
                                           {0x4b, 0x02},
                                           {0x53, 0x04},
                                           {0x56, 0x24},
                                           {0x22, 0x01}});
    check(smoke.size == -0.125f && smoke.angle[1] == 1024 && smoke.dark, "a dark sprite a factor of its actor wide");
    check(std::abs(smoke.fade - 0.96f) < 0.001f && smoke.life == 1 && smoke.grow > 2 && smoke.lift > 0.6f &&
              smoke.spin > 1.8f,
          "that fades, grows, rises and turns");
    const fcop::EffectDef debris = def(90, {{0x35, 117}, {0x36, 2}, {0x3f, 0x04}});
    check(debris.trail == 117 && debris.trails == 2 && debris.debris.push[1] > 0,
          "two of the pieces drag an effect along");
}

// Program (PlaceDecal 0x436e20): only with flag 4 of word 0x56 a picture faces the eye, else it lies level. Effect 20
// of the weapons, the flash of the mini-gun, has size 0 and lies: a ring around the arm.
RE_TEST(picture_without_flag_4_lies_level) {
    fcop::EffectData data;
    data.sprites[6] = {32, 32, 32, std::vector<std::uint32_t>(32 * 32, 0xFFFFFFFFu)};
    const auto picture = [](int flags) {
        return def(93, {{0x22, 1}, {0x34, 6}, {0x41, 0x7F}, {0x49, 0x12}, {0x4e, 0x01}, {0x4f, 0xF0}, {0x56, flags}});
    };
    data.defs[1][20] = picture(0x1a);
    data.defs[1][21] = picture(0x1e);
    fcop::Camera eye;
    eye.z = 5;
    for (const int effect : {20, 21}) {
        fcop::Effects effects(data);
        fcop::EffectEvent flash;
        flash.effect = effect;
        flash.bank = 1;
        flash.radius = 0.25f;
        effects.play(flash);
        check(effects.particles().size() == 1 && effects.particles()[0].size == 0.5f, "as wide as the model it is on");
        check(effects.particles()[0].angle != 0, "turned by chance");
        fcop::SceneMesh mesh;
        fcop::add_particles(mesh, effects, eye);
        const std::vector<fcop::TerrainVertex>& quad = mesh.sprites[6];
        check(quad.size() == 6, "one picture");
        // Undo the half cell each corner is moved toward the eye.
        float low = 1e9f, high = -1e9f;
        for (const fcop::TerrainVertex& v : quad) {
            const float away = std::sqrt(v.x * v.x + v.y * v.y + (v.z - 5) * (v.z - 5));
            const float y = v.y * (away + 0.5f) / away;
            low = std::min(low, y), high = std::max(high, y);
        }
        check(effect == 20 ? high - low < 1e-4f : high - low > 0.4f, effect == 20 ? "level" : "upright");
    }
}

// Program (UpdatePictureEffects 0x42e8f0): what starts below the least width of 80 / 512 grows from its own.
RE_TEST(small_picture_grows_from_its_own_size) {
    const fcop::EffectDef d = def(93, {{0x36, 7}, {0x4a, 162}});
    check(d.size == 14 / 512.0f, "7 of 512 a cell is its half");
}

RE_TEST_DATA(mini_gun_flash_lies_level) {
    const Loaded m = load(game_dir, L"M2C");
    for (const auto& [id, d] : m.data.defs[1])
        if (d.kind == 93)
            check(d.level == (id == 20 || id == 25 || id == 30 || id == 35), "effect " + std::to_string(id));
}

// Faces of one unit each in a ring around a model that stands at the origin, half a cell up.
std::shared_ptr<const fcop::PosedBody> ring_of_faces(int faces, const fcop::Vec3& origin) {
    auto body = std::make_shared<fcop::PosedBody>();
    body->origin = origin;
    for (int n = 0; n < faces; ++n) {
        fcop::PosedFace f;
        f.face.corners = static_cast<std::uint8_t>(n % 2 ? 3 : 4);
        f.face.page = 2;
        const float a = n * 6.2831853f / faces, x = origin.x + std::cos(a), z = origin.z + std::sin(a),
                    y = origin.y + 0.5f;
        f.v[0] = {x, y, z, 0xFF808080u, 0, 0};
        f.v[1] = {x + 0.2f, y, z, 0xFF808080u, 1, 0};
        f.v[2] = {x + 0.2f, y + 0.2f, z, 0xFF808080u, 1, 1};
        f.v[3] = {x, y + 0.2f, z, 0xFF808080u, 0, 1};
        body->faces.push_back(f);
    }
    return body;
}

RE_TEST(debris_is_the_faces_of_what_broke) {
    // Speed 1638 with no spread, no push, gravity 100 percent, 3 faces; effect 2 where a piece ends.
    const auto words = [](int at, int v) {
        return std::vector<std::pair<int, int>>{{at, v & 255}, {at + 1, v >> 8 & 255}};
    };
    std::vector<std::pair<int, int>> bytes{{0x34, 2}, {0x48, 100}, {0x49, 3}};
    for (const int at : {0x38, 0x3a})
        for (const auto& b : words(at, 1638)) bytes.push_back(b);
    fcop::EffectData data;
    data.defs[0][1] = def(90, bytes);
    data.defs[0][2] = def(94, {{0x34, 1}});
    data.defs[0][3] = def(90, {{0x3e, 0xff}, {0x3f, 3}, {0x41, 0}, {0x42, 0}, {0x43, 4}, {0x48, 100}, {0x4a, 8}});
    const fcop::EffectDef& d = data.defs[0][1];
    check(d.count == 3 && d.speed > 3.1f && d.speed < 3.3f && d.debris.spread == 0 && d.debris.lands == 2, "read");
    check(d.debris.fall[0] > 2.4f && d.debris.fall[1] < 3.1f, "gravity " + std::to_string(d.debris.fall[0]));

    fcop::Effects effects(data);
    effects.play({{0, 0.6f, 0}, 1});
    check(effects.pieces().empty() && effects.particles().empty(), "without a model nothing flies");
    fcop::EffectEvent death{{0, 0.6f, 0}, 1};
    death.body = ring_of_faces(8, {0, 0, 0});
    effects.play(death);
    check(effects.pieces().size() == 3, "as many faces as the definition says");
    fcop::SceneMesh mesh;
    fcop::add_particles(mesh, effects, {});
    const std::size_t drawn = mesh.pages[2].solid.size();
    check(drawn >= 3 * 6 && drawn <= 3 * 12, "textured, from both sides: " + std::to_string(drawn));
    for (const fcop::Piece& p : effects.pieces())
        check(p.way.y > 0 && p.way.x * p.at.x + p.way.z * p.at.z > 0, "away from the middle and up");
    for (int n = 0; n < 20; ++n) effects.step();
    check(effects.pieces().size() == 3, "still in the air");
    for (int n = 0; n < 400; ++n) effects.step();
    check(effects.pieces().empty(), "gone where they land");

    death.effect = 3;
    effects.play(death);
    check(effects.pieces().size() == 1 && effects.pieces()[0].count == 8, "or the model in one piece");
}

// Program (AddPolygonCommand 0x427dd0): a flying face has the light of its first corner. Of one lit corner by corner
// the second and the third show twice the texture, seen in the draw commands of the running original.
RE_TEST(a_flying_face_lit_by_corners_shines_in_two_of_them) {
    fcop::EffectData data;
    data.defs[0][1] = def(90, {});
    data.defs[0][2] = def(90, {{0x4a, 8}});
    const auto colours = [&](int effect, int shading, std::uint32_t color) {
        auto body = std::make_shared<fcop::PosedBody>();
        fcop::PosedFace f;
        f.face.corners = 4;
        f.face.page = 2;
        f.face.lit = true;
        f.face.smooth = shading >= 4;
        f.face.color = color;
        for (int i = 0; i < 4; ++i)
            f.v[i] = {i == 1 || i == 2 ? 1.0f : 0.0f, i > 1 ? 2.0f : 1.0f, 0, 0xFF202020u + i * 0x111111u, 0, 0};
        body->faces.push_back(f);
        fcop::Effects effects(data);
        fcop::EffectEvent death{{}, effect};
        death.body = body;
        effects.play(death);
        fcop::SceneMesh mesh;
        fcop::add_particles(mesh, effects, {});
        // The quad is drawn as 0 1 3 and 1 2 3.
        const std::vector<fcop::TerrainVertex>& drawn = mesh.pages[2].solid;
        check(drawn.size() >= 6, "drawn");
        return std::vector<std::uint32_t>{drawn[0].color, drawn[1].color, drawn[4].color, drawn[2].color};
    };
    using Colours = std::vector<std::uint32_t>;
    check(colours(1, 4, 0x808080) == Colours({0xFF202020, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF202020}), "gray");
    check(colours(1, 5, 0x804020) == Colours({0xFF202020, 0xFF202020, 0xFF202020, 0xFF202020}), "coloured");
    const Colours own{0xFF202020, 0xFF313131, 0xFF424242, 0xFF535353};
    check(colours(1, 2, 0x808080) == own, "a flat one as it was");
    check(colours(2, 4, 0x808080) == own, "and the model in one piece too");
}

// Actor 90 of M2C in the running original: base and gun each show the death of the table, sized by their own model
// (radii 252 and 243 of 512). Turrets with flag 0x80 keep the gun out of it, the gun of a path turret has its own
// table.
RE_TEST_DATA(base_and_gun_of_a_turret_break_each_on_their_own) {
    const auto breaks = [](const fcop::Scene& scene, std::uint32_t actor) {
        fcop::EffectEvent death;
        death.actor = actor;
        death.column = 0;
        death.kinds = 2;
        const auto a = std::find_if(scene.actors.begin(), scene.actors.end(),
                                    [actor](const fcop::Actor& one) { return one.number == actor; });
        death.table = a->u8(12);
        return fcop::by_part(scene, death, 0);
    };
    const std::wstring root = fcop::test::wide(game_dir) + L"\\FCopLAPD\\";
    fcop::TileShapes shapes{};
    if (!fcop::load_tile_shapes(root + L"FCopLAPD.exe", shapes)) return check(false, "face shapes");
    const auto scene_of = [&](const wchar_t* map) {
        const fcop::MissionFile file = fcop::load_mission(root + L"missions\\" + map);
        return fcop::build_scene(file, fcop::build_terrain(file, shapes));
    };
    const fcop::Scene zuma = scene_of(L"M2C");
    const std::vector<fcop::EffectEvent> both = breaks(zuma, 90);
    check(both.size() == 2 && both[0].table == 26 && both[1].table == 26, "the table for each");
    check(both[0].kinds == 2 && both[1].kinds == 0, "the gun was hit");
    const auto size = [](const fcop::EffectEvent& e) { return static_cast<int>(std::lround(e.radius * 512)); };
    check(std::minmax(size(both[0]), size(both[1])) == std::minmax(252, 243),
          "sizes " + std::to_string(size(both[0])) + " " + std::to_string(size(both[1])));
    check(both[0].body && both[1].body && both[0].body->faces.size() != both[1].body->faces.size(), "own faces");
    const std::vector<fcop::EffectEvent> path = breaks(zuma, 87);
    check(path.size() == 2 && path[0].table == 23 && path[1].table == 0, "the gun of a path turret goes quietly");
    const std::vector<fcop::EffectEvent> silent = breaks(scene_of(L"M3A"), 137);
    check(silent.size() == 2 && silent[0].table == 0 && silent[1].table != 0, "only the base shows it");
}

// Two ribbons step by step as the running original colours them (oracle step glows, glows.csv), from the first step
// to the last one drawn: the walker's rocket trail (glow 80) and an enemy's trail of Zuma Beach (glow 227).
RE_TEST_DATA(glow_ribbons_fade_at_the_programs_pace) {
    struct Ribbon {
        const wchar_t* map;
        int bank, effect, steps;
        int red, green, blue;                 // at the start
        int less_red, less_green, less_blue;  // each step
    };
    // Black on the 16th and on the 13th step.
    for (const Ribbon& r :
         {Ribbon{L"M2C", 1, 80, 17, 128, 32, 0, 8, 2, 0}, Ribbon{L"M3A", 0, 227, 15, 0, 96, 128, 0, 8, 10}}) {
        const Loaded m = load(game_dir, r.map);
        fcop::Effects effects(m.data);
        fcop::EffectEvent shot;
        shot.effect = r.effect;
        shot.bank = r.bank;
        shot.shot = 7;
        shot.way = {1, 0, 0};
        effects.play(shot);
        const std::string name = "glow " + std::to_string(r.effect);
        for (int step = 0; step < r.steps; ++step) {
            check(effects.trails().size() == 1 && effects.trails()[0].points.size() == 1,
                  name + " has one point at step " + std::to_string(step));
            fcop::SceneMesh mesh;
            fcop::add_particles(mesh, effects, fcop::Camera{});
            const auto left = [step](int from, int less) { return std::max(from - less * step, 0); };
            const std::uint32_t want =
                0xFF000000u | static_cast<std::uint32_t>(left(r.red, r.less_red) << 16 |
                                                         left(r.green, r.less_green) << 8 | left(r.blue, r.less_blue));
            // The third corner of the quad is at the point, the first at the shot.
            check(mesh.add.at(9).size() == 6 && mesh.add.at(9)[2].color == want,
                  name + " at step " + std::to_string(step) + ": " + std::to_string(mesh.add.at(9)[2].color));
            effects.step();
            effects.follow(7, {0, 0, 0}, {1, 0, 0});
        }
        check(effects.trails()[0].points.empty(), name + " is gone then");
        effects.step();
        effects.follow(7, {1.5f * m.data.defs[r.bank].at(r.effect).gap, 0, 0}, {1, 0, 0});
        check(effects.trails()[0].points.size() == 1 && effects.trails()[0].points[0].age > 0,
              name + ": a new point has had its first step");
    }
}

// The turret's death (M3A): effect 59 throws the pieces, two of them drag effect 117.
RE_TEST_DATA(a_broken_turret_burns_where_its_pieces_land) {
    const Loaded m = load(game_dir, L"M3A");
    const fcop::EffectDef& flame = m.data.defs[0].at(117);
    check(flame.kind == 87 && flame.puffs && flame.lasts == 5 && std::abs(flame.lift - 5.493f) < 0.01f &&
              flame.life == 3072 / 4800.0f && flame.gap > 0.39f,
          "the flame's fields");
    const fcop::EffectDef& pieces = m.data.defs[0].at(59);
    check(pieces.kind == 90 && pieces.count == 10 && pieces.trail == 117 && pieces.trails == 2, "the debris' fields");
    const fcop::EffectDef &smoke = m.data.defs[0].at(21), &glare = m.data.defs[0].at(22);
    check(smoke.dark && !glare.dark && smoke.life == 1 && smoke.size < 0 && smoke.grow > 0 && smoke.lift > 0,
          "a sprite is light or dark, lives by field 12");

    fcop::Effects effects(m.data);
    fcop::EffectEvent death{{0, 2.6f, 0}, 59};
    death.half = 0.6f;
    death.body = ring_of_faces(20, {0, 2, 0});
    effects.play(death);
    check(effects.pieces().size() == 10, "ten faces of the turret");
    const auto run = [&effects](float seconds) {
        for (int n = 0; n < static_cast<int>(seconds * 37.5f); ++n) effects.step();
    };
    run(2);
    check(effects.trails().size() == 2, "two pieces burn");
    for (const fcop::Trail& t : effects.trails()) {
        check(std::abs(t.head.y - 2) < 0.01f, "at rest on the level the turret stood on");
        float top = t.head.y;
        for (const fcop::Trail::Point& p : t.points) top = std::max(top, p.at.y);
        check(top > t.head.y + 0.4f, "and their flame rises from there");
    }
    fcop::SceneMesh mesh;
    const fcop::Camera camera{0, 6.5f, -8, 0, -30};
    fcop::add_particles(mesh, effects, camera);
    check(mesh.sprites.count(10) && !mesh.sprites[10].empty(), "with the flame picture on it");
    // Every lit triangle turns the same side to the eye, else the pass would leave one half of a ribbon out.
    const std::vector<fcop::TerrainVertex>& lit = mesh.add[fcop::kModelPages - 1];
    int front = 0, back = 0;
    for (std::size_t n = 0; n + 2 < lit.size(); n += 3) {
        const fcop::TerrainVertex &a = lit[n], &b = lit[n + 1], &c = lit[n + 2];
        const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
        const float side = (uy * vz - uz * vy) * (camera.x - a.x) + (uz * vx - ux * vz) * (camera.y - a.y) +
                           (ux * vy - uy * vx) * (camera.z - a.z);
        front += side > 1e-6f;
        back += side < -1e-6f;
    }
    check(front + back > 0 && (!front || !back), "one winding: " + std::to_string(front) + "/" + std::to_string(back));
    run(5);
    check(effects.trails().empty(), "after five seconds it is out");
}

RE_TEST_DATA(a_smoke_that_loops_ends_with_what_made_it) {
    const Loaded m = load(game_dir, L"M3A");
    fcop::Effects effects(m.data);
    const auto run = [&effects](float seconds) {
        for (int n = 0; n < static_cast<int>(seconds * 37.5f); ++n) effects.step();
    };
    effects.play({{1, 1, 1}, 21});
    run(0.5f);
    check(effects.particles().empty(), "a hit shows none of 21 and 22: the shot is gone");
    // A damage band of actor 5 shows them for as long as it lasts.
    fcop::EffectEvent band{{1, 1, 1}, 151};
    band.shot = fcop::kCarried | 5;
    effects.play(band);
    run(5);
    check(!effects.particles().empty(), "151 and 150 take turns");
    fcop::EffectEvent next{{1, 1, 1}};
    next.drops = band.shot;
    effects.play(next);
    run(5);
    check(effects.particles().empty(), "until the next band or the death of the actor");
}

// Program (0x42ca04, GetEffectAnchor 0x42c4d0): on an actor an effect sits at the point of its model that byte 0x1E of
// its definition names, 0 to 3 a mount, else the middle; 255 takes the point of the effect before it. It turns with the
// model with flag 4 or 0x100. A glow (class 87) stays at the actor itself.
RE_TEST(an_effect_sits_at_the_point_its_definition_names) {
    const auto disc = [](int point, int flags, int chain = 0) {
        return def(89, {{0x15, chain},
                        {0x1e, point},
                        {0x22, 1},
                        {0x32, flags & 0xFF},
                        {0x33, flags >> 8},
                        {0x35, 2},
                        {0x36, 16},
                        {0x3e, 0xFF}});
    };
    fcop::EffectEvent event;
    event.points.mounts = {{{1, 0, 0}, {2, 0, 0}, {3, 0, 0}, {4, 0, 0}}};
    event.points.middle = {5, 0, 0};
    event.points.turn = {{{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}}, {}};  // a quarter turn: x becomes -z
    // Where the discs of effect 1 show, in the order they are made.
    const auto shown = [&event](std::map<int, fcop::EffectDef> defs) {
        fcop::EffectData data;
        data.defs[0] = std::move(defs);
        fcop::Effects effects(data);
        event.effect = 1;
        effects.play(event);
        std::vector<fcop::Vec3> out;
        for (const fcop::Disc& d : effects.discs()) out.push_back(d.centre);
        return out;
    };
    for (int point = 0; point < 4; ++point)
        check(shown({{1, disc(point, 0)}}).at(0).x == point + 1.0f, "mount " + std::to_string(point));
    for (const int point : {255, 4}) check(shown({{1, disc(point, 0)}}).at(0).x == 5, "the middle");
    for (const int flags : {4, 0x100}) {
        const fcop::Vec3 at = shown({{1, disc(255, flags)}}).at(0);
        check(at.x == 0 && at.z == -5, "turns with the model, flags " + std::to_string(flags));
    }
    // The chain comes first in the list only when it waits, so both are there in the order made.
    const std::vector<fcop::Vec3> pair = shown({{1, disc(2, 0, 2)}, {2, disc(255, 0)}});
    check(pair.size() == 2 && pair[0].x == 3 && pair[1].x == 3, "the chain names none and takes that point");

    fcop::EffectData data;
    data.defs[0][1] = def(87, {{0x1e, 255}, {0x35, 1}, {0x43, 0x10}, {0x49, 1}});
    fcop::Effects effects(data);
    event.effect = 1;
    event.shot = 7;
    effects.play(event);
    check(effects.trails().size() == 1 && effects.trails()[0].head.x == 0, "the glow at the actor");
}

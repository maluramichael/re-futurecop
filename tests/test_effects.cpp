#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "data/effects.h"
#include "data/mission_file.h"
#include "data/scene.h"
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

Loaded load(const std::string& game_dir) {
    const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
    const fcop::MissionFile global = fcop::load_mission(missions + L"GlblData");
    const fcop::MissionFile mission = fcop::load_mission(missions + L"M2C");
    Loaded out{fcop::load_effects(global, mission), fcop::load_actors(mission).actors};
    check(global.error.empty() && mission.error.empty() && out.data.error.empty(), "loaded: " + out.data.error);
    return out;
}

// The waves an event starts within three seconds, in order.
std::vector<int> waves(const fcop::EffectData& data, const fcop::EffectEvent& event) {
    fcop::Effects effects(data);
    effects.play(event);
    std::vector<int> out;
    for (int step = 0; step < 115; ++step) {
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

RE_TEST(effect_definition_reads_the_fields_of_its_class) {
    const fcop::EffectDef sprite =
        def(93, {{0x15, 7}, {0x16, 9}, {0x34, 10}, {0x37, 2}, {0x41, 0x80}, {0x42, 0x30}, {0x45, 1}, {0x49, 0x10}});
    check(sprite.chain == 7 && sprite.sound == 9 && sprite.sprite == 10, "chain, sound, sprite");
    check(sprite.size == 2 && sprite.from == 0x803000 && sprite.to == 0x010000 && sprite.life == 1, "size and colours");
    const fcop::EffectDef again = def(88, {{0x34, 40}, {0x36, 6}, {0x38, 3}, {0x3f, 2}});
    check(again.child == 40 && again.count == 6 && again.every == 0.1f && again.spread == 1, "the repeating one");
}

RE_TEST(effect_chain_repeats_and_waits) {
    fcop::EffectData data;
    // 1: three times 2, every tenth of a second. 2: one point of light, sound 5, then 3 half a second later.
    data.defs[0][1] = def(88, {{0x34, 2}, {0x36, 3}, {0x38, 3}});
    data.defs[0][2] = def(93, {{0x15, 3}, {0x16, 5}, {0x25, 0x80}, {0x49, 0x10}});
    data.defs[0][3] = def(93, {{0x16, 6}, {0x49, 0x10}});
    data.sounds = {{5, false, 50, 1}, {6, false, 60, 1}};
    check(data.defs[0][2].delay == 0.5f, "delay");
    const std::vector<int> started = waves(data, {{}, 1});
    check(started == std::vector<int>({50, 50, 50, 60, 60, 60}), "started: " + list(started));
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

// Bytes 1, 26 and 4 of a soldier's damage table: torn apart, falling, lying there. Without an entry only the first
// shows the plain blast (91). Bit 0 of byte 24 keeps the end from borrowing the effect of the fall.
RE_TEST(soldiers_die_with_the_effects_of_their_table) {
    fcop::EffectData data;
    for (const int n : {40, 41, 42, 91}) {
        data.defs[0][n] = def(93, {{0x16, n}, {0x49, 0x10}});
        data.sounds.push_back({n, false, n, 1});
    }
    fcop::DamageTable full;
    full.torn = 40, full.falls = 41, full.lies = 42;
    data.damage[7] = full;
    const auto shows = [&](int table, int column) {
        fcop::EffectEvent e;
        e.table = table, e.column = column;
        return list(waves(data, e));
    };
    check(shows(7, fcop::kTorn) == "40 " && shows(7, fcop::kFalls) == "41 " && shows(7, fcop::kLies) == "42 ",
          "from the table: " + shows(7, fcop::kTorn) + shows(7, fcop::kFalls) + shows(7, fcop::kLies));
    check(shows(0, fcop::kTorn) == "91 ", "torn without a table: " + shows(0, fcop::kTorn));
    check(shows(0, fcop::kFalls).empty() && shows(0, fcop::kLies).empty(), "falling without a table is quiet");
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
        if (m.data.damage.count(table_number))
            blasts[table_number] = waves(m.data, {{}, 0, 0, 0, false, table_number, 0});
    }
    text = "explosions:";
    for (const auto& [number, w] : blasts) text += " " + std::to_string(number) + "=" + list(w);
    check(blasts == std::map<int, std::vector<int>>{{10, {128}},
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
                                                    {110, {128}},
                                                    {200, {139, 27}},
                                                    {201, {46, 54, 44, 28, 43}},
                                                    {202, {53, 46, 27, 41, 43}},
                                                    {203, {50, 46, 54, 44}},
                                                    {204, {28, 54, 43}}},
          text);
}

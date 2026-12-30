#include "data/effects.h"

#include <algorithm>
#include <cmath>

#include "data/chunks.h"

namespace fcop {
namespace {

constexpr int kDamageClass = 91, kBankClass = 86;
constexpr std::size_t kActorHeader = 20;  // as in front of the fields of every tACT

// Times are 4.12 fixed point seconds, sizes are twice the program's length unit of 512 a cell.
float seconds(int v) {
    return v / 4096.0f;
}
float cells(int v) {
    return v / 512.0f;
}
// Program (UpdateGlows 0x449430): the durations of a glow count 1/16 tick.
float glow_seconds(int v) {
    return v / 4800.0f;
}
// Program: a velocity of a glow or of a sprite moves w / 16 a tick, in 8192ths of a cell.
float drift(int w) {
    return w * (300.0f / (16 * 8192));
}
// Program: a velocity gains w / 256 a tick and a place gains a sixteenth of it, in 8192ths of a cell.
float lift(int w) {
    return w * (300.0f * 300.0f / (4096.0f * 8192.0f));
}
float thrown(int w) {
    return w * kDebrisSpeed;
}

void take(const Actor& a, EffectData& out, int bank) {
    if (a.kind == kDamageClass) {
        DamageTable table;
        for (int group = 0; group < kDamageGroups; ++group)
            for (int column = 0; column < 4; ++column) table.effect[group][column] = a.u8(8 + group * 4 + column);
        table.torn = a.u8(5);
        table.falls = a.u8(1);
        table.first = a.u8(4);
        table.either = !(a.u8(2) & 1);
        out.damage[a.u8(0)] = table;
        return;
    }
    int id = 0;
    EffectDef def;
    if (effect_def(a, id, def)) out.defs[bank][id] = def;
}

void take_csfx(const Resource& r, EffectData& out) {
    int bank = 0;
    for (const Chunk& c : read_chunks(r.data)) {
        if (c.tag != "tACT" || c.size <= kActorHeader) continue;
        Actor a;
        a.kind = c.data[4];
        a.fields.assign(c.data + kActorHeader, c.data + c.size);
        if (a.kind == kBankClass)
            bank = a.u8(0) ? 1 : 0;
        else
            take(a, out, bank);
    }
}

// PYDT: u32 types, per type {id, 0, frames, scale} and 8 bytes a frame. PYPL: per type u32 and 256 colours of 15
// bit. PIX8: two pages of 256 x 256 indices.
bool take_sprites(const Resource& r, EffectData& out) {
    const std::vector<Chunk> chunks = read_chunks(r.data);
    const Chunk types = find_chunk(chunks, "PYDT"), palettes = find_chunk(chunks, "PYPL"),
                pixels = find_chunk(chunks, "PIX8");
    constexpr std::size_t kPage = 256, kPalette = 4 + 256 * 2;
    if (types.size < 4 || pixels.size < 2 * kPage * kPage) return false;
    const std::size_t count = le32(types.data);
    if (count > 256 || palettes.size < count * kPalette) return false;
    std::size_t at = 4;
    for (std::size_t n = 0; n < count; ++n) {
        if (at + 4 > types.size) return false;
        const int id = types.data[at], frames = types.data[at + 2];
        if (at + 4 + static_cast<std::size_t>(frames) * 8 > types.size) return false;
        const std::uint8_t* f = types.data + at + 4;
        at += 4 + static_cast<std::size_t>(frames) * 8;
        if (!frames) continue;
        // ponytail: the first frame only; every type of the CD has one.
        const std::size_t u = f[0], v = f[1], width = f[4], height = f[5], page = f[6];
        if (page > 1 || u + width > kPage || v + height > kPage || !width || !height) return false;
        Sprite s;
        s.width = static_cast<int>(width);
        s.height = static_cast<int>(height);
        s.side = 1;
        while (s.side < std::max(s.width, s.height)) s.side *= 2;
        s.pixels.assign(static_cast<std::size_t>(s.side) * s.side, 0);
        const std::uint8_t* colours = palettes.data + n * kPalette + 4;
        for (std::size_t y = 0; y < height; ++y)
            for (std::size_t x = 0; x < width; ++x) {
                const std::uint32_t c = le16(colours + 2 * pixels.data[page * kPage * kPage + (v + y) * kPage + u + x]);
                // Bit 15 marks mixing texels; without colour there is nothing to add.
                if (c & 0x7FFF)
                    s.pixels[y * s.side + x] =
                        0xFF000000u | ((c >> 10 & 31) << 19) | ((c >> 5 & 31) << 11) | ((c & 31) << 3);
            }
        out.sprites[id] = std::move(s);
    }
    return true;
}

}  // namespace

bool effect_def(const Actor& a, int& id, EffectDef& d) {
    // Offsets of the program count from the start of the tACT content, 20 bytes before the class's fields.
    const auto byte = [&a](int at) { return a.u8(at - kActorHeader); };
    const auto word = [&a](int at) { return a.i16(at - kActorHeader); };
    const auto rgb = [&byte](int at) {
        return static_cast<std::uint32_t>((byte(at) << 16) | (byte(at + 1) << 8) | byte(at + 2));
    };
    if (a.fields.size() < 32) return false;
    d = {};
    d.kind = a.kind;
    id = a.u8(0);
    d.chain = a.u8(1);
    d.sound = a.u8(2);
    d.delay = a.i32(16) / 65536.0f;
    // Program: the place is offset by word 0x1c, 512 to a cell, in the direction of the angles 0x18 and 0x1a.
    // ponytail: only the upright part (0x1a 1024 is straight up); the sideways one needs the program's axes, and a
    // random angle (below 0) counts as none.
    if (word(0x1a) > 0) d.raise = std::sin(word(0x1a) * 6.2831853f / 4096) * word(0x1c) / 512.0f;
    d.again = (byte(0x28) ^ 0x80) - 0x80;
    d.pause = seconds(word(0x2a));
    if (d.again < 0 || d.pause <= 0) d.again = 1;
    // Program (ComputeEffectPlacement 0x42c850).
    d.point = byte(0x1E);
    d.point_turns = (word(0x32) & 0x104) != 0;
    d.closes = (word(0x32) & 0x800) != 0;
    d.stops = (word(0x32) & 0x1000) != 0;
    switch (a.kind) {
        case 87:  // a glow that changes colour in three steps
            d.size = cells(word(0x34)) * 4;
            d.from = rgb(0x38);
            d.to = rgb(0x3b);
            d.life = glow_seconds(word(0x42) + word(0x44) + word(0x46));
            d.last = rgb(0x3e);
            for (int i = 0; i < 3; ++i) d.stages[i] = glow_seconds(word(0x42 + i * 2));
            d.radius = cells(word(0x34));
            d.grow = d.life > 0 ? cells(word(0x36)) / d.life : 0;
            d.gap = cells(word(0x48));
            d.speed = drift(word(0x4e));
            d.puffs = (word(0x56) & 2) != 0;
            d.rests = (word(0x56) & 0x10) != 0;
            // Program: which strip is byte 0x41, every definition with a textured ribbon has 0.
            d.smoke = (word(0x56) & 4) == 0;
            d.lift = lift(word(0x52));
            d.lasts = a.i32(0x20 - kActorHeader) / 65536.0f;
            break;
        case 88: {  // a beam
            const int range = word(0x34), look = word(0x4a), flags = word(0x32);
            d.life = a.i32(0x20 - kActorHeader) / 65536.0f;
            d.beam.range = range > 0 ? cells(range) : range < 0 ? range / 4096.0f : -1;
            d.beam.pieces = std::clamp(word(0x36), 1, 32);
            d.count = std::clamp(word(0x38), 0, 16);
            d.from = rgb(0x3b);
            d.fade = word(0x3e) < 16 ? 0 : word(0x3e) / 4800.0f;  // 16 a tick
            d.spread = word(0x40) / 65536.0f;
            d.beam.drift = word(0x42) / 4096.0f;
            d.beam.hold = word(0x44) / 300.0f;
            d.size = cells(word(0x48)) * 2;
            d.beam.waits = (look & 2) != 0;
            d.beam.pointed = (look & 8) != 0;
            // ponytail: look flag 1 without 0x20 (a point on the floor within the range) and the damage of the ends
            // (field 26) are left out, no definition has either.
            d.beam.grounded = (look & 0x20) != 0;
            d.beam.seeks = (look & 4) != 0;
            d.beam.rooted = (flags & 0x80) != 0;
            d.follows = (flags & 0x100) != 0;
            d.beam.ends = (flags & 0x1040) != 0;
            break;
        }
        case 89:  // a disc of light, a star or wedges
            // ponytail: the velocity (0x4a to 0x50) is left out, two definitions of the CD have one.
            d.life = a.i32(0x20 - kActorHeader) / 65536.0f;
            d.sides = byte(0x36);
            d.radius = word(0x34) < 0 ? word(0x34) / 4096.0f : cells(word(0x34));
            d.grow = cells(word(0x38)) * 300 / 256;
            d.stages[0] = seconds(word(0x3a));
            d.stages[1] = seconds(word(0x3c));
            d.from = rgb(0x3e);
            d.to = rgb(0x41);
            d.rim_from = rgb(0x44);
            d.rim_to = rgb(0x47);
            d.spike = byte(0x52);
            d.turned = word(0x54);
            d.shape = word(0x56);
            d.follows = (word(0x32) & 0x100) != 0;
            d.ends = (word(0x32) & 0x1040) != 0;
            break;
        case 90: {  // debris
            // Program: CreateDebrisEffect 0x4383b0, InitParticleVelocity 0x438d70 and UpdateParticleMotion.
            const int count = (byte(0x49) ^ 0x80) - 0x80;
            d.count = count < 0 || count > 50 ? 50 : count;
            d.trail = byte(0x35);
            d.trails = (byte(0x36) ^ 0x80) - 0x80;
            d.life = a.i32(0x20 - kActorHeader) / 65536.0f;
            d.speed = thrown(word(0x3a));
            d.debris.spread = thrown(std::max(word(0x3a) - word(0x38), 0));
            d.debris.push[0] = thrown(std::min(word(0x3c), word(0x3e)));
            d.debris.push[1] = thrown(word(0x3e));
            for (int i = 0; i < 2; ++i) d.angle[i] = word(0x40 + i * 2);
            d.debris.spin[0] = std::min(word(0x44), word(0x46)) * kDebrisSpin;
            d.debris.spin[1] = word(0x46) * kDebrisSpin;
            // Program: a gravity of 1280 to 1528 times the percent of byte 0x48, in the units thrown() counts in.
            const float pull = ((byte(0x48) ^ 0x80) - 0x80) / 100.0f * kDebrisFall;
            d.debris.fall[0] = pull * 1280;
            d.debris.fall[1] = pull * 1528;
            d.debris.lands = byte(0x34);
            d.debris.whole = (byte(0x4a) & 8) != 0;
            d.debris.level = (byte(0x4a) & 4) != 0;
            d.debris.limbs = (byte(0x4a) & 0x18) == 0x10;  // program: in one piece goes first
            // Program (ComputeSpinVector 0x437aa0).
            d.debris.along = (word(0x32) & 0x200) ? 0 : (word(0x32) & 0x400) ? -1 : 1;
            break;
        }
        case 92:  // a ring or a ball that grows
            d.from = rgb(0x42);
            d.to = rgb(0x45);
            d.shape = word(0x52);
            d.sides = std::max(8, word(0x40) / 8 * 8);
            d.accel = word(0x36) > 0 ? cells(word(0x36)) * (300.0f / 128) * (300.0f / 256) : 0;
            d.follows = (word(0x32) & 0x100) != 0;
            d.ends = (word(0x32) & 0x1040) != 0;
            d.faces = (word(0x32) & 0x104) != 0;
            d.start = word(0x4c) < 0 ? word(0x4c) / 4096.0f : cells(word(0x4c));
            d.end = cells(word(0x38));
            d.swell = cells(word(0x34)) * 300 / 256;
            d.width = cells(word(0x3a));
            d.fade = seconds(word(0x48));
            for (int i = 0; i < 2; ++i) {
                d.angle[i] = word(0x3c + i * 2);
                d.turn[i] = word(0x4e + i * 2);
            }
            break;
        case 93: {  // one sprite that faces the eye
            d.sprite = byte(0x34);
            d.follows = (word(0x32) & 0x100) != 0;
            // A half width; below 0 that many 4096ths of half the height of whoever it shows on, 0 exactly that. Kept
            // here as twice it, the whole width; a factor stays below 0.
            const int size = word(0x36);
            d.size = size > 0 ? cells(size) * 2 : size < 0 ? size / 2048.0f : -2;
            d.angle[1] = word(0x3a);  // vermutet: how steeply it leaves, 4096 a turn
            d.speed = drift(word(0x3c));
            d.lift = lift(word(0x3e));
            d.from = rgb(0x41);
            d.to = rgb(0x45);
            d.fade = word(0x48) / 4800.0f;
            d.life = a.i32(0x20 - kActorHeader) / 65536.0f;
            d.grow = cells(word(0x4a)) * 300 / 256 * 2;
            d.spin = word(0x52) * (300.0f / 256 * 2 * 3.14159265f / 4096);
            d.dark = (word(0x56) & 0x30) == 0x20;
            // Program (PlaceDecal 0x436e20): without flag 4 the picture is laid out in the world, turned about the
            // vertical by word 0x4e.
            // ponytail: its tilt (word 0x50) is left out, no level picture of the CD has one.
            d.level = (word(0x56) & 4) == 0;
            d.turned = word(0x4e);
            break;
        }
        case 94: {  // a shower of points
            d.count = std::clamp(word(0x34), 0, 200);
            d.speed = cells(word(0x38));
            d.rise = word(0x3a) == -1 ? d.speed : cells(word(0x3a));
            // Program: word * 4096 / 100, in 512ths of a cell (StepShower 0x42a150), or with bit 1 of byte 0x5b in
            // 4096ths of the way to the middle (0x42a6d0).
            if (byte(0x5b) & 1)
                d.pull = word(0x3c) / 100.0f;
            else
                d.lift = -word(0x3c) * 0.08f;
            // vermutet: the sideways part of the drift; every definition of the CD drifts straight up (1024).
            d.drift = cells(word(0x42)) * std::sin(word(0x40) * 6.2831853f / 4096);
            d.drag = word(0x46) > 0 ? std::max(0.0f, static_cast<float>(word(0x44)) / word(0x46)) : 0;
            d.life = a.i32(0x20 - kActorHeader) / 65536.0f;
            for (int i = 0; i < 2; ++i) {
                d.axis[i] = word(0x48 + i * 2);
                d.angle[i] = word(0x4c + i * 2);
            }
            d.dots = (byte(0x50) ^ 0x80) - 0x80;
            if (!d.dots) d.dots = 1;
            d.from = rgb(0x51);
            d.to = rgb(0x54);
            const int over = std::abs(static_cast<int>(word(0x58)));
            d.fade = over < 16 ? 0 : over / 4096.0f;
            d.shape = byte(0x5a) & 1 ? 1 : byte(0x5a) & 2;
            d.glows = (byte(0x5b) & 0x30) != 0;  // vermutet: the other two ways of mixing add
            d.radius = cells(word(0x5c));
            for (int i = 0; i < 2; ++i) {
                const int bits = byte(0x5e + i) & 0xF;  // a random number of so many bits, either sign
                d.jitter[i] = bits > 0 ? cells((1 << bits) / 2) : 0;
            }
            break;
        }
        default:
            return false;
    }
    return true;
}

// u16 version 4, u16 groups; per group {u16 key, u16 entries, u16 offset}; entries of 12 bytes: u16 id, u16 wave,
// u8 volume, u8 most at once, u8, u8 bank, u8[4] codes.
bool read_sound_table(const std::vector<std::uint8_t>& data, std::vector<SoundEntry>& out) {
    constexpr std::size_t kEntry = 12;
    // Groups may share entries, so their sum is bounded on its own. The real missions have at most 94 sounds.
    constexpr std::size_t kMostEntries = 1024;
    std::size_t entries = 0;
    if (data.size() < 4 || le16(data.data()) != 4) return false;
    const std::size_t groups = le16(data.data() + 2);
    if (4 + groups * 6 > data.size()) return false;
    for (std::size_t g = 0; g < groups; ++g) {
        const std::uint8_t* group = data.data() + 4 + g * 6;
        const std::size_t count = le16(group + 2), offset = le16(group + 4);
        entries += count;
        if (entries > kMostEntries || offset + count * kEntry > data.size()) return false;
        for (std::size_t n = 0; n < count; ++n) {
            const std::uint8_t* e = data.data() + offset + n * kEntry;
            for (int i = 0; i < 4; ++i)
                if (e[8 + i])
                    out.push_back({e[8 + i], e[7] == 1, static_cast<int>(le16(e + 2)), std::clamp<int>(e[5], 1, 4)});
        }
    }
    return true;
}

const SoundEntry* EffectData::sound(int code, bool player) const {
    const SoundEntry* other = nullptr;
    for (const SoundEntry& s : sounds) {
        if (s.code != code) continue;
        if (s.player == player) return &s;
        if (!other) other = &s;
    }
    return other;
}

EffectData load_effects(const MissionFile& global, const MissionFile& mission) {
    EffectData out;
    for (const MissionFile* file : {&global, &mission})
        for (const Resource& r : file->resources) {
            bool good = true;
            if (r.type == "Csfx") take_csfx(r, out);
            if (r.type == "Cshd") good = read_sound_table(r.data, out.sounds);
            if (r.type == "Cpyr") good = take_sprites(r, out);
            if (r.type == "Cwav") out.waves[static_cast<int>(r.number)] = r.data;
            if (!good) {
                out.error = r.type + " " + std::to_string(r.number) + " is damaged";
                return out;
            }
        }
    const ActorList actors = load_actors(mission);
    // The mission's own effect actors go with the world's definitions.
    for (const Actor& a : actors.actors)
        if (a.kind > kBankClass && a.kind <= 94) take(a, out, 0);
    return out;
}

}  // namespace fcop

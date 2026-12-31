#include "data/actors.h"

#include <cmath>

#include "core/sim_math.h"
#include "data/chunks.h"

namespace fcop {
namespace {

// Position words are 16.16 fixed point and one unit is 8 cells.
constexpr float kCellsPerUnit = 8.0f / 65536.0f;
constexpr std::size_t kHeader = 20;  // number, class, position in front of the class's fields

// false when the resource is not an actor.
bool read_actor(const Resource& r, Actor& out) {
    const std::vector<Chunk> chunks = read_chunks(r.data);
    const Chunk act = find_chunk(chunks, "tACT"), slots = find_chunk(chunks, "aRSL");
    if (act.size < kHeader || slots.size < 4 || (slots.size - 4) % 8) return false;
    out.number = le32(act.data);
    out.kind = act.data[4];
    out.south = static_cast<std::int32_t>(le32(act.data + 8)) * kCellsPerUnit;
    out.east = static_cast<std::int32_t>(le32(act.data + 16)) * kCellsPerUnit;
    out.fields.assign(act.data + kHeader, act.data + act.size);
    for (std::size_t at = 4; at < slots.size; at += 8) {
        const std::uint8_t* t = slots.data + at;
        out.slots.push_back(
            {{static_cast<char>(t[3]), static_cast<char>(t[2]), static_cast<char>(t[1]), static_cast<char>(t[0])},
             le32(t + 4)});
    }
    if (r.type == "Csac") {
        const Chunk spawn = find_chunk(chunks, "tSAC");
        if (spawn.size < 12) return false;
        out.spawner = true;
        // The interval counts in fives of a tick; a negative one starts full.
        const int every = static_cast<std::int16_t>(le16(spawn.data + 4));
        out.spawn_every = std::abs(every) * 5;
        out.spawn_full = every < 0;
        out.spawn_alive = le16(spawn.data + 6);
        out.spawn_total = le16(spawn.data + 10);
        out.disabled = (le16(spawn.data + 8) & 1) != 0;
    }
    return true;
}

}  // namespace

int Actor::i16(std::size_t offset) const {
    return offset + 2 <= fields.size() ? static_cast<std::int16_t>(le16(fields.data() + offset)) : 0;
}

int Actor::i32(std::size_t offset) const {
    return offset + 4 <= fields.size() ? static_cast<std::int32_t>(le32(fields.data() + offset)) : 0;
}

ActorList load_actors(const MissionFile& mission) {
    ActorList out;
    for (const Resource& r : mission.resources) {
        if (r.type != "Cact" && r.type != "Csac") continue;
        Actor actor;
        if (!read_actor(r, actor)) {
            out.error = r.type + " " + std::to_string(r.number) + " is damaged";
            return out;
        }
        out.actors.push_back(std::move(actor));
    }
    return out;
}

Vitals vitals(const Actor& a) {
    return {static_cast<std::uint32_t>(a.i32(0)), a.i16(4), a.u8(8), a.u8(12)};
}

WeaponStats weapon_stats(const Actor& a, std::size_t at) {
    // The program turns times into ticks by v * 4096 / 218, lengths into positions by v * 16 (8192 is a cell) and
    // speeds into positions per tick by v / 300 * 16.
    const auto ticks = [](int v) { return v * 4096 / 218; };
    const auto cells = [](int v) { return v * 16 / 8192.0f; };
    WeaponStats w;
    w.type = a.u8(at);
    w.flags = a.u8(at + 1);
    w.ammo = a.i16(at + 2);
    w.max_ammo = a.i16(at + 4);
    w.burst = a.u8(at + 6);
    w.reload = ticks(a.i16(at + 8));
    w.delay = ticks(a.i16(at + 10));
    w.damage = a.i16(at + 12);
    w.radius = cells(a.i16(at + 14));
    w.reach = cells(a.i16(at + 16));
    w.speed = cells(a.i16(at + 18) / 300) * 300;
    const int accel = a.i16(at + 20) * 256 / 300;  // whole, as the program rounds it
    w.accel = accel / 16.0f * 300 * 300 / 8192;
    w.range = cells(a.i16(at + 22));
    w.fuse = ticks(a.i16(at + 24));
    w.hit = a.u8(at + 26);
    w.muzzle = a.u8(at + 27);
    w.sound = a.u8(at + 28);
    w.kind = a.u8(at + 31);
    return w;
}

namespace {

int model_in(const Actor& a, std::size_t slot) {
    return slot < a.slots.size() && a.slots[slot].type == "Cobj" ? static_cast<int>(a.slots[slot].number) : 0;
}

}  // namespace

bool player_weapon(const Actor& a, PlayerWeapon& out) {
    if (a.kind != 99 || a.fields.size() < 68) return false;
    out.id = a.u8(0);
    out.slot = a.u8(1);
    out.normal = weapon_stats(a, 4);
    out.powered = weapon_stats(a, 36);
    // Slot 0 is the shot's model; the power-up swaps in that of slot 3.
    out.normal.model = model_in(a, 0);
    out.powered.model = model_in(a, 3);
    return true;
}

bool weapon_def(const Actor& a, int& id, WeaponStats& out) {
    if (a.kind != 98 || a.fields.size() < 24) return false;
    id = a.u8(0);
    out = weapon_stats(a, 0);
    out.type = a.u8(1);  // the id stands where a player's block has the type
    out.flags = 0;
    out.model = model_in(a, 0);
    return true;
}

GunBlock gun_block(const Actor& a, std::size_t at) {
    // The full turn of the cone is 4096; ranges and times convert as in the weapon blocks.
    const auto least = [](int v) { return sim_math::cos(v * 3.14159265f / 4096); };
    GunBlock g;
    if (at + 16 > a.fields.size()) return g;
    g.weapon = a.i16(at);
    g.flags = a.i16(at + 2) & 0xFFFF;
    g.mode = a.u8(at + 4);
    g.target_type = a.u8(at + 5);
    g.target = a.i16(at + 6);
    g.cone = least(a.i16(at + 8));
    g.keep = least(a.i16(at + 10));
    g.range = a.i16(at + 12) * 16 / 8192.0f;
    g.interval = a.i16(at + 14) * 4096 / 218;
    return g;
}

bool station_def(const Actor& a, StationDef& out) {
    if (a.kind != 32 || a.fields.size() < 34) return false;
    out.radar = a.u8(10);
    out.opens_at = (a.i16(22) + 1024) / 512.0f;
    out.effects = static_cast<unsigned>(a.i32(24));
    out.respawn = a.i16(30) < 0 ? -1 : a.i16(30) * 300;
    out.amount = a.i16(32);
    return true;
}

bool item_def(const Actor& a, ItemDef& out) {
    if (a.kind != 16 || a.fields.size() < 40) return false;
    const auto cells = [&](std::size_t at) { return a.i16(at) * 16 / 8192.0f; };
    out.south = cells(22);
    out.up = cells(24);
    out.east = cells(26);
    out.effects = static_cast<unsigned>(a.i32(32));
    out.spin = (a.i16(38) * 16 / 218) >> 4;
    return true;
}

int radar_byte(const Actor& a) {
    // Definitions, effects, triggers and decals keep other things there.
    for (const int k : {1, 5, 6, 8, 9, 10, 11, 12, 16, 20, 25, 26, 27, 28, 30, 31, 32, 33, 36, 37})
        if (k == a.kind) return vitals(a).flags & kUnlisted ? 0 : a.u8(10);
    return 0;
}

bool locked_by_gun(const Actor& actor) {
    return actor.kind == 20 && (actor.u8(56) & 0x41) != 0;
}

std::vector<Marker> markers(const Actor& a) {
    std::vector<Marker> out;
    // Fields: 16 whose marks (0 the first player, 1 the second), 20 three bits each, 24 colours, 32 places.
    if (a.kind != 35 || a.fields.size() < 64 || a.u8(16) == 1) return out;
    const unsigned flags = static_cast<unsigned>(a.i32(20));
    for (int i = 0; i < 8; ++i) {
        Marker m;
        m.flags = (flags >> (3 * i)) & 7;
        if (!m.flags) continue;
        m.colour = a.u8(24 + i);
        m.east = a.i16(32 + 4 * i) / 16.0f;
        m.south = a.i16(34 + 4 * i) / 16.0f;
        out.push_back(m);
    }
    return out;
}

bool precinct_assault(const std::vector<Actor>& actors) {
    for (const Actor& a : actors)
        if (a.kind == 36) return true;
    return false;
}

const char* class_name(int kind) {
    switch (kind) {
        case 1:
            return "player walker";
        case 5:
            return "vehicle on a path";
        case 6:
            return "standing actor";
        case 8:
            return "turret";
        case 9:
            return "aircraft";
        case 10:
            return "elevator";
        case 11:
            return "prop";
        case 12:
            return "walkable prop";
        case 14:
            return "contact trigger";
        case 16:
            return "item";
        case 20:
            return "turret on a path";
        case 25:
            return "moving prop";
        case 26:
            return "walker on a path";
        case 27:
            return "shuttling shooter";
        case 28:
            return "multi turret on a path";
        case 29:
            return "teleporter";
        case 30:
            return "turret with extra parts";
        case 31:
            return "force field";
        case 32:
            return "supply station";
        case 33:
            return "turret of three parts";
        case 34:
            return "video screen";
        case 35:
            return "map markers";
        case 36:
            return "neutral turret";
        case 37:
            return "enemy commander aircraft";
        case 38:
            return "attached hit box";
        case 87:
        case 88:
        case 89:
        case 90:
        case 92:
        case 93:
        case 94:
            return "effect definition";
        case 91:
            return "damage effect definition";
        case 95:
            return "trigger box";
        case 96:
            return "scenery";
        case 97:
            return "decal";
        case 98:
            return "weapon definition";
        case 99:
            return "player weapon definition";
        default:
            return nullptr;
    }
}

}  // namespace fcop

#include "data/actors.h"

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
        if (spawn.size < 10) return false;
        out.spawner = true;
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
            return "cloth sheet";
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

#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "data/mission_file.h"

// The actors of a mission (Cact: there from the start, Csac: made by a spawner). Layout in docs/formate.md.
namespace fcop {

// A reference to another resource, e.g. {"Cobj", 100}. type is "NULL" for an empty slot.
struct ActorSlot {
    std::string type;
    std::uint32_t number = 0;
};

struct Actor {
    std::uint32_t number = 0;
    std::uint8_t kind = 0;      // the class
    bool spawner = false;       // from Csac
    bool disabled = false;      // a spawner that waits for a script
    float east = 0, south = 0;  // position in cells
    std::vector<ActorSlot> slots;
    std::vector<std::uint8_t> fields;  // the class's own part of tACT

    // A little endian value of the class's part, 0 when it is too short.
    int i16(std::size_t offset) const;
    int i32(std::size_t offset) const;
    int u8(std::size_t offset) const { return offset < fields.size() ? fields[offset] : 0; }
};

struct ActorList {
    std::string error;
    std::vector<Actor> actors;
};

ActorList load_actors(const MissionFile& mission);

// What a class is, in a few words; nullptr for a class the engine does not know.
const char* class_name(int kind);

}  // namespace fcop

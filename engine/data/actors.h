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

// What every actor that lives in the world has at the start of its class part. Definitions, effects, triggers and
// decals keep other things there.
struct Vitals {
    std::uint32_t flags = 0;
    int hit_points = 0;
    int team = 0;
};
Vitals vitals(const Actor& actor);

// The 32 bytes that describe how a weapon fires (classes 98 and 99), in the units the program turns them into.
// docs/formate.md says which fields are proven.
struct WeaponStats {
    int type = 0;  // 10 to 12 and 14 hit at once, everything else flies
    int flags = 0;
    int ammo = 0, max_ammo = 0;
    int burst = 0;              // shots until the reload
    int reload = 0, delay = 0;  // ticks of 1/300 s
    int damage = 0;
    float radius = 0;  // of the splash, cells
    float speed = 0;   // cells per second, the top speed when it accelerates
    float accel = 0;   // cells per second squared
    float range = 0;   // cells; of a lobbed shot the gravity in cells per second squared
};
WeaponStats weapon_stats(const Actor& actor, std::size_t offset);

// A definition of class 99.
struct PlayerWeapon {
    int id = 0;
    int slot = 0;  // 0 gun, 1 heavy, 2 special
    WeaponStats normal, powered;
};
// false when the actor is not such a definition.
bool player_weapon(const Actor& actor, PlayerWeapon& out);

// What a class is, in a few words; nullptr for a class the engine does not know.
const char* class_name(int kind);

}  // namespace fcop

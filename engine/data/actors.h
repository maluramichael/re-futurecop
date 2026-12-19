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
    std::uint8_t kind = 0;  // the class
    bool spawner = false;   // from Csac
    bool disabled = false;  // a spawner that waits for a script
    // A spawner's tSAC: ticks of 1/300 s between two actors, how many live at once and how many in all.
    int spawn_every = 0, spawn_alive = 0, spawn_total = 0;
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
    int effects = 0;  // the number of its damage table (class 91)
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
    // Effect definitions where the shot ends and where it leaves, and the sound code of firing.
    int hit = 0, muzzle = 0, sound = 0;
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

// A definition of class 98, the weapon of everybody but the player. false when the actor is not one.
bool weapon_def(const Actor& actor, int& id, WeaponStats& out);

// The 16 bytes with which an actor uses such a weapon: which one, whom it shoots at and from how far.
struct GunBlock {
    int weapon = -1;
    int flags = 0;
    int mode = 0;                     // 3: only with a clear line of sight
    int target_type = 0, target = 0;  // 1: actor class, 4: team
    float cone = -1, keep = -1;       // least cosine to the facing to find, and to keep, a target
    float range = 0;                  // cells
    int interval = 0;                 // ticks of 1/300 s between two looks for a target
};
GunBlock gun_block(const Actor& actor, std::size_t offset);

// What a class is, in a few words; nullptr for a class the engine does not know.
const char* class_name(int kind);

}  // namespace fcop

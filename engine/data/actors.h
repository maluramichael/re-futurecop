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
    bool spawn_full = false;    // the first one takes the whole interval, else a random part of it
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
// Flags of an actor: it cannot be touched, radar and map leave it out (the program never changes this one), it is not
// drawn.
constexpr std::uint32_t kUntouched = 0x4, kUnlisted = 0x10, kUnseen = 0x20;
// It casts the dark octagon on the ground (program: SetModelInstance).
constexpr std::uint32_t kShadow = 0x80000;
// Its models are sorted where they are, the others half a cell nearer (program: SetModelInstance).
constexpr std::uint32_t kFlat = 0x8000;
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
    int type = 0;  // 10 to 12 hit at once, 13 is the riot shield, 14 the flamethrower, everything else flies
    int flags = 0;
    int ammo = 0, max_ammo = 0;
    int burst = 0;              // shots until the reload
    int reload = 0, delay = 0;  // ticks of 1/300 s
    int damage = 0;
    float radius = 0;  // of the splash, cells; of the riot shield its size
    // Of the riot shield: how far along each axis it looks for something to strike. Of a mine: how near one may come.
    float reach = 0;
    float speed = 0;  // cells per second, the top speed when it accelerates
    float accel = 0;  // cells per second squared
    float range = 0;  // cells; of a lobbed shot the gravity in cells per second squared
    int fuse = 0;     // of a mine or grenade, ticks
    int model = 0;    // Cobj number of the shot in flight, 0 none
    // Effect definitions where the shot ends and where it leaves, and the sound code of firing.
    int hit = 0, muzzle = 0, sound = 0;
    int kind = 0;  // of the damage, foot soldiers die by it: below 2 bullets, 8 electric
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

// What supply stations (class 32) and pick-up items (class 16) give, as bits of one mask.
enum Effect : unsigned {
    kRefillGun = 0x1,  // the ammunition of the three slots: Refill, Refill << 1, Refill << 2
    kRefillHeavy = 0x2,
    kRefillSpecial = 0x4,
    kPowerGun = 0x10,  // the boosted weapon of the three slots, for a number of shots
    kPowerHeavy = 0x20,
    kPowerSpecial = 0x40,
    kArmour = 0x20000,
    kCloak = 0x40000,    // enemies lose track of the walker for a while
    kBarrier = 0x80000,  // and nothing hurts it
};

// A supply station: it opens when the player is near and serves on the action key. In the campaign the power-ups
// are such stations too.
struct StationDef {
    unsigned effects = 0;
    float opens_at = 0;  // cells from the station, without the player's own radius
    int respawn = -1;    // ticks of 1/300 s until it serves again, negative never
    int amount = -1;     // negative fills up
    int radar = 0;       // the marker byte: icon in the low five bits, colour above
};
// false when the actor is not a station.
bool station_def(const Actor& actor, StationDef& out);

// A pick-up item: touching it takes it. Only Precinct Assault has them, its spawner puts a new one there.
struct ItemDef {
    unsigned effects = 0;
    float south = 0, up = 0, east = 0;  // half sizes of the box that picks it up, cells
    int spin = 0;                       // of 4096 per tick of 1/300 s
};
bool item_def(const Actor& actor, ItemDef& out);

// The radar and map byte of a living actor: the colour in the low five bits, the shape above. 0 is not shown.
int radar_byte(const Actor& actor);

// Whether the walker locks on to the gun of a path turret (class 20) and not to the vehicle: bit 0 or 6 of field 56.
// The original gives the gun an actor of its own then without the flags 0x20001 (InitTurretPart, 0x425530).
bool locked_by_gun(const Actor& actor);

// One of the up to eight marks of a class 35 actor: where to go.
struct Marker {
    float east = 0, south = 0;
    int colour = 0;  // as radar_byte
    int flags = 0;   // 1 an arrow at the rim of the radar, 2 on the map, 4 a blip on the radar
};
// Of the first player; empty for every other actor.
std::vector<Marker> markers(const Actor& actor);

// Only the maps of Precinct Assault have neutral turrets (class 36).
bool precinct_assault(const std::vector<Actor>& actors);

// What a class is, in a few words; nullptr for a class the engine does not know.
const char* class_name(int kind);

}  // namespace fcop

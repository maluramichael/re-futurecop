#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include "data/scene.h"
#include "sim/arcs.h"
#include "sim/effects.h"
#include "sim/player.h"
#include "sim/world.h"

// The player's three weapons, the target they lock on, everybody's shots, what those destroy and what touching
// costs. The rules are read from the original program, docs/kampf.md says which parts are the engine's own.
namespace fcop {

constexpr int kWeapons = 3;  // gun, heavy, special

// The numbers (class 99) of the three weapons the walker carries.
using Loadout = std::array<int, kWeapons>;
constexpr Loadout kStartLoadout{0, 16, 32};  // Mini-Gun, Hellfire, mortar
constexpr int kChoices = 5;                  // weapons a slot of the menu offers
// What the choice of the menu (0 to 4 per slot, menu/menu.h) stands for. The numbers do not ascend with it.
Loadout loadout(const int (&choice)[kWeapons]);

struct Weapon {
    int id = 0;
    WeaponStats stats, powered;
    int ammo = 0;
    int power = 0;  // boosted shots left; they do not use the ammunition
    int wait = 0;   // ticks of 1/300 s until it fires again
    int burst = 0;  // shots left until the reload
    // Of the flamethrower, the concussion beam and the shockwave, and the light that flies with a shell or a grenade.
    EffectDef flame, powered_flame;
    float half = 0, powered_half = 0;  // the height of the shot's model
    const WeaponStats& used() const { return power > 0 ? powered : stats; }
};

// An actor that stops shots.
constexpr std::uint32_t kNoDirectDamage = 0x80;
// Bits of an actor's flags that keep the player's lock off it.
constexpr std::uint32_t kNoTarget = 0x20005;
// Nobody looks for such an actor: a hidden one, a turret nobody owns.
constexpr std::uint32_t kNotLookedFor = 1;
// The program tests a shot of an actor only against those with this flag, or, when the gun block that fired it has the
// same flag, against everybody.
constexpr std::uint32_t kHitByActors = 0x200;

struct Body {
    std::uint32_t actor = 0;
    Bounds box = kNothing;
    float radius = 0;  // of its model (3DBB): the program sizes its effects by it, not by the box
    Vitals vitals;
    int contact = 0;       // hit points it takes from whoever it touches
    bool touches = false;  // of a class that hurts and is hurt by touching
    bool alive = true;
    bool open = false;  // an opened shell: shots pass through
    // A foot soldier dies by an animation: no longer alive, but destroyed only when Enemies says so. One that tears is
    // gone at once when it is run over, caught by a blast or hit far too hard.
    bool falls = false, tears = false;
    bool falling = false;
    int crashes = 0;  // an aircraft: so often of 16 it falls to the ground first, then it is destroyed there
    int kinds = 0;    // of the damage it took since the last shot that flew into it; 8 alone is the electric death
    int full = 0;     // hit points at the start
    int column = 0;   // of its damage table, how badly it is hurt
    int kind = 0;     // class
    int part = -1;    // a gun of a carrier (class 28) with hit points of its own; the carrier comes before its parts
    // Its further models are actors of their own in the original that hand a hit on to it (turret base and gun, pods
    // of a carrier): a shot hits it once for each it is in. apart: the mounts with hit points of their own.
    bool each_part = false;
    unsigned apart = 0;
    int group = 0;                // field 9
    int rank = 0;                 // field 11, for guns that pick the most important target
    int radar = -1;               // its radar byte once it is no longer that of its record
    Vec3 way;                     // cells per second, of the last step it was moved in
    std::uint32_t struck_by = 0;  // who hurt it last, 0 the player or a script
    Vec3 centre() const;
    // What a shot is aimed at, the original's actor+0x5c: the middle of the model box as it stands and turns, of a
    // turret the one of its gun. centre() until Enemies says otherwise.
    Vec3 middle() const { return aim ? *aim : centre(); }
    std::optional<Vec3> aim;
    // The origin of its model, of a turret of its gun: the original's actor+0x50, by which the walker locks on. The
    // walker moves before everybody else, so it goes by where they stood after the last step; nobody who came since.
    Vec3 at;
    std::optional<Vec3> stood;
};

// A body a shot is in, and how often it hits it.
struct Struck {
    Body* body;
    int times;
};

struct Shot {
    WeaponStats stats;
    std::uint32_t owner = 0;  // 0 the player, else the actor that fired
    bool all = false;         // of an actor: it hits everybody, not only those with kHitByActors
    Vec3 at;
    Vec3 way;  // unit direction of a straight shot, velocity of a lobbed one
    float speed = 0;
    int ticks = 0;
    int target = -1;      // of bodies(), for a shot that follows it; kAtPlayer for the player
    Vec3 start;           // its range counts from here
    int strength = 40;    // of the K-9 drone: what it can bite through
    bool rising = false;  // of the K-9 drone: it was too close to the ground
    // Of shells, mines and grenades.
    unsigned id = 0;     // counted over all shots, its trail and the button that sets it off go by it
    bool over = false;   // set off by the button
    int fuse = 0;        // ticks
    float gravity = 0;   // cells per second squared
    float half = 0;      // the height of its model: so far from the ground it lies
    bool armed = false;  // a mine somebody came near to
    EffectDef light;     // flies with it
};

constexpr int kAtPlayer = -2;

// How the model of a shot lies in the world: what draws it and what sits on it go by this.
Transform shot_place(const Shot& shot);

// One puff of the flamethrower. It grows as it flies and burns once, at the first touch.
struct Flame {
    Vec3 at, way;                                   // way in cells per second
    float radius = 0, grow = 0, life = 0, age = 0;  // grow in cells per second
    int damage = 0, hit = 0;
    int spent = 0;  // steps it is still seen after it has burned somebody
    std::uint32_t color = 0;
    std::uint32_t owner = 0;  // 0 the player, else the actor whose flame it is
    // Of an actor's flame: whom it aims at (0 the player), its side and where it stands.
    std::uint32_t target = 0;
    int team = 0;
    Vec3 home;
    // Where its stream began: the walls are looked for from there, not from where the gun is now.
    Vec3 gun;
};

// The flamethrower of an enemy: it goes on for a while after each shot.
struct Jet {
    std::uint32_t owner = 0;
    Vec3 from, to;
    WeaponStats stats;
    EffectDef look;
    int ticks = 0;
    std::uint32_t target = 0;  // 0 the player
    int team = 0;
};

// The concussion beam. It stays where it was fired, goes through everybody and ends at the ground or a wall.
struct Ray {
    Vec3 at, way;
    WeaponStats stats;
    EffectDef look;                     // its light: how fast its points fly, how it widens, their colours
    float age = 0;                      // seconds
    float reach = 0;                    // seconds a point of it lives, until its colours have run out
    float near_end = 0, far_end = 0;    // cells from at
    int sparks = 0;                     // steps until the wall shows the hit again
    std::vector<std::uint32_t> struck;  // each of them once
    float radius(float along) const { return look.radius + look.grow * along / look.speed; }
};

// One ring of the shockwave. It goes along with the walker.
struct Ring {
    Vec3 at;
    WeaponStats stats;
    EffectDef look;
    float radius = 0, last = 0;  // now, and where it hurt last
    float age = 0;               // seconds, below 0 until it starts
};

// The bolt of light of the gatling laser, only to look at: the hit has happened by then.
struct Tracer {
    Vec3 at, way;  // way in cells per second
    float left = 0, length = 0;
    bool powered = false;
};

// The riot shield: a ball around the walker, without a power-up only its front half.
struct Shield {
    bool on = false, powered = false;
    float radius = 0, growth = 0;  // growth per step
    int flash = 0;                 // steps it still shows that it struck
    int held = 0;                  // ticks without the button until the next press switches it
    int drain = 0;                 // ticks until it uses up ammunition by itself
    Vec3 at, ahead;
    // Points that wander over the ball. Each leaves an arc of light where it went, the powered shield strikes from
    // them.
    struct Spot {
        Vec3 way{1, 0, 0};         // ahead, up, aside
        float yaw = 0, pitch = 0;  // of way
        int wait = 0;              // ticks until it moves on
        bool charged = false;      // the powered shield may strike from here
    };
    std::array<Spot, 12> spots;
    Vec3 place(const Spot& spot) const;
};

// The shield of an actor: a gun of type 13 shoots nothing, it keeps a ball around its owner that hurts whoever of
// another side it touches.
struct Dome {
    std::uint32_t owner = 0;
    WeaponStats stats;
    int ticks = 0;  // it goes out this long after the gun last fired
    Shield ball;
};

// In front of the walker: the aiming line starts here, and the shots of a walker without arms().
Vec3 gun_point(const Player& player);

// An actor that took damage in this step.
struct Hit {
    std::uint32_t actor = 0;
    bool destroyed = false;
    std::uint32_t by = 0;  // the actor that did it, 0 the player or a script
};

// Whom an actor shoots at.
struct Mark {
    std::uint32_t actor = 0;        // 0 the player
    bool all = false;               // the shot hits everybody on its way (flag 0x200 of the gun block)
    const Vec3* at = nullptr;       // of a flamethrower: a place instead
    const Vec3* carried = nullptr;  // not aimed: a grenade with this velocity, dropped by a moving actor
    Vec3 stray{};                   // added to the unit way of a shot that is aimed
};

class Combat {
public:
    // ponytail: "tough" of the route tests, nothing they fire or bump costs health. Goes when the routes survive.
    bool spares = false;
    // Weapons that need an effect definition (the flamethrower) take it from effects. Difficulty: the player's
    // ammunition and armour grow with it (0 hard, 1 normal, 2 easy).
    explicit Combat(const Scene& scene, const Loadout& weapons = kStartLoadout, const EffectData* effects = nullptr,
                    int difficulty = kNormal);
    // One step, after the player's. Destroyed actors leave the world.
    void step(unsigned buttons, Player& player, World& world);
    // Where the two arm guns of the walker stand level in this step, the right one first, and the mount its cockpit
    // leans from: the shots leave from there with the lean, without arms() from gun_point(). radius: of the model of
    // such a gun, the flash of one that hits at once counts its size from it.
    void arms(const std::array<Vec3, 2>& guns, const Vec3& mount, float radius = 0) {
        arms_ = guns;
        mount_ = mount;
        arm_radius_ = radius;
    }
    // Toward the lock, turned in step() before anything is fired.
    const Lean& lean() const { return lean_; }
    // The arms settle by one step, before they are placed for it (program: before the triggers, 0x447329).
    void settle_arms();
    // How far each arm stands back along its axis after its heavy shot, in cells, the right one first.
    std::array<float, 2> kick() const;
    // What a station or an item gives (bits of Effect). amount < 0 fills up, else adds that much.
    void give(unsigned effects, int amount, Player& player);
    // Cheat: the armour holds 0x7FFF points and is full.
    void max_armour(Player& player);
    // As the walker comes back in Precinct Assault: full armour and ammunition, the power-ups gone.
    void rearm(Player& player);
    // An actor's shot from from.
    void shoot(std::uint32_t owner, const WeaponStats& stats, const Vec3& from, Player& player, World& world,
               const Mark& mark = {});
    // An actor that came into the world later, and one that moved.
    void add(const Actor& actor, const Bounds& box, bool falls = false, float radius = 0);
    // The guns of a carrier that take their own damage, as targets of their own. After add() of the carrier.
    void add_parts(const Scene& scene, const Actor& actor, const std::vector<Instance>& instances);
    // The animation of a falling actor is over or an aircraft has hit the ground: now it is destroyed.
    void lies(std::uint32_t actor);
    // A hidden actor takes no direct hit and is no target (flags 0x81), and loses both when it shows itself.
    void shield(std::uint32_t actor, bool on);
    // Takes a living actor out without wreck or effects. false when it has no living body.
    bool take_out(std::uint32_t actor, World& world);
    void move(std::uint32_t actor, const Vec3& by);
    void reshape(std::uint32_t actor, const Bounds& box);
    // Where an actor is aimed at (Body::middle) and where it stands (Body::at).
    void set_middle(std::uint32_t actor, const Vec3& middle, const Vec3& at);
    bool foe(const Body& body) const { return body.alive && body.vitals.team != team_; }
    // Whether nothing of the map stands between an arm the gun shoots from and what it is locked on: only then a gun
    // that hits at once hurts.
    bool clear_shot(const Player& player, const World& world) const;
    // For the mission script: the living body to change, and damage as a hit does it.
    Body* edit(std::uint32_t actor);
    void damage(std::uint32_t actor, int points, World& world);
    // Something of the world hurts the player: taken off in the next step.
    void hurt_player(int points) { owed_ += points; }
    // The actor that hurt the walker last, 0 none yet.
    std::uint32_t walker_hit_by() const { return walker_hit_by_; }
    // New hit points for an actor and its parts. false when it has no living body.
    bool set_hit_points(std::uint32_t actor, int points);
    // A destroyed actor is there again, whole and in this box.
    void revive(std::uint32_t actor, const Bounds& box);

    const Weapon& weapon(int slot) const { return weapons_[slot]; }
    const Body* target() const { return target_ < 0 || !bodies_[target_].alive ? nullptr : &bodies_[target_]; }
    const Body* body(std::uint32_t actor) const;
    const std::vector<Body>& bodies() const { return bodies_; }
    // Sorts the living bodies by where they are, for nearby(). Once a step is enough, nobody gets far in one.
    void sort();
    // Calls fn(body) for the living ones around a place, some of them twice and some that are farther away.
    template <class Fn>
    void nearby(const Vec3& at, float reach, Fn fn) const {
        const Vec3 way{reach, 0, reach};
        over({{at.x - way.x, 0, at.z - way.z}, {at.x + way.x, 0, at.z + way.z}}, [&](int tile) {
            for (const int n : tiles_[tile])
                if (bodies_[n].alive) fn(bodies_[n]);
        });
    }
    const std::vector<Shot>& shots() const { return shots_; }
    const std::vector<Flame>& flames() const { return flames_; }
    const std::vector<Tracer>& tracers() const { return tracers_; }
    const std::vector<Ray>& rays() const { return rays_; }
    const std::vector<Ring>& rings() const { return rings_; }
    // The arcs on the riot shield and its strikes.
    const std::vector<Arc>& flashes() const { return flashes_; }
    const Shield& riot_shield() const { return shield_; }
    const std::vector<Dome>& domes() const { return domes_; }
    // What fired, hit and got hurt since the last call.
    std::vector<EffectEvent> take_events();
    // Something of the world is heard at this place.
    void sound(const Vec3& at, int code) { events_.push_back({at, 0, 0, code}); }
    // The actors destroyed since the last call.
    std::vector<std::uint32_t> take_destroyed();
    // The actors that began to fall since the last call.
    std::vector<std::uint32_t> take_falling();
    // Who got hurt and which enemies fired since the last call.
    std::vector<Hit> take_hits();
    std::vector<std::uint32_t> take_fired();
    // The parts shot off since the last call, as actor and part.
    std::vector<std::pair<std::uint32_t, int>> take_lost();

private:
    // The place of an actor's first body in bodies_, its other ones follow. -1 when it has none.
    int first_of(std::uint32_t actor) const {
        const auto found = first_.find(actor);
        return found == first_.end() ? -1 : found->second;
    }
    template <class Fn>
    void each_of(std::uint32_t actor, Fn fn) {
        const int first = first_of(actor);
        for (std::size_t i = first < 0 ? bodies_.size() : first; i < bodies_.size() && bodies_[i].actor == actor; ++i)
            fn(bodies_[i]);
    }
    template <class Fn>
    static void over(const Bounds& box, Fn fn) {
        const auto tile = [](float v) { return std::clamp(static_cast<int>(v / kTile), 0, kTiles - 1); };
        for (int x = tile(box.low.x); x <= tile(box.high.x); ++x)
            for (int z = tile(-box.high.z); z <= tile(-box.low.z); ++z) fn(z * kTiles + x);
    }
    // Whom a shot meets first on its way to to: every body it is in there. first: how far along, 0 to 1.
    std::vector<Struck> in_the_way(const Shot& shot, const Vec3& to, const World& world, float& first);
    std::optional<World::Body> shot_box(const Shot& shot, const Vec3& at) const;
    bool meets_player(const Shot& shot, const Vec3& at, const Player& player) const;
    void aim(unsigned pressed, const Player& player);
    // The arm the next shot of the weapon leaves, 0 the right one, and where that arm's gun is.
    static int arm_of(const Weapon& weapon);
    Vec3 at_arm(int arm, const Player& player) const;
    void fire(const Weapon& weapon, Player& player, World& world);
    void lean_to_target(const Player& player);
    // The gun-slot weapons of their own kind, sim/combat_guns.cpp.
    void trace(const Vec3& from, const Vec3& to, bool powered);
    // The beam of an electric gun of others: the lines its effect asks for.
    void strike(const WeaponStats& stats, const Vec3& from, const Vec3& to);
    // The beam definition of that number, or null.
    const EffectDef* beam_of(int bank, int effect) const;
    // As many lines from one place to another as the look asks for.
    void bolt(const EffectDef& look, const Vec3& from, const Vec3& to);
    // The bolt of the player's electric gun.
    const EffectDef& bolt_look(const WeaponStats& stats) const;
    void chain(const Vec3& at, const WeaponStats& stats, World& world);
    void touch(Flame& flame, Player& player, World& world);
    void burn_along(Player& player, World& world);
    void burn(Player& player, World& world);
    void hold_shield(Weapon& weapon, bool held);
    void push_shield(const Player& player, World& world);
    void push_domes(Player& player, World& world);
    void wander();
    bool strike(const Vec3& at);
    void fade();
    int random();
    bool fly(Shot& shot, Player& player, World& world);
    Vec3 fall_on(Shot& shot);
    Vec3 fly_on(Shot& shot, const Player& player, const World& world);
    void strike_home(const Shot& shot, const std::vector<Struck>& struck, bool on_player, Player& player, World& world);
    // The heavy weapons of their own kind, sim/combat_heavy.cpp.
    bool shine(Ray& ray, World& world);
    void shine(World& world);
    void keep_up(Shot& shot, Vec3& next, const World& world) const;
    bool bite(Shot& shot, const std::vector<Struck>& struck, const Player& player, World& world);
    // The special weapons of their own kind, sim/combat_special.cpp.
    bool set_off();
    void split(const Shot& shot);
    bool roll(Shot& shot, Player& player, World& world);
    void show_hit(const Shot& shot);
    // The points of the model of a shot, for the effects made on it.
    ModelPoints points_of(const Shot& shot) const;
    void explode(const Shot& shot, Player& player, World& world);
    void spread(const WeaponStats& stats, const EffectDef& look, const Vec3& from);
    bool spread(Ring& ring, const Player& player, World& world);
    void spread(const Player& player, World& world);
    void touch(Player& player, World& world);
    void burst(const Vec3& at, const WeaponStats& stats, std::uint32_t owner, Player& player, World& world);
    void wound(Player& player, int points, std::uint32_t by = 0);
    // kind: the damage's, or kBlast and so on. by: the actor that did it.
    void hurt(Body& body, int damage, World& world, int kind = 0, std::uint32_t by = 0);
    void report(const Body& body, int column);

    std::array<Weapon, kWeapons> weapons_;
    std::vector<Body> bodies_;
    std::unordered_map<std::uint32_t, int> first_;
    static constexpr int kTiles = 32;
    static constexpr float kTile = 8;  // cells
    std::vector<std::vector<int>> tiles_ = std::vector<std::vector<int>>(kTiles * kTiles);
    std::vector<Shot> shots_;
    std::vector<Flame> flames_;
    std::vector<Jet> jets_;
    std::vector<Dome> domes_;
    std::vector<Tracer> tracers_;
    std::vector<Arc> flashes_;
    std::vector<Ray> rays_;
    std::vector<Ring> rings_;
    std::vector<Shot> pieces_;               // new in this step: they first fly in the next
    unsigned shots_fired_ = 0, remote_ = 0;  // the shot the button sets off, 0 none
    unsigned steps_ = 0;
    float walker_half_;   // the height of the walker
    Vec3 torn_from_;      // the middle of what of the walker hurts now, torn bodies fly away from it
    const Scene* scene_;  // for the models of the shots
    Shield shield_;
    int burning_ = 0;  // ticks the flamethrower goes on after its last shot
    EffectDef flame_;  // it burns with, and the shot it belongs to
    WeaponStats burns_;
    WeaponStats shield_stats_;
    unsigned seed_ = 1;
    std::vector<EffectEvent> events_;
    std::vector<std::uint32_t> destroyed_, falling_;
    std::vector<Hit> hits_;
    std::vector<std::uint32_t> fired_;
    std::vector<std::pair<std::uint32_t, int>> lost_;
    const EffectData* effects_;
    int target_ = -1;
    std::optional<std::array<Vec3, 2>> arms_;  // see arms()
    Vec3 mount_{};
    float arm_radius_ = 0;
    Lean lean_;
    std::array<int, 2> kick_{};  // ticks left of each arm's kick
    unsigned sparks_ = 1;        // chance of the beams, so that they do not change what the player's shots do
    unsigned crashes_ = 1;       // chance of the crashes, a death changes no shot
    int team_ = 0;
    float player_points_ = 1;
    int difficulty_;
    int player_contact_ = 0;
    int owed_ = 0;  // hit points the player loses in the next step
    std::uint32_t walker_hit_by_ = 0;
    unsigned last_ = 0;
};

}  // namespace fcop

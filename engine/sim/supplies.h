#pragma once
#include <cstdint>
#include <vector>

#include "data/scene.h"
#include "sim/combat.h"
#include "sim/player.h"

// Where armour, ammunition and boosts come from: the supply stations (class 32) and, in Precinct Assault, the items
// lying around (class 16). The rules are read from the original program, docs/kampf.md says which are not measured.
namespace fcop {

struct Station {
    enum class State { Closed, Opening, Open, Serving, Closing, Spent };
    std::uint32_t actor = 0;
    StationDef def;
    State state = State::Closed;
    int ticks = 0;  // since the state began
    Instance body;
    std::uint32_t item = 0;  // the model shown inside while it is open, 0 none
    bool has_item = false;
    float radius = 0;  // of the body, cells
};

struct Item {
    std::uint32_t actor = 0;
    ItemDef def;
    Instance body;
    int respawn = 0;  // ticks until a new one, 0 never
    int gone = -1;    // ticks until it is back, -1 it lies there, 0 gone for good
};

class Supplies {
public:
    // Takes the stations and items out of the scene, draw() shows them; so build this after World and Combat.
    explicit Supplies(Scene& scene);
    // One step, after the player's.
    void step(const Scene& scene, unsigned buttons, Player& player, Combat& combat);
    // A station has the player: it stands still until it is served.
    bool serving() const;
    // Somebody else takes the item lying there.
    void take(std::size_t item) { items_[item].gone = items_[item].respawn; }
    // The stations that began to serve since the last call.
    std::vector<std::uint32_t> take_served();
    void draw(SceneMesh& out, const Scene& scene, float time, const Camera& eye) const;

    const std::vector<Station>& stations() const { return stations_; }
    const std::vector<Item>& items() const { return items_; }

private:
    std::vector<Station> stations_;
    std::vector<Item> items_;
    std::vector<std::uint32_t> served_;
    unsigned last_ = 0;
    int ticks_ = 0;
};

}  // namespace fcop

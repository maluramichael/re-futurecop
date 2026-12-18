#pragma once
#include <vector>

#include "sim/player.h"

// Walks the player somewhere with the same buttons a player has: a way over the ground that needs no jump, then
// turn and run.
namespace fcop {

class Autopilot {
public:
    Autopilot(const World& world, float from_x, float from_z, float to_x, float to_z);
    bool found() const { return !way_.empty(); }
    // The buttons for the next step; 0 once arrived.
    unsigned buttons(const Player& player);
    bool arrived() const { return next_ >= way_.size(); }

private:
    std::vector<Vec3> way_;  // points to pass, y unused
    std::size_t next_ = 0;
};

}  // namespace fcop

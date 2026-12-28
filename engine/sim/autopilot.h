#pragma once
#include <functional>
#include <vector>

#include "sim/player.h"

// Gets the player somewhere with the same buttons a player has. It tries a player's moves (walk, jump, running jump)
// on a copy of the walker, with the real physics and against the world as it is now, and keeps those that lead there.
// Played back on the walker they do the same, as long as nothing has moved into the way.
namespace fcop {

struct Move {
    int kind = 0;     // short walk, walk, jump from standing, running jump
    int heading = 0;  // it turns there first
    Vec3 end;         // where the walker stands after it
};

// Gives one step to whoever is moved: the buttons held and the turn of mouse or stick.
using Stepper = std::function<void(unsigned buttons, int turn)>;

// The turn input that brings the heading towards wanted, at most 32 a step.
int turn_to(int heading, int wanted);
// The heading that looks from the player to (x, z).
int heading_to(const Player& player, float x, float z);

// Plays one move; player is the one the stepper moves. It ends standing still.
void perform(const Move& move, const Player& player, const Stepper& step);

// The moves that bring a walker standing at from within reach of (x, z), at any height. Empty when there is no way
// without falling hurt, water or a lift that has to run, or when from is there already.
std::vector<Move> find_way(const World& world, const Player& from, float x, float z, float reach,
                           std::size_t* tried = nullptr);

}  // namespace fcop

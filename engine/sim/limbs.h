#pragma once
#include <array>
#include <cstddef>
#include <memory>
#include <vector>

#include "data/scene.h"

// A model with a skeleton that is torn apart (debris with flag 0x10, handler 0x429910): what hangs on each bone flies
// on its own, turning about the origin of the model. Measured on the running original, docs/kampf/effekte.md.
namespace fcop {

// Program: the model is turned back to its own axes as it breaks, x to the south and z to the east, however it stood.
constexpr float kLimbHeading = 3.14159265f / 2;
constexpr float kLimbUnit = 1 / 512.0f;  // cells
constexpr std::size_t kMostLimbs = 32;   // bodies in the air at once

// Whole numbers as in the program, whose rounding takes a part of the way: places 512 to a cell, speeds 256 times that
// a tick, angles 4096 a turn.
struct Limb {
    std::array<int, 3> at{}, way{};  // along the axes of the model
    int turned = 0, spin = 0, fall = 0;
    bool flies = true;
};

struct Limbs {
    std::shared_ptr<const PosedBody> body;
    std::vector<Limb> limbs;  // as those of the body
    int floor = 0;            // a limb has landed when it is that far up from where it started
    int landed = -1;          // the first one that did
};

// One step. False when nothing of it shows any more.
bool step_limbs(Limbs& torn);
void add_limbs(SceneMesh& out, const std::vector<Limbs>& all, const Camera& eye);

}  // namespace fcop

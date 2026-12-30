#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "data/scene.h"

// Shiny faces (domes, windows, the walker's canopy). The program draws them twice: first a picture of the surroundings,
// the disc on the last page, then the face itself over it, mostly half blended (FCopLAPD.exe 0x4284b0, 0x429030).
namespace fcop {

// Texel of the disc that a corner shows. to_eye: the way from the corner to the eye, of any length, and the unit
// normal, both along the axes of the model; turn: how the model stands in the world.
std::array<std::uint8_t, 2> mirror_texel(const Vec3& to_eye, const Vec3& normal, const Transform& turn);

// A model as it stands in the world in one frame, its points and unit normals there.
struct Standing {
    const Transform& place;
    int frame;
    const std::vector<Vec3>&points, &normals;
};
// The pictures behind the shiny faces of a model.
void add_mirrors(SceneMesh& out, const Model& model, const Standing& at, const Camera& eye);

}  // namespace fcop

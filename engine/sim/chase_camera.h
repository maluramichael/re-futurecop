#pragma once
#include "gfx/camera.h"
#include "sim/player.h"

// The camera behind the player. The views and their places are read from the original program.
namespace fcop {

enum class View { Standard, Near, North, NorthNear, Sky };
constexpr int kViews = 5;
const char* view_name(View view);

class ChaseCamera {
public:
    View view = View::Standard;

    // Jumps to the player.
    void reset(const Player& player, const World& world);
    // Follows by one step; kView in buttons changes the view when it is pressed.
    void step(const Player& player, const World& world, unsigned buttons);
    Camera camera() const;

private:
    struct Aim {
        float yaw, pitch;     // of 4096 per turn, pitch down
        float height, ahead;  // of the point looked at, cells
    };
    bool north() const { return view == View::North || view == View::NorthNear; }
    Aim aim(const Player& player, int level) const;
    Vec3 eye(const Player& player, const Aim& aim) const;
    void follow_height(float y);

    Aim now_ = {};
    Vec3 at_;
    float zoom_ = 0, height_ = 0, rising_ = 0;
    int level_ = 0, blocked_ = 0;
    unsigned last_ = 0;
};

}  // namespace fcop

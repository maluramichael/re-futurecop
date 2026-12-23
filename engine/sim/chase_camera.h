#pragma once
#include "gfx/camera.h"
#include "sim/player.h"

// The camera behind the player. The views and their places are read from the original program.
namespace fcop {

// The two zone views hold only while the player stands in a camera box of the mission.
enum class View { Standard, Near, North, NorthNear, Sky, Zone, ZoneNorth };
constexpr int kViews = 7;
const char* view_name(View view);

class ChaseCamera {
public:
    View view = View::Standard;
    // The mission sets these before every step.
    bool in_zone = false;                           // a camera box holds the player
    bool recharging = false;                        // a supply station serves the player
    float centre_up = 0.37f, centre_ahead = 0.03f;  // middle of the player's model from its feet, cells
    // The place the camera cuts to: 9..16 for the running transform, 17 at a supply station. 0 none,
    // -1 none of those of the transform sees the player.
    int shot = 0;

    // Jumps to the player.
    void reset(const Player& player, const World& world);
    // Follows by one step; kView in buttons changes the view when it is pressed. While the player transforms, the
    // camera stands at one of eight places around it, taken by chance; while it recharges, close behind it.
    void step(const Player& player, const World& world, unsigned buttons);
    // The view a script asks for, a number outside the views is ignored.
    void select(int number);
    Camera camera() const;

private:
    struct Aim {
        float yaw, pitch;     // of 4096 per turn, pitch down
        float height, ahead;  // of the point looked at, cells
    };
    bool north() const { return view == View::North || view == View::NorthNear || view == View::ZoneNorth; }
    bool zone() const { return view == View::Zone || view == View::ZoneNorth; }
    bool moves_in() const { return view == View::Near || view == View::NorthNear; }
    Vec3 centre(const Player& player) const;
    Vec3 shot_eye(const Player& player, int number) const;
    Aim aim(const Player& player, int level) const;
    Vec3 eye(const Player& player, const Aim& aim) const;
    void follow_height(float y);

    Aim now_ = {};
    Vec3 at_;
    float zoom_ = 0, height_ = 0, rising_ = 0;
    int level_ = 0, blocked_ = 0;
    unsigned last_ = 0, random_ = 1;
};

}  // namespace fcop

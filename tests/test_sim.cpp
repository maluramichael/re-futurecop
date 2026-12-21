#include <windows.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <set>
#include <string>
#include <tuple>

#include "data/mission_file.h"
#include "data/scene.h"
#include "platform/controls.h"
#include "re/test.h"
#include "sim/autopilot.h"
#include "sim/chase_camera.h"
#include "sim/player.h"
#include "support.h"

using re::test::check;

namespace {

bool near_to(float a, float b, float by = 0.002f) {
    return std::abs(a - b) <= by;
}

void add_floor(fcop::Terrain& t, float west, float south, float east, float north, float height,
               std::uint8_t surface = 0) {
    fcop::GroundFace f;
    f.corners = 4;
    f.surface = surface;
    f.v[0] = {west, height, south};
    f.v[1] = {east, height, south};
    f.v[2] = {east, height, north};
    f.v[3] = {west, height, north};
    t.ground.push_back(f);
}

// A standing face from north to south at x.
void add_wall(fcop::Terrain& t, float x, float south, float north, float height) {
    fcop::GroundFace f;
    f.corners = 4;
    f.plane = 2;
    f.v[0] = {x, 0, south};
    f.v[1] = {x, 0, north};
    f.v[2] = {x, height, north};
    f.v[3] = {x, height, south};
    t.ground.push_back(f);
}

// 32x32 cells, x 0 to 32, z -32 to 0.
fcop::Terrain flat() {
    fcop::Terrain t;
    t.width = t.depth = 32;
    add_floor(t, 0, -32, 32, 0, 0);
    return t;
}

void hold(fcop::Player& p, const fcop::World& w, unsigned buttons, int steps) {
    for (int i = 0; i < steps; ++i) p.step(buttons, w);
}

// The highest point of the next steps.
float apex(fcop::Player& p, const fcop::World& w, unsigned buttons, int steps) {
    float top = p.y;
    for (int i = 0; i < steps; ++i) {
        p.step(buttons, w);
        top = std::max(top, p.y);
    }
    return top;
}

}  // namespace

RE_TEST(walker_runs_and_turns_with_the_numbers_of_the_original) {
    const fcop::Terrain t = flat();
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(4, -16, 0, w);
    p.step(fcop::kForward, w);
    check(near_to(p.x, 4 + 0x18000 / 2097152.0f, 1e-5f), "the first step is one push of 0x18000");
    // Speed after n steps is 0x40000 * (1 - 0.625^n), so it runs an eighth of a cell per step.
    hold(p, w, fcop::kForward, 39);
    // Each step adds the speed without its last 8 bits, rounded down, as the original does.
    check(near_to(p.x, 4 + 4.7887f, 0.001f) && near_to(p.z, -16), "40 steps east");
    check(near_to(p.vx, 0x40000, 1), "full speed");
    const int before = p.heading;
    p.step(fcop::kForward | fcop::kRight, w);
    check(p.heading - before == 24, "turning at full speed is slower");
    hold(p, w, 0, 40);
    check(p.vx == 0 && p.vz == 0, "it comes to a stop");
    p.step(fcop::kRight, w);
    check(p.heading - before == 24 + 32, "and turns 32 of 4096 per step when standing");

    p.place(4, -16, 0, w);
    hold(p, w, fcop::kForward | fcop::kAction, 40);
    check(near_to(p.vx, 0xA000 / 0.375f, 2), "slow walk");

    p.place(16, -16, 0, w);
    hold(p, w, fcop::kJinkRight, 20);
    check(near_to(p.x, 16) && p.z < -17, "a jink to the right of east goes south");
}

RE_TEST(walker_jumps_ducks_and_takes_fall_damage) {
    const fcop::Terrain t = flat();
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    // From standing: eight steps to gather, then a leap forward.
    p.place(4, -16, 0, w);
    p.step(fcop::kJump, w);
    hold(p, w, 0, 7);
    check(p.y == 0 && p.state == fcop::State::Windup, "still gathering after 8 steps");
    p.step(0, w);
    check(p.state == fcop::State::Air && p.y > 0, "off the ground in step 9");
    const float leap = apex(p, w, 0, 30);
    check(near_to(leap, 0.884f, 0.01f) && p.y == 0 && p.x > 5.5f, "the leap lands further east");
    check(p.health == 1, "without harm");

    // Out of a run: at once.
    p.place(4, -16, 0, w);
    hold(p, w, fcop::kForward, 20);
    p.step(fcop::kForward | fcop::kJump, w);
    check(p.state == fcop::State::Ground, "the run goes on for the step of the press");
    p.step(fcop::kForward, w);
    check(p.state == fcop::State::Air && p.y > 0, "a running jump leaves the ground with the next step");
    check(near_to(apex(p, w, fcop::kForward, 30), 0.93f, 0.01f), "running jump");

    // In front of a ledge: straight up, then over it.
    fcop::Terrain ledge = flat();
    add_floor(ledge, 6, -32, 32, 0, 1);
    add_wall(ledge, 6, -32, 0, 1);
    const fcop::World up(ledge, fcop::Scene{});
    p.place(4, -16, 0, up);
    p.y = 0;
    hold(p, up, fcop::kForward, 30);
    check(p.x < 5.75f && p.y == 0, "a ledge of one cell stops the walker");
    hold(p, up, 0, 5);
    p.step(fcop::kJump, up);
    hold(p, up, 0, 40);
    check(p.y == 1 && p.x > 6, "and a jump takes it up");

    p.place(4, -16, 0, w);
    hold(p, w, fcop::kAction | fcop::kJump | fcop::kForward, 10);
    check(p.state == fcop::State::Duck && p.x == 4, "ducking does not move");
    p.step(0, w);
    check(p.state == fcop::State::Ground, "and ends with the button");

    check(fcop::fall_damage(0x93333) == 0, "small falls are free");
    check(near_to(fcop::fall_damage(0x93333 + 0x2CCCD * 1.0f), 0.8f), "a full unit is 80 percent on normal");
    p.place(4, -16, 0, w);
    p.y = 4;
    p.step(0, w);
    check(p.state == fcop::State::Air, "no ground underneath");
    hold(p, w, 0, 40);
    check(p.y == 0 && p.health < 1 && p.health > 0.1f, "a fall of four cells costs most of the health");
}

RE_TEST(walls_and_edges_hold_the_walker) {
    fcop::Terrain t = flat();
    add_wall(t, 8, -32, 0, 2);
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(4, -16, 0, w);
    float farthest = 0;
    for (int i = 0; i < 80; ++i) {
        p.step(fcop::kForward, w);
        farthest = std::max(farthest, p.x);
    }
    check(farthest > 8 - 180 / 512.0f && farthest < 8 - 180 / 512.0f + 0.15f && p.x < farthest,
          "bounces off with its front");

    fcop::Terrain rimmed = flat();
    rimmed.border = 4;
    const fcop::World rim(rimmed, fcop::Scene{});
    p.place(16, -16, 0, rim);
    hold(p, rim, fcop::kForward, 200);
    check(p.x == 32 - 4.25f, "the edge of the map cannot be entered");

    fcop::Terrain edge;
    edge.width = edge.depth = 32;
    add_floor(edge, 0, -32, 8, 0, 1);
    add_floor(edge, 0, -32, 32, 0, 0);
    const fcop::World drop(edge, fcop::Scene{});
    p.place(4, -16, 0, drop);
    hold(p, drop, fcop::kForward | fcop::kAction, 120);
    check(p.x < 8 && p.x > 7.9f && p.y == 1, "slow walking stops at the edge");
    hold(p, drop, fcop::kForward, 60);
    check(p.x > 8 && p.y == 0, "running goes over it");
}

// The sizes and numbers below are those of the original, read from its memory step by step.
RE_TEST(body_is_a_box_of_four_corners) {
    fcop::Terrain t = flat();
    add_wall(t, 8, -32, 0, 2);
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    // Northwards along the wall the side counts, eastwards into it the front, westwards out of it the back.
    const auto touched = [&](fcop::Form form, float x, int heading) {
        p.place(x, -16, heading, w);
        p.form = form;
        p.transform = form == fcop::Form::Hover ? 1.0f : 0.0f;
        p.y = p.transform * fcop::kHoverHeight;
        p.step(0, w);
        p.step(0, w);
        return p.x != x;
    };
    for (const auto& [form, side, front, back] :
         {std::tuple{fcop::Form::Walker, 132, 180, 148}, std::tuple{fcop::Form::Hover, 165, 345, 335}}) {
        const auto at = [](int units) { return 8 - units / 512.0f; };
        check(!touched(form, at(side + 3), 3072) && touched(form, at(side - 3), 3072), "side");
        check(!touched(form, at(front + 3), 0) && touched(form, at(front - 3), 0), "front");
        check(!touched(form, at(back + 3), 2048) && touched(form, at(back - 3), 2048), "back");
    }
}

RE_TEST(a_wall_throws_the_body_back) {
    fcop::Terrain t = flat();
    add_wall(t, 8, -32, 0, 2);
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    for (const auto& [form, bounce, x] :
         {std::tuple{fcop::Form::Walker, 147456.0f, 7.6f}, std::tuple{fcop::Form::Hover, 73728.0f, 7.28f}}) {
        p.place(x, -16, 0, w);
        p.form = form;
        p.transform = form == fcop::Form::Hover ? 1.0f : 0.0f;
        p.y = p.transform * fcop::kHoverHeight;
        p.vx = 0x40000;
        p.step(0, w);
        const float u = p.vx;
        check(u > 0 && p.x + (form == fcop::Form::Hover ? 345 : 180) / 512.0f > 8, "the place is not corrected");
        p.step(0, w);
        // The speed into the wall is gone, the push is added, and the grip works on the old speed: 0x6000 of
        // 0x10000, for the hover only on this step.
        check(near_to(p.vx, -bounce - u * 0.375f, 2), "thrown back: " + std::to_string(p.vx));
    }
    // Along the wall seven eighths stay.
    p.place(8 - 130 / 512.0f, -16, 3072, w);
    p.vz = 0x40000;
    p.step(0, w);
    const float u = p.vz;
    p.step(0, w);
    check(near_to(p.vz, u * (0.875f - 0.375f), 2), "keeps 7/8 along the wall");
}

RE_TEST(a_grazed_wall_turns_the_body_along_it) {
    fcop::Terrain t = flat();
    add_wall(t, 8, -32, 0, 2);
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    for (const fcop::Form form : {fcop::Form::Walker, fcop::Form::Hover}) {
        p.place(form == fcop::Form::Walker ? 7.62f : 7.42f, -16, 3400, w);
        p.form = form;
        p.transform = form == fcop::Form::Hover ? 1.0f : 0.0f;
        p.y = p.transform * fcop::kHoverHeight;
        p.step(0, w);
        p.step(0, w);
        check(p.heading == 3392, "8 of 4096 towards north: " + std::to_string(p.heading));
    }
}

RE_TEST(walker_finishes_its_step) {
    const fcop::Terrain t = flat();
    fcop::World w(t, fcop::Scene{});
    // A run (track 8) of four frames of 4000 that stops through track 1.
    w.legs.resize(16);
    w.legs[8] = {8, 2, 0, 0, 3, 4000, 1};
    w.legs[1] = {0, 2, 0, 4, 7, 4000, 0};
    fcop::Player p;
    const auto run = [&] {
        p.place(4, -16, 0, w);
        hold(p, w, fcop::kForward, 20);
    };
    run();
    hold(p, w, fcop::kRight, 1);
    check(p.vx > 0 && std::hypot(p.vx, p.vz) > 0x3F000, "forward goes on while turning");
    int more = 1;
    for (; more < 40 && p.anim != 0 && p.anim != 15; ++more) p.step(fcop::kRight, w);
    check(more > 20 && more < 35, "to the end of the cycle and through the stopping track: " + std::to_string(more));
    hold(p, w, fcop::kRight, 20);
    check(p.vx == 0 && p.vz == 0, "then it stands");

    run();
    p.step(0, w);
    check(p.vx < 0x40000 * 0.7f && p.anim == 0, "letting go of everything stops at once");

    run();
    p.step(fcop::kBack, w);
    check(p.vx > 0x3F000 && p.anim == 8, "back waits for the cycle too");
    hold(p, w, fcop::kBack, 45);
    check(p.vx < 0, "and comes after it");
}

RE_TEST(hover_transforms_glides_and_crosses_water) {
    fcop::Terrain t = flat();
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(4, -16, 0, w);
    p.step(fcop::kTransform, w);
    hold(p, w, fcop::kForward, 51);
    check(p.form == fcop::Form::Walker && p.x == 4, "no input while transforming");
    p.step(0, w);
    check(p.form == fcop::Form::Hover && p.y == fcop::kHoverHeight, "hover after 52 steps, half a cell up");
    hold(p, w, fcop::kForward, 40);
    check(p.x > 4 + 40 * 0.125f, "faster than the walker");
    const float x = p.x;
    hold(p, w, 0, 100);
    check(p.x - x > 3, "glides on");

    fcop::Terrain lake;
    lake.width = lake.depth = 32;
    add_floor(lake, 0, -32, 6, 0, 0);
    add_floor(lake, 6, -32, 32, 0, 0, 1);
    const fcop::World water(lake, fcop::Scene{});
    p.place(4, -16, 0, water);
    hold(p, water, fcop::kForward, 40);
    check(p.transforming || p.form == fcop::Form::Hover, "water turns the walker into the hover");
    hold(p, water, 0, 60);
    check(p.form == fcop::Form::Hover && p.health == 1, "and it floats");
    p.step(0, water);
    p.step(fcop::kTransform, water);
    check(!p.transforming, "no walker on water");
}

// A ramp of 5 in 16 from x 10 to 14, flat before it and a drop behind it.
RE_TEST(hover_follows_a_slope_and_flies_off_the_crest) {
    fcop::Terrain t;
    t.width = t.depth = 32;
    add_floor(t, 0, -32, 10, 0, 0);
    add_floor(t, 10, -32, 14, 0, 0);
    t.ground.back().v[1].y = t.ground.back().v[2].y = 1.25f;
    add_floor(t, 14, -32, 32, 0, 0);
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(2, -16, 0, w);
    p.step(fcop::kTransform, w);
    hold(p, w, 0, 52);
    while (p.x < 12) p.step(fcop::kForward, w);
    check(p.state == fcop::State::Ground && near_to(p.vy / p.vx, 0.3125f, 0.01f), "up along the ramp");
    while (p.state == fcop::State::Ground && p.x < 20) p.step(fcop::kForward, w);
    check(p.x < 14.5f && p.vy > 0, "in flight over the crest");
    check(apex(p, w, fcop::kForward, 3) > 1.25f + fcop::kHoverHeight + 0.05f, "still rising behind it");
}

// Numbers measured on the running original.
RE_TEST(camera_turns_and_climbs_slowly) {
    const fcop::Terrain t = flat();
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(16, -16, 0, w);
    fcop::ChaseCamera camera;
    camera.reset(p, w);
    p.heading = 100;
    camera.step(p, w, 0);
    check(near_to(camera.camera().yaw, 90 + 10 * 360 / 4096.0f, 0.01f), "10 of 100 units in the first step");
    p.y = 1;
    for (int i = 0; i < 10; ++i) camera.step(p, w, 0);
    check(near_to(camera.camera().y, 6.75f, 0.01f), "a small rise does not move it at once");
    for (int i = 0; i < 100; ++i) camera.step(p, w, 0);
    check(camera.camera().y > 7, "but later");
}

RE_TEST(camera_stands_behind_and_changes_its_view) {
    const fcop::Terrain t = flat();
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(16, -16, 0, w);
    fcop::ChaseCamera camera;
    camera.reset(p, w);
    fcop::Camera c = camera.camera();
    check(near_to(c.yaw, 90, 0.1f) && near_to(c.pitch, -29, 0.1f), "standard: behind, 29 degrees down");
    check(near_to(c.y, 6.75f, 0.01f) && c.x < 8, "6.75 cells up, west of the player");
    check(near_to(240 / std::tan(c.fov * fcop::kDegrees / 2), 1024, 0.5f), "the focal length of the original");

    camera.in_zone = true;
    for (int view = 1; view <= fcop::kViews; ++view) {
        camera.step(p, w, fcop::kView);
        camera.step(p, w, 0);
        check(static_cast<int>(camera.view) == view % fcop::kViews, "the key walks through the views");
    }
    camera.in_zone = false;
    for (int view = 1; view <= 5; ++view) {
        camera.step(p, w, fcop::kView);
        camera.step(p, w, 0);
        check(static_cast<int>(camera.view) == view % 5, "outside a camera box the zone views are left out");
    }
    camera.view = fcop::View::North;
    for (int i = 0; i < 200; ++i) camera.step(p, w, 0);
    check(near_to(std::remainder(camera.camera().yaw, 360.0f), 0, 0.5f), "the north view looks north");

    // A wall of rock behind the player: the camera climbs.
    fcop::Terrain rock = flat();
    add_floor(rock, 0, -32, 14, 0, 5);
    const fcop::World canyon(rock, fcop::Scene{});
    p.place(16, -16, 0, canyon);
    p.y = 0;
    camera.view = fcop::View::Standard;
    camera.reset(p, canyon);
    check(camera.camera().y > 10, "higher when the ground hides the player");
}

// A wall hides the walker like the ground does, and the view rises 16 steps after the one that changed the view.
RE_TEST(camera_rises_behind_a_wall) {
    fcop::Terrain t = flat();
    add_wall(t, 12, -32, 0, 5);
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(16, -16, 0, w);
    fcop::ChaseCamera camera;
    camera.reset(p, w);
    check(camera.camera().y > 10, "starts high behind a wall");

    p.place(9, -16, 0, w);
    camera.reset(p, w);
    check(near_to(camera.camera().y, 6.75f, 0.01f), "low in the open");
    p.place(16, -16, 0, w);
    camera.step(p, w, fcop::kView);
    const float level = camera.camera().pitch;
    for (int i = 1; i <= 15; ++i) {
        camera.step(p, w, 0);
        check(camera.camera().pitch == level, "waits 15 steps after the view changed");
    }
    camera.step(p, w, 0);
    check(camera.camera().pitch != level, "and rises in the 16th");
}

// Recorded on the running original: the walker stands at the south edge of the car park of M2C, view north near. A
// wall behind it hides it from the first two places, so the camera climbs to the steepest one.
RE_TEST_DATA(camera_climbs_over_a_wall_of_the_first_mission) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\M2C");
    fcop::TileShapes shapes;
    check(mission.error.empty() && fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes), "M2C and the shapes");
    const fcop::Terrain terrain = fcop::build_terrain(mission, shapes);
    const fcop::World world(terrain, fcop::build_scene(mission, terrain));
    fcop::Player p;
    p.place(134.69f, -126.54f, 3072, world);
    fcop::ChaseCamera camera;
    camera.select(static_cast<int>(fcop::View::NorthNear));
    camera.reset(p, world);
    for (int i = 0; i < 300; ++i) camera.step(p, world, 0);
    const fcop::Camera c = camera.camera();
    check(near_to(c.y, 18.792f, 0.05f) && near_to(c.z, -128.623f, 0.05f) && near_to(c.pitch, -81.7f, 0.1f),
          "80 degrees down from 18.8 cells, as the original");
}

// Numbers measured on the running original.
RE_TEST(camera_of_a_zone_is_flat_and_ends_with_it) {
    const fcop::Terrain t = flat();
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(16, -16, 0, w);
    fcop::ChaseCamera camera;
    camera.reset(p, w);
    camera.in_zone = true;
    camera.select(5);
    for (int i = 0; i < 200; ++i) camera.step(p, w, 0);
    fcop::Camera c = camera.camera();
    check(near_to(c.pitch, -255 * 360 / 4096.0f, 0.01f), "22 degrees down");
    check(near_to(c.y, 2.713f, 0.01f) && near_to(16 - c.x, 3.817f, 0.01f), "low and close behind");

    p.heading = 1024;
    camera.select(6);
    for (int i = 0; i < 200; ++i) camera.step(p, w, 0);
    check(near_to(std::remainder(camera.camera().yaw, 360.0f), 0, 0.5f), "the second one looks north");

    camera.in_zone = false;
    camera.step(p, w, 0);
    check(camera.view == fcop::View::Standard, "leaving the box gives the standard view");
}

RE_TEST(camera_cuts_to_a_place_around_the_transform) {
    const fcop::Terrain t = flat();
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(16, -16, 3072, w);
    fcop::ChaseCamera camera;
    camera.reset(p, w);

    // The first step of a transform in the original, place 9.
    p.y = -12208 / 8192.0f;
    p.transforming = true;
    p.transform = 1280 / 65536.0f;
    camera.centre_up = 2944 / 8192.0f;
    camera.centre_ahead = 256 / 8192.0f;
    camera.shot = 9;
    camera.step(p, w, 0);
    const fcop::Camera c = camera.camera();
    check(near_to(c.pitch, -45, 0.01f) && near_to(c.y, 4.935f, 0.005f), "45 degrees down from 4.9 cells");
    check(near_to(16 - c.x, 4.298f, 0.01f) && near_to(c.z + 16 - camera.centre_ahead, 4.298f, 0.01f),
          "to the side, measured from the middle of the model");

    p.transforming = false;
    camera.step(p, w, 0);
    check(camera.shot == 0 && std::abs(camera.camera().yaw - c.yaw) < 20, "it eases back from there");

    p.y = 0;  // on the floor again, or nothing sees him
    p.transforming = true;
    p.transform = 0.5f;
    camera.step(p, w, 0);
    const int taken = camera.shot;
    check(taken >= 9 && taken <= 16, "a place is taken by chance");
    camera.step(p, w, 0);
    check(camera.shot == taken, "and held");
}

RE_TEST(keys_of_both_layouts) {
    const auto pressed = [](std::initializer_list<int> keys, bool original) {
        const std::set<int> down(keys);
        return fcop::key_buttons([&](int vk) { return down.count(vk) != 0; }, original);
    };
    check(pressed({VK_NUMPAD8, VK_NUMPAD6, 'Z'}, true) == (fcop::kForward | fcop::kRight | fcop::kJump),
          "number pad of the original");
    check(pressed({VK_NUMPAD2, VK_NUMPAD0}, true) == (fcop::kAction | fcop::kTransform),
          "action and change target transform");
    check(pressed({'W'}, true) == 0, "no W in the original layout");
    check(
        pressed({'W', 'A', VK_SPACE, VK_SHIFT}, false) == (fcop::kForward | fcop::kLeft | fcop::kJump | fcop::kAction),
        "modern layout");
    check(pressed({'F'}, false) == fcop::kTransform && pressed({'V'}, false) == fcop::kView, "transform and view");
}

// The first mission: from the start, by inputs and on its own up to the first gate.
RE_TEST_DATA(first_mission_from_the_start_to_the_first_gate) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\M2C");
    fcop::TileShapes shapes;
    check(mission.error.empty() && fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes), "M2C and the shapes");
    const fcop::Terrain terrain = fcop::build_terrain(mission, shapes);
    const fcop::Scene scene = fcop::build_scene(mission, terrain);
    const fcop::World world(terrain, scene);
    check(world.legs.size() > 41 && world.legs[8].next == 38 && world.legs[8].on_stop == 42 &&
              world.legs[41].next == 38 && world.legs[41].on_stop == 42,
          "the legs' run cycle and the track it stops through");

    const fcop::Actor* start = nullptr;
    for (const fcop::Actor& a : scene.actors)
        if (a.kind == 1 && !start) start = &a;
    check(start != nullptr, "a player actor");
    if (!start) return;
    fcop::Player p;
    p.place(start->east, -start->south, start->i16(16), world);
    check(near_to(p.x, 141.5f, 0.1f) && near_to(p.z, -132.5f, 0.1f) && p.heading == 3072, "start, facing north");
    const float x = p.x;

    hold(p, world, fcop::kForward, 10);
    check(near_to(p.x, x) && near_to(p.z, -131.46f, 0.02f), "after 10 steps: 1.04 cells north");
    hold(p, world, fcop::kForward, 30);
    check(near_to(p.z, -127.71f, 0.02f) && near_to(p.y, -0.22f, 0.02f), "after 40 steps: up the ramp");

    // The gate (Cobj 67) stands at 116.1 / -128, a vehicle in front of it.
    p.place(start->east, -start->south, start->i16(16), world);
    // The moves are tried on a copy, so playing them back ends at the same spot.
    const std::vector<fcop::Move> way = fcop::find_way(world, p, 121.5f, -128, 0.75f);
    check(!way.empty(), "a way to the gate");
    int steps = 0;
    for (const fcop::Move& move : way)
        fcop::perform(move, p, [&](unsigned buttons, int turn) {
            p.step(buttons, world, turn);
            ++steps;
        });
    check(near_to(p.x, 121.5f, 0.75f) && near_to(p.z, -128, 0.75f) && p.health == 1,
          "before the gate after " + std::to_string(steps) + " steps, at " + std::to_string(p.x) + " " +
              std::to_string(p.z));
}

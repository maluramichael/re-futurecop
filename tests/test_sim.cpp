#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "core/sim_math.h"
#include "data/mission_file.h"
#include "data/scene.h"
#include "platform/controls.h"
#include "re/test.h"
#include "sim/autopilot.h"
#include "sim/chase_camera.h"
#include "sim/ejection.h"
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

// The bits of the results on Windows, which every system has to give: a match amplifies the last one until it ends
// differently. Near the zeros of sine and cosine the turns of a spinning shot need an exact reduction of the angle.
RE_TEST(angle_functions_round_the_same_on_every_system) {
    std::uint32_t hash = 2166136261u;
    const auto add = [&](float v) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &v, sizeof(bits));
        hash = (hash ^ bits) * 16777619u;
    };
    for (int tick = 0; tick < 20000; ++tick) {
        const float a = tick * (2 * 3.14159265f * 64 / 4096);
        for (const float angle : {a, -a, a * 0.37f}) {
            add(fcop::sim_math::sin(angle));
            add(fcop::sim_math::cos(angle));
        }
        add(fcop::sim_math::atan2(static_cast<float>(tick % 141 - 70), static_cast<float>(tick % 97) - 48.5f));
        add(fcop::sim_math::hypot(tick * 0.013f, 100 - tick * 0.029f));
    }
    check(hash == 2201504760u, "hash of all results: " + std::to_string(hash));
}

// Surfaces 32 to 47 are conveyor belts: they carry who stands on them, 1: 0x400 positions a step to the east, 6: to
// the south.
RE_TEST(a_conveyor_belt_carries_the_walker) {
    for (const auto& [surface, east, south] : {std::tuple{33, 0x400, 0}, {37, 0, 0x400}}) {
        fcop::Terrain t;
        t.width = t.depth = 32;
        add_floor(t, 0, -32, 32, 0, 0, static_cast<std::uint8_t>(surface));
        const fcop::World w(t, fcop::Scene{});
        fcop::Player p;
        p.place(16, -16, 0, w);
        hold(p, w, 0, 2);  // lands and takes the surface
        const float x = p.x, z = p.z;
        hold(p, w, 0, 10);
        check(near_to(p.x - x, 10 * east / 8192.0f) && near_to(z - p.z, 10 * south / 8192.0f),
              "carried by surface " + std::to_string(surface));
    }
}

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
    check(near_to(fcop::fall_damage(0x93333 + 0x2CCCD * 1.0f, 0), 1) &&
              near_to(fcop::fall_damage(0x93333 + 0x2CCCD * 1.0f, 2), 2 / 3.0f),
          "all of it on hard, two thirds on easy");
    p.place(4, -16, 0, w);
    p.y = 4;
    p.step(0, w);
    check(p.state == fcop::State::Air, "no ground underneath");
    hold(p, w, 0, 40);
    check(p.y == 0 && p.health < 1 && p.health > 0.1f, "a fall of four cells costs most of the health");
}

// Surface 1 is water. Program: on hard the walker drowns there, else it turns into the hover.
RE_TEST(water_drowns_the_walker_on_hard_only) {
    fcop::Terrain t = flat();
    t.ground.clear();
    add_floor(t, 0, -32, 8, 0, 0, 1);
    add_floor(t, 8, -32, 32, 0, 0);
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(4, -16, 0, w);
    hold(p, w, 0, 60);
    check(p.form == fcop::Form::Hover && p.state != fcop::State::Dead, "normal: the hover");

    p = {};
    p.difficulty = 0;
    p.place(4, -16, 0, w);
    hold(p, w, 0, 30);
    check(p.form == fcop::Form::Walker && p.y < -0.5f && p.state != fcop::State::Dead, "hard: it sinks");
    hold(p, w, 0, 60);
    check(p.state == fcop::State::Dead && p.health == 0, "and drowns");

    p = {};
    p.difficulty = 0;
    p.place(7.5f, -16, 0, w);
    hold(p, w, 0, 20);
    hold(p, w, fcop::kForward, 40);
    check(p.x > 8 && p.y == 0 && p.state != fcop::State::Dead, "walked out in time");
}

// Recorded in the running original: mission 1, the walker killed where it starts.
RE_TEST(the_pilot_of_a_dead_walker_flies_toward_the_camera) {
    const fcop::World w(flat(), fcop::Scene{});
    const fcop::Vec3 seat{16, 0.7535f, -8};
    fcop::Shot pilot = fcop::eject(seat, {16, seat.y + 6.7465f, seat.z - 10.0427f}, 14);
    int steps = 0;
    fcop::Vec3 last = seat;
    for (; steps < 1000 && fcop::fly_on(pilot, w); ++steps) {
        if (steps == 0) check(std::abs(pilot.at.y - seat.y - 1555 / 8192.0f) < 0.002f, "his first step up");
        last = pilot.at;
    }
    check(steps == 111, "steps in the air: " + std::to_string(steps));
    check(std::abs(seat.z - last.z - 116328 / 8192.0f) < 0.05f && std::abs(last.y - 0.167f) < 0.1f,
          "comes down at " + std::to_string(last.z) + ", " + std::to_string(last.y));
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

// A lift rises with every floor it has, not only with the one under its middle: a deck of two boxes, whose tops are
// two triangles each, one to the south east and one to the north west of the diagonal.
RE_TEST(a_raised_deck_lifts_each_of_its_floors) {
    fcop::Model model;
    model.boxes = 3;  // the whole, then the two parts
    model.bounds = {
        {{4, 0, -4}, 0, {4, 0.5f, 2}, 0}, {{2, 0, -4}, 0, {2, 0.5f, 2}, 0}, {{6, 0, -4}, 0, {2, 0.5f, 2}, 0}};
    fcop::World w(flat(), fcop::Scene{});
    w.deck(7, model, fcop::Transform{});
    w.raise(7, 1);
    for (const auto& [x, z] : {std::pair{3.5f, -5.5f}, {0.5f, -2.5f}, {7.5f, -5.5f}, {4.5f, -2.5f}}) {
        fcop::World::Floor f;
        const bool found = w.floor(x, z, 100, f);
        check(found && f.actor == 7 && near_to(f.height, 1.5f),
              "floor at " + std::to_string(x) + " " + std::to_string(z) + ": " + std::to_string(f.height));
    }
}

// The box of the submarine of mission 4: a top at 3.4863, which the program rounds to a 32nd of a cell.
RE_TEST(a_walker_stands_on_the_top_of_a_deck_and_a_hover_floats_half_a_cell_over_it) {
    fcop::Model model;
    model.bounds = {{{0, 0.3047f, 0}, 0, {3, 0.6816f, 3}, 0}};
    fcop::World w(flat(), fcop::Scene{});
    fcop::Transform place;
    place.t = {8, 2.5f, -8};
    w.deck(7, model, place);
    fcop::Player p;
    p.place(8, -8, 0, w);
    p.step(0, w);
    check(p.on == 7 && p.y == 3.5f, "walker at " + std::to_string(p.y));
    p.start_as_hover();
    for (int i = 0; i < 10; ++i) p.step(0, w);
    check(p.on == 7 && p.y == 3.5f + fcop::kHoverHeight, "hover at " + std::to_string(p.y));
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
RE_TEST(a_hover_that_lands_hard_can_still_transform) {
    const fcop::Terrain t = flat();
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(4, -16, 0, w);
    p.start_as_hover();
    p.y = 8;
    p.state = fcop::State::Air;
    hold(p, w, 0, 90);
    check(p.health < 1 && p.state == fcop::State::Ground, "it hurts, but the hover does not stay in the landing");
    hold(p, w, fcop::kTransform, 1);
    hold(p, w, 0, 60);
    check(p.form == fcop::Form::Walker, "and turns back into the walker");
}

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

RE_TEST(camera_comes_close_while_a_station_serves) {
    const fcop::Terrain t = flat();
    const fcop::World w(t, fcop::Scene{});
    fcop::Player p;
    p.place(16, -16, 3072, w);  // north
    fcop::ChaseCamera camera;
    camera.reset(p, w);

    camera.recharging = true;
    camera.step(p, w, 0);
    const fcop::Camera c = camera.camera();
    // Preset 17 of the program: behind the player, 45 degrees down, 5.5 cells and half the middle's height up.
    const float up = 5.5f + camera.centre_up / 2;
    check(near_to(c.pitch, -45, 0.01f) && near_to(c.y, up, 0.005f) && near_to(c.x, 16, 0.01f), "behind and above");
    check(near_to(camera.centre_ahead - 16 - c.z, up - camera.centre_up, 0.01f),
          "as far south of the middle of the model as above it");

    camera.recharging = false;
    camera.step(p, w, 0);
    check(camera.shot == 0 && camera.camera().pitch < -35, "it eases back from there");
}

RE_TEST(keys_of_both_layouts) {
    const auto pressed = [](std::initializer_list<int> keys, bool original) {
        const std::set<int> down(keys);
        return fcop::key_buttons([&](int vk) { return down.count(vk) != 0; },
                                 fcop::layout_bindings(fcop::layout_of(original)));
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

namespace {

unsigned pressed_with(const fcop::Bindings& bindings, std::initializer_list<int> keys) {
    const std::set<int> down(keys);
    return fcop::key_buttons([&](int vk) { return down.count(vk) != 0; }, bindings);
}

// The value of an action by its name in futurecop.ini without key_ or pad_.
std::string& named(std::array<std::string, fcop::kActionCount>& values, const std::string& action) {
    for (std::size_t i = 0; i < fcop::kActionCount; ++i)
        if (fcop::kActionSettings[i].key == "key_" + action) return values[i];
    throw std::runtime_error("no action " + action);
}

void check_action_names() {
    const std::pair<const char*, unsigned> names[] = {{"forward", fcop::kForward},
                                                      {"back", fcop::kBack},
                                                      {"right", fcop::kRight},
                                                      {"left", fcop::kLeft},
                                                      {"jump", fcop::kJump},
                                                      {"action", fcop::kAction},
                                                      {"jink_right", fcop::kJinkRight},
                                                      {"jink_left", fcop::kJinkLeft},
                                                      {"transform", fcop::kTransform},
                                                      {"view", fcop::kView},
                                                      {"gun", fcop::kGun},
                                                      {"heavy", fcop::kHeavy},
                                                      {"special", fcop::kSpecial},
                                                      {"target", fcop::kTarget},
                                                      {"map", fcop::kMapKey}};
    check(std::size(names) == fcop::kActionCount, "all of them");
    for (const auto& [name, button] : names) {
        fcop::Settings s;
        named(s.keys, name) = "X";
        named(s.pad_buttons, name) = "LS";  // both free in the modern layout
        const fcop::Bindings own = fcop::bindings_of(s, fcop::Layout::Modern);
        check(pressed_with(own, {'X'}) == button && fcop::keys_of(own, button) == "X", std::string("key_") + name);
        check(fcop::pad_of(own, button) == "LS", std::string("pad_") + name);
    }
}

void check_own_keys() {
    fcop::Settings s;
    named(s.keys, "jump") = "f, nonsense ,Enter,F10,Escape,F1";
    fcop::Bindings own = fcop::bindings_of(s, fcop::Layout::Modern);
    check(pressed_with(own, {VK_SPACE}) == 0, "the key of the layout does nothing any more");
    check(pressed_with(own, {'F'}) == fcop::kJump && pressed_with(own, {VK_RETURN}) == fcop::kJump,
          "both new keys jump, F no longer transforms");
    check(pressed_with(own, {VK_F10, VK_ESCAPE, 0x70}) == 0, "F10, Escape and F1 cannot be used");
    check(fcop::keys_of(own, fcop::kTransform).empty(), "transform has lost its key");
    check(pressed_with(own, {'W', VK_CONTROL}) == (fcop::kForward | fcop::kGun), "the others stay");

    s = {};
    named(s.keys, "target") = "R";
    own = fcop::bindings_of(s, fcop::Layout::Original);
    check(pressed_with(own, {VK_NUMPAD2, 'R'}) == (fcop::kAction | fcop::kTransform), "the two keys together, moved");
    named(s.keys, "transform") = "T";
    own = fcop::bindings_of(s, fcop::Layout::Original);
    check(pressed_with(own, {VK_NUMPAD2, 'R'}) == (fcop::kAction | fcop::kTarget) &&
              pressed_with(own, {'T'}) == fcop::kTransform,
          "a key of its own instead");
}

re::GamepadState pad_with(unsigned buttons) {
    re::GamepadState state;
    state.present = true;
    state.buttons = static_cast<std::uint16_t>(buttons);
    return state;
}

fcop::Pad read_modern(const re::GamepadState& state) {
    return fcop::read_pad(state, fcop::layout_bindings(fcop::Layout::Modern));
}

fcop::Pad read_original(const re::GamepadState& state) {
    return fcop::read_pad(state, fcop::layout_bindings(fcop::Layout::Original));
}

void check_pad_buttons() {
    struct Numbered {
        unsigned button, modern, original;
    };
    const Numbered in_order[] = {
        {re::kPadA, fcop::kJump, fcop::kGun},
        {re::kPadB, fcop::kAction, fcop::kHeavy},
        {re::kPadX, fcop::kSpecial, fcop::kSpecial},
        {re::kPadY, fcop::kTransform, fcop::kJump},
        {re::kPadLeftShoulder, fcop::kJinkLeft, fcop::kAction},
        {re::kPadRightShoulder, fcop::kJinkRight, fcop::kTarget},
        {re::kPadBack, fcop::kView, fcop::kJinkLeft},
        {re::kPadStart, fcop::kMapKey, fcop::kJinkRight},
        {re::kPadLeftThumb, 0, fcop::kMapKey},
        {re::kPadRightThumb, fcop::kTarget, fcop::kView},
    };
    unsigned number = 0;
    for (const Numbered& n : in_order) {
        const std::string name = "button " + std::to_string(number);
        const re::GamepadState state = pad_with(n.button);
        check(fcop::raw_from_gamepad(state).buttons == 1u << number, name + " keeps its number");
        check(read_modern(state).buttons == n.modern, name + " in the modern layout");
        check(read_original(state).buttons == n.original, name + " in the original layout");
        ++number;
    }
    check(read_original(pad_with(re::kPadLeftShoulder | re::kPadRightShoulder)).buttons ==
              (fcop::kAction | fcop::kTarget | fcop::kTransform),
          "both shoulders transform in the original layout");
}

void check_pad_axes() {
    re::GamepadState state;
    state.left_x = 32767;
    state.left_y = 32767;  // up
    state.left_trigger = 255;
    fcop::RawPad raw = fcop::raw_from_gamepad(state);
    check(raw.x == 1 && raw.y == -1 && raw.z == 1 && raw.hat == -1, "right, up, left trigger, d-pad at rest");
    fcop::Pad pad = read_modern(state);
    check(pad.turn == 32 && pad.buttons == (fcop::kForward | fcop::kHeavy), "and what the walker does");
    state = {};
    state.left_x = 8191;  // just inside the dead zone of a quarter
    state.left_y = -32767;
    state.right_trigger = 255;
    raw = fcop::raw_from_gamepad(state);
    check(raw.y == 1 && raw.z == -1, "down and the right trigger");
    pad = read_modern(state);
    check(pad.turn == 0 && pad.buttons == (fcop::kBack | fcop::kGun), "the dead zone, back and gun");
}

void check_dpad() {
    const std::pair<unsigned, int> hats[] = {{re::kPadUp, 0},       {re::kPadUp | re::kPadRight, 4500},
                                             {re::kPadRight, 9000}, {re::kPadDown | re::kPadRight, 13500},
                                             {re::kPadDown, 18000}, {re::kPadDown | re::kPadLeft, 22500},
                                             {re::kPadLeft, 27000}, {re::kPadUp | re::kPadLeft, 31500}};
    for (const auto& [buttons, hat] : hats)
        check(fcop::raw_from_gamepad(pad_with(buttons)).hat == hat, "d-pad at " + std::to_string(hat));
}

}  // namespace

// The numbers winmm gave for an Xbox pad, which both layouts were made for.
RE_TEST(pad_reads_like_before) {
    check_pad_buttons();
    check_pad_axes();
    check_dpad();
    check(read_modern({}).buttons == 0 && read_modern({}).turn == 0, "no pad, nothing");
}

RE_TEST(own_bindings_replace_the_layout) {
    check_action_names();
    check_own_keys();
    fcop::Settings s;
    named(s.pad_buttons, "view") = "up";
    named(s.pad_buttons, "gun") = "A";
    named(s.pad_buttons, "map") = "Z";
    const fcop::Bindings own = fcop::bindings_of(s, fcop::Layout::Modern);
    const auto pressed = [&](unsigned buttons) { return fcop::read_pad(pad_with(buttons), own).buttons; };
    check(pressed(re::kPadUp) == fcop::kView && pressed(re::kPadBack) == 0, "the d-pad for the camera");
    check(pressed(re::kPadA) == fcop::kGun, "A fires and no longer jumps");
    check(pressed(re::kPadStart) == fcop::kMapKey, "an unknown name leaves the layout");
    re::GamepadState state;
    state.left_y = 32767;
    state.right_trigger = 255;
    check(fcop::read_pad(state, own).buttons == fcop::kForward, "the stick walks as ever, the trigger is free");

    s = {};
    named(s.pad_buttons, "transform") = "Y";
    check(fcop::read_pad(pad_with(re::kPadLeftShoulder | re::kPadRightShoulder),
                         fcop::bindings_of(s, fcop::Layout::Original))
                  .buttons == (fcop::kAction | fcop::kTarget),
          "a button of its own instead of the two shoulders");
}

RE_TEST(pad_presses_become_menu_keys) {
    struct MenuKey {
        unsigned button;
        fcop::Input::Type type;
        int vk;
    };
    const MenuKey menu_keys[] = {
        {re::kPadA, fcop::Input::Confirm, VK_RETURN},
        {re::kPadB, fcop::Input::Escape, VK_ESCAPE},
        {re::kPadUp, fcop::Input::Key, VK_UP},
        {re::kPadDown, fcop::Input::Key, VK_DOWN},
        {re::kPadLeft, fcop::Input::Key, VK_LEFT},
        {re::kPadRight, fcop::Input::Key, VK_RIGHT},
        {re::kPadLeftShoulder, fcop::Input::Key, VK_PRIOR},
        {re::kPadRightShoulder, fcop::Input::Key, VK_NEXT},
    };
    for (const MenuKey& k : menu_keys) {
        const std::vector<fcop::Input> keys = fcop::pad_menu_keys(pad_with(0), pad_with(k.button));
        check(keys.size() == 1 && keys[0].type == k.type && keys[0].key == k.vk, "key " + std::to_string(k.vk));
        check(fcop::pad_menu_keys(pad_with(k.button), pad_with(k.button)).empty(), "held: once");
        check(fcop::pad_menu_keys(pad_with(k.button), pad_with(0)).empty(), "let go: nothing");
    }
    check(fcop::pad_menu_keys(pad_with(0), pad_with(re::kPadX | re::kPadY | re::kPadStart | re::kPadBack)).empty(),
          "the other buttons do nothing");

    // B closed the menu over a mission and is still down.
    std::uint16_t spent = 0xFFFF;
    re::GamepadState now = pad_with(re::kPadB);
    fcop::drop_spent(now, spent);
    check(now.buttons == 0, "the press of the menu does nothing in the mission");
    now = pad_with(re::kPadB | re::kPadA);
    fcop::drop_spent(now, spent);
    check(now.buttons == re::kPadA, "a new button counts at once");
    now = pad_with(0);
    fcop::drop_spent(now, spent);
    now = pad_with(re::kPadB);
    fcop::drop_spent(now, spent);
    check(now.buttons == re::kPadB, "let go and pressed again, it counts");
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

namespace {

// An actor with these flags and boxes at (x, z), its feet at y, turned by heading radians.
fcop::Scene parked(float x, float z, std::uint32_t flags, std::vector<fcop::FrameBound> boxes, float heading = 0,
                   float y = 0) {
    fcop::Scene scene;
    fcop::Model model;
    model.shapes.push_back({});
    model.boxes = static_cast<int>(boxes.size());  // one frame
    model.bounds = std::move(boxes);
    scene.models.emplace(1, model);
    fcop::Actor a;
    a.number = 7;
    a.kind = 5;
    a.fields = {static_cast<std::uint8_t>(flags), static_cast<std::uint8_t>(flags >> 8), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    scene.actors = {a};
    scene.instances.push_back({1, 7, fcop::stand({x, y, z}, heading)});
    return scene;
}

// A cube of one cell standing on its place.
const fcop::FrameBound kCube{{0, 0.5f, 0}, 0.87f, {0.5f, 0.5f, 0.5f}, 0.7f};

// How the walker standing at (x, y, z), turned as the world is, gets pushed: x and z in units of a speed, n actors.
struct Push {
    float x, z;
    std::size_t n;
};
Push pushed(const fcop::World& w, float x, float y, float z) {
    fcop::World::Body b;
    b.place = fcop::stand({x, y, z}, 0);
    b.middle = {x, y + 0.37f, z};
    b.centre = {0, 0.62f, 0};
    b.half = {0.26f, 0.5f, 0.35f};
    b.ground = 0.41f;
    b.tall = 0.57f;
    fcop::World::Contact c;
    w.push(b, c);
    return {c.px, c.pz, c.actors.size()};
}
std::string at(const Push& p) {
    return std::to_string(p.x) + " " + std::to_string(p.z) + " " + std::to_string(p.n);
}
bool is(const Push& p, float x, float z) {
    return std::abs(p.x - x) < 1 && std::abs(p.z - z) < 1 && p.n == 1;
}

constexpr float kOne = 0x24000;  // one push, per axis

}  // namespace

// The rules of the contact with actors, read from the original and recorded in it (docs/steuerung.md).
RE_TEST(only_actors_with_their_flag_are_touched) {
    const fcop::Terrain t = flat();
    const fcop::World without(t, parked(10, -10, 0x2000, {kCube}));
    check(pushed(without, 10.6f, 0, -10).n == 0, "without flag 0x40");
    fcop::World w(t, parked(10, -10, 0x40, {kCube}));
    check(is(pushed(w, 10.6f, 0, -10), kOne, 0), "with it: " + at(pushed(w, 10.6f, 0, -10)));
    w.shift(7, {5, 0, 0});
    check(pushed(w, 10.6f, 0, -10).n == 0 && pushed(w, 15.6f, 0, -10).n == 1, "moves with its actor");
    w.remove(7);
    check(pushed(w, 15.6f, 0, -10).n == 0, "gone with it");
}

// Program: a shot meets every body by its boxes as the actor stands now (TestActorPair 0x450190), with or without
// the flag one runs into.
RE_TEST(a_shot_meets_a_body_where_it_has_turned_and_moved_to) {
    const fcop::Terrain t = flat();
    const fcop::Scene scene = parked(10, -10, 0, {{{0, 0.5f, 0}, 1.2f, {1, 0.5f, 0.2f}, 1.1f}});  // long east-west
    fcop::World w(t, scene);
    const auto meets = [&](float x, float z) {
        fcop::World::Body shot;
        shot.place = fcop::stand({x, 0.5f, z}, 0);
        shot.middle = {x, 0.5f, z};
        shot.half = {0.05f, 0.05f, 0.05f};
        shot.ground = shot.tall = 0.05f;
        return w.in_solid(7, shot);
    };
    check(meets(10.8f, -10) == 1 && meets(10, -10.8f) == 0, "as it stands");
    w.put(7, 1, -1, scene.models.at(1), fcop::stand({12, 0, -10}, 1.5707963f));
    check(meets(12, -10.8f) == 1 && meets(12.8f, -10) == 0 && meets(10.8f, -10) == 0, "turned and moved");
    check(pushed(w, 12, 0, -10).n == 0, "nobody runs into it");
    w.remove_part(7, -1);
    check(!meets(12, -10.8f).has_value(), "shot off");
}

RE_TEST(an_actor_pushes_along_its_own_axes) {
    const fcop::Terrain t = flat();
    const fcop::World w(t, parked(10, -10, 0x40, {kCube}));
    Push p = pushed(w, 9.4f, 0, -10);
    check(is(p, -kOne, 0), "beyond one side: " + at(p));
    p = pushed(w, 10.6f, 0, -9.4f);
    check(is(p, kOne, kOne), "off a corner: " + at(p));
    p = pushed(w, 9.8f, 0, -10.1f);
    check(is(p, -kOne / 2, -kOne / 2), "inside, half each: " + at(p));
    p = pushed(w, 9.8f, 0.7f, -10.1f);
    check(is(p, -kOne, -kOne), "from above both, in full: " + at(p));

    const fcop::World hard(t, parked(10, -10, 0x440, {kCube}));
    p = pushed(hard, 10.6f, 0, -10);
    check(is(p, 0x40000, 0), "flag 0x400: " + at(p));

    // A narrow box turned by a quarter: its long side runs along x, the push turns with it.
    const fcop::World turned(t, parked(10, -10, 0x40, {{{0, 0.5f, 0}, 0.73f, {0.5f, 0.5f, 0.2f}, 0.54f}}, 1.5707963f));
    p = pushed(turned, 10.4f, 0, -10);
    check(is(p, kOne, 0), "turned: " + at(p));
}

RE_TEST(a_rough_test_and_then_the_boxes_of_the_parts) {
    const fcop::Terrain t = flat();
    const fcop::World narrow(t, parked(10, -10, 0x40, {{{0, 0.5f, 0}, 0.87f, {0.5f, 0.5f, 0.5f}, 0.1f}}));
    check(pushed(narrow, 10.6f, 0, -10).n == 0, "the ground radius comes first");
    const fcop::World w(t, parked(10, -10, 0x40, {kCube}));
    check(pushed(w, 10.6f, 1.2f, -10).n == 0, "over it");
    // The whole, then one part to the west of the middle.
    const fcop::World parts(
        t, parked(10, -10, 0x40,
                  {{{0, 0.5f, 0}, 2, {1.5f, 0.5f, 0.5f}, 1.6f}, {{-1, 0.5f, 0}, 0.87f, {0.5f, 0.5f, 0.5f}, 0.7f}}));
    check(pushed(parts, 11, 0, -10).n == 0, "the whole alone is not touched");
    const Push p = pushed(parts, 8.4f, 0, -10);
    check(is(p, -kOne, 0), "a part is, from its own middle: " + at(p));
}

// A laser door that is switched off keeps only its two posts: the boxes go with the model (mission 6).
RE_TEST(an_exchanged_model_is_touched_with_its_own_boxes) {
    const fcop::Terrain t = flat();
    fcop::World w(t, parked(10, -10, 0x40, {kCube}));
    fcop::Model posts;
    posts.boxes = 2;  // the whole, then one part to the west
    posts.bounds = {{{0, 0.5f, 0}, 2, {1.5f, 0.5f, 0.5f}, 1.6f}, {{-1, 0.5f, 0}, 0.87f, {0.5f, 0.5f, 0.5f}, 0.7f}};
    w.exchange(7, 1, 2, posts, fcop::stand({10, 0, -10}, 0));
    check(pushed(w, 10.6f, 0, -10).n == 0, "the middle is free");
    check(pushed(w, 8.4f, 0, -10).n == 1, "the post is not");
    // Moved far: the rough test goes along (the World keeps the middle of the whole box).
    w.shift(7, {10, 0, 0});
    check(pushed(w, 18.4f, 0, -10).n == 1, "the post came along");
}

RE_TEST(the_push_of_an_actor_throws_and_turns_the_walker) {
    const fcop::Terrain t = flat();
    // Its west side at x 9.5, the walker stands into it.
    const fcop::World w(t, parked(10, -16, 0x40, {kCube}));
    for (const bool hover : {false, true}) {
        fcop::Player p;
        p.place(9.3f, -16, 1024, w);
        if (hover) p.start_as_hover();
        p.step(0, w);  // finds it
        check(p.touching().size() == 1, "touching");
        p.state = fcop::State::Ground;  // the hover floats a moment after being placed
        p.step(0, w);
        check(near_to(p.vx, hover ? -kOne / 2 : -kOne, 2000), "thrown, the hover half: " + std::to_string(p.vx));
        check(p.heading == 1016, "turns towards 0: " + std::to_string(p.heading));
    }
    // In the air half.
    fcop::Player p;
    p.place(9.3f, -16, 1024, w);
    p.step(0, w);
    p.y = 0.3f;
    p.state = fcop::State::Air;
    p.step(0, w);
    check(near_to(p.vx, -kOne / 2, 2000), "in the air: " + std::to_string(p.vx));
}

RE_TEST(walls_throw_twice_as_hard_while_an_actor_is_touched) {
    fcop::Terrain t = flat();
    add_wall(t, 8, -32, 0, 2);
    // South of the walker's way, so that it pushes north only.
    const fcop::World w(t, parked(7.3f, -16.7f, 0x40, {kCube}));
    // Already at the wall and inside the actor, the first step takes it into both.
    fcop::Player p;
    p.place(7.72f, -16, 0, w);
    p.vx = kOne;
    p.step(0, w);
    check(p.touching().size() == 1, "touching");
    p.step(0, w);
    check(p.vx < -1.9f * kOne && p.vx > -2.2f * kOne, "off the wall with twice the push: " + std::to_string(p.vx));
}

// The goal lies against the actor. The first place the search finds in its half cell is a little short of it, a later
// one is in reach and dropped: no way, and the search gives up instead of trying all 4000 places of the map.
RE_TEST(a_search_blocked_at_the_goal_gives_up) {
    const fcop::Terrain t = flat();
    const fcop::World w(t, parked(16, -16, 0x40, {kCube}));
    fcop::Player p;
    p.place(12, -16, 0, w);
    p.step(0, w);
    std::size_t tried = 0;
    check(fcop::find_way(w, p, 15.9f, -15.8f, 0.75f, &tried).empty(), "no way");
    check(tried < 2500, "given up after " + std::to_string(tried) + " places");
}

// Recorded in the original with keys and one picture a step: where the body was when the first push came, ten and
// twenty five steps later.
RE_TEST_DATA(the_contact_with_actors_as_recorded_in_the_original) {
    const std::wstring root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const fcop::MissionFile mission = fcop::load_mission(root + L"\\missions\\M2C");
    fcop::TileShapes shapes;
    check(mission.error.empty() && fcop::load_tile_shapes(root + L"\\FCopLAPD.exe", shapes), "M2C and the shapes");
    const fcop::Terrain terrain = fcop::build_terrain(mission, shapes);
    fcop::Scene scene = fcop::build_scene(mission, terrain);
    // The parked vehicle 71 has no flag 0x40: recorded once as it is, once with the flag set in the running game.
    const auto run = [&](const char* what, bool flag, float x, float z, float y, int heading, bool hover,
                         std::initializer_list<std::tuple<int, float, float>> recorded, float slide = 0) {
        for (fcop::Actor& a : scene.actors)
            if (a.number == 71)
                a.fields[0] = static_cast<std::uint8_t>(flag ? a.fields[0] | 0x40 : a.fields[0] & ~0x40);
        const fcop::World w(terrain, scene);
        fcop::Player p;
        p.place(x, z, heading, w);
        p.y = y;
        p.vx = slide;
        if (hover) {
            p.form = fcop::Form::Hover;
            p.transform = 1;
            p.legs.centre = {0, 88 / 512.0f, -168 / 512.0f};  // the legs box of the pose the mission sets
        }
        int step = 0;
        for (const auto& [until, east, north] : recorded) {
            for (; step < until; ++step) p.step(fcop::kForward, w);
            const float off = std::hypot(p.x - east, p.z - north);
            check(off < 0.1f, std::string(what) + ", step " + std::to_string(until) + ": " + std::to_string(off) +
                                  " off at " + std::to_string(p.x) + " " + std::to_string(p.z));
        }
    };
    run("walker into generator 57", false, 101.391f, -122.841f, 1.5f, 3072, false,
        {{21, 101.391f, -120.662f}, {31, 101.832f, -120.819f}});
    run("walker into turret 217", false, 119.459f, -125, -1.5f, 1024, false,
        {{15, 119.459f, -126.666f}, {25, 120.319f, -126.836f}, {40, 120.602f, -128.585f}});
    run("walker through a parked vehicle", false, 99.654f, -93.841f, 0, 3072, false, {{21, 99.654f, -91.423f}});
    run("walker into a parked vehicle", true, 103.471f, -84.618f, 0, 3072, false,
        {{8, 103.471f, -83.822f}, {18, 103.997f, -83.319f}, {33, 103.884f, -82.404f}});
    run("hover into generator 57", false, 101.55f, -123, 2, 3072, true,
        {{29, 101.55f, -119.426f}, {39, 101.391f, -119.085f}, {54, 101.32f, -118.576f}});
    // Here the recorded hover still slid east from the run before when the key went down.
    run("hover into turret 217", false, 119.905f, -124, -1, 1024, true,
        {{24, 119.97f, -126.635f}, {34, 119.985f, -126.416f}, {49, 120.093f, -126.414f}}, 10470);
}

#include <cmath>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "data/effects.h"
#include "data/mission_file.h"
#include "data/scene.h"
#include "data/terrain.h"
#include "re/test.h"
#include "sim/combat_math.h"
#include "sim/effects.h"
#include "sim/limbs.h"
#include "sim/player.h"
#include "support.h"

using re::test::check;

namespace {

// A soldier of mission 1 that the walker runs over in the running original (oracle step fragments, actor 612 torn in
// frame 60): the way, the fall and the spin of its twelve limbs as they start.
constexpr int kTorn[12][5] = {{-300, 296, -1, 1288, 0},   {-418, 545, 14, 1408, 74},   {-416, 555, -252, 1472, 80},
                              {-295, 560, 63, 1328, -45}, {-189, 439, 41, 1432, 67},   {-139, 294, -43, 1376, 19},
                              {-49, 613, 82, 1280, 100},  {-376, 414, 142, 1520, 57},  {-400, 596, 312, 1360, 104},
                              {-286, 436, 83, 1480, -18}, {-226, 286, -12, 1336, -39}, {-122, 388, 302, 1432, 49}};
constexpr int kTornFloor = -340;

fcop::Limbs torn_soldier() {
    fcop::Limbs torn;
    torn.floor = kTornFloor;
    for (const int(&row)[5] : kTorn) {
        fcop::Limb l;
        l.way = {row[0], row[1], row[2]};
        l.fall = row[3];
        l.spin = row[4];
        torn.limbs.push_back(l);
    }
    return torn;
}

}  // namespace

// The same limbs 30 steps later in the recording: place, speed upward and turn.
RE_TEST(limbs_fly_step_by_step_as_in_the_original) {
    fcop::Limbs torn = torn_soldier();
    for (int n = 0; n < 30; ++n) check(fcop::step_limbs(torn), "in the air at step " + std::to_string(n));
    constexpr int kLater[12][5] = {
        {-300, -333, -30, -934, 0},  {-420, -143, 0, -775, 270},    {-390, -163, -240, -825, 300},
        {-300, -99, 30, -700, -180}, {-180, -257, 30, -911, 240},   {-150, -364, -60, -996, 60},
        {-60, -23, 60, -587, 360},   {-360, -330, 120, -1026, 210}, {-390, -80, 270, -694, 390},
        {-270, -289, 60, -974, -90}, {-240, -356, -30, -974, -150}, {-120, -305, 270, -962, 180}};
    for (std::size_t i = 0; i < 12; ++i) {
        const fcop::Limb& l = torn.limbs[i];
        const int now[5] = {l.at[0], l.at[1], l.at[2], l.way[1], l.turned};
        for (int k = 0; k < 5; ++k)
            check(now[k] == kLater[i][k], "limb " + std::to_string(i) + " value " + std::to_string(k) + ": " +
                                              std::to_string(now[k]) + " instead of " + std::to_string(kLater[i][k]));
    }
    // In the next step the sixth and the eleventh land together, and nothing is left to see.
    check(!fcop::step_limbs(torn), "two that land take each other away");
}

RE_TEST(the_first_limb_to_land_takes_the_others_away) {
    fcop::Limbs torn = torn_soldier();
    torn.limbs[3].fall = 6000;
    int steps = 0;
    while (torn.landed < 0 && fcop::step_limbs(torn)) ++steps;
    check(torn.landed == 3 && steps < 30, "it lands first, after " + std::to_string(steps));
    auto body = std::make_shared<fcop::PosedBody>();
    fcop::PosedLimb::Face face;
    face.posed.face.corners = 3;
    face.posed.face.page = 2;
    for (int i = 0; i < 12; ++i) body->limbs.push_back({{}, {face}});
    torn.body = body;
    const auto drawn = [&] {
        fcop::SceneMesh mesh;
        fcop::add_limbs(mesh, {torn}, {});
        return mesh.pages[2].solid.size();
    };
    check(drawn() == 3, "it alone shows");
    torn.landed = -1;
    check(drawn() == 12 * 3, "before all of them");
    torn.landed = 3;
    bool shows = true;
    for (int n = 0; n < 60 && shows; ++n) shows = fcop::step_limbs(torn);
    check(!shows, "until the next one lands");
}

// Two soldiers the walker tore in one step of that recording. The first was in reach of the cockpit only, the second in
// that of the legs. What all limbs of one have in common is the way the walker gave him, 400 units long.
RE_TEST(a_torn_soldier_flies_from_what_touched_him) {
    fcop::Player player;
    player.x = 1129260 / 8192.0f;
    player.z = -1020235 / 8192.0f;
    player.heading = 3072;
    constexpr struct {
        float middle[3], given[3];  // x south, y up, z east
    } kSoldiers[] = {{{1015680, 2720, 1129213}, {-282.1f, -286.8f, -1.6f}},
                     {{1019318, 2480, 1130417}, {-184.9f, -151.7f, 320.6f}}};
    for (const auto& [middle, given] : kSoldiers) {
        using namespace fcop::combat_math;
        fcop::World::Body soldier;
        soldier.place.t = soldier.middle = {middle[2] / 8192, middle[1] / 8192, -middle[0] / 8192};
        soldier.half = {0.1f, 0.33f, 0.1f};
        soldier.ground = 0.15f;
        soldier.tall = 0.33f;
        const float along = dot(unit(soldier.middle - player.touching_middle(soldier)),
                                unit(fcop::Vec3{given[2], given[1], -given[0]}));
        check(along > 0.999f, "as in the recording: " + std::to_string(along));
    }
}

namespace {

// That soldier as he dies in the recording, and what an event of his death says.
struct Death {
    fcop::EffectData data;
    fcop::EffectEvent event;  // without a body when something is missing

    explicit Death(const std::string& game_dir) {
        const std::wstring root = fcop::test::wide(game_dir) + L"\\FCopLAPD\\";
        fcop::TileShapes shapes{};
        if (!fcop::load_tile_shapes(root + L"FCopLAPD.exe", shapes)) return;
        const fcop::MissionFile file = fcop::load_mission(root + L"missions\\M2C");
        data = fcop::load_effects(fcop::load_mission(root + L"missions\\GlblData"), file);
        fcop::Scene scene = fcop::build_scene(file, fcop::build_terrain(file, shapes));
        event.actor = 182;  // the same model
        event.column = fcop::kTorn;
        for (fcop::Instance& i : scene.instances)
            if (i.actor == event.actor) i.still = 60;
        // From the middle of the cockpit, which touched him (the walker at 1020235, 0, 1129260 looks north, the cockpit
        // is 64 ahead and 389 up, 512 a cell), to that of the soldier: x south, z east there.
        constexpr float kFrom[3] = {1019211, 6224, 1129260}, kTo[3] = {1015680, 2720, 1129213};
        event.away = fcop::combat_math::unit({kTo[2] - kFrom[2], kTo[1] - kFrom[1], kFrom[0] - kTo[0]});
        const std::vector<fcop::EffectEvent> parts = fcop::by_part(scene, event, 0);
        if (parts.size() == 1) event = parts[0];
    }
    bool whole() const {
        const bool is = event.body && event.body->limbs.size() == std::size(kTorn);
        check(is, "twelve limbs");
        return is;
    }
};

}  // namespace

RE_TEST_DATA(a_torn_soldier_leaves_along_his_joints) {
    const Death death(game_dir);
    if (!death.whole()) return;
    const fcop::PosedBody& body = *death.event.body;
    std::size_t faces = 0;
    for (const fcop::PosedLimb& limb : body.limbs) faces += limb.faces.size();
    check(faces == 72, "of 76 faces four reach over a joint: " + std::to_string(faces));
    check(std::lround(body.middle * -1024) == kTornFloor, "twice as deep as the middle of the model is high");

    // Without what the walker gives it (400 units) every limb of the recording leaves along the line from the origin
    // of the model to its joint, upwards, at the speed of the definition.
    const fcop::EffectDef& def = death.data.defs[0].at(91);
    for (std::size_t i = 0; i < 12; ++i) {
        using namespace fcop::combat_math;
        const fcop::Vec3 joint = body.limbs[i].joint;
        const fcop::Vec3 own = fcop::Vec3{static_cast<float>(kTorn[i][2]), static_cast<float>(kTorn[i][1]),
                                          static_cast<float>(-kTorn[i][0])} -
                               death.event.away * 400;
        const fcop::Vec3 out = unit({joint.z, std::abs(joint.y), -joint.x});
        const float speed = length(own) * fcop::kDebrisSpeed;
        check(dot(unit(own), out) > 0.99f,
              "limb " + std::to_string(i) + " leaves along its joint: " + std::to_string(dot(unit(own), out)));
        check(speed > def.speed * 0.98f && speed < (def.speed + def.debris.spread) * 1.02f,
              "limb " + std::to_string(i) + " speed " + std::to_string(speed));
    }
}

// Program (DebrisEffectHandler 0x4384c0): debris with flag 0x10 tears what has a skeleton, everything else flies as
// its faces.
RE_TEST_DATA(a_torn_soldier_flies_apart_limb_by_limb) {
    const Death death(game_dir);
    if (!death.whole()) return;
    for (const auto& [bank, id] : {std::pair{0, 91}, {0, 99}, {1, 8}})
        check(death.data.defs[bank].at(id).debris.limbs, "effect " + std::to_string(id));
    check(!death.data.defs[0].at(10).debris.limbs, "a turret flies as faces");

    fcop::Effects effects(death.data);
    effects.play(death.event);
    check(effects.limbs().size() == 1 && effects.pieces().empty(), "in limbs, not in faces");
    if (effects.limbs().empty()) return;
    check(effects.limbs()[0].floor == kTornFloor, "floor " + std::to_string(effects.limbs()[0].floor));
    float along = 0;
    for (const fcop::Limb& l : effects.limbs()[0].limbs) {
        check(l.fall >= 1280 && l.fall <= 1528, "fall " + std::to_string(l.fall));
        along += -l.way[0] * death.event.away.z + l.way[2] * death.event.away.x;
    }
    check(along / 12 > 100, "away from the walker: " + std::to_string(along / 12));
    fcop::SceneMesh mesh;
    fcop::add_limbs(mesh, effects.limbs(), {});
    std::size_t corners = 0;
    for (const fcop::TerrainMesh& page : mesh.pages) corners += page.solid.size() + page.translucent.size();
    check(corners >= 72 * 3 && corners <= 72 * 6, "every face once: " + std::to_string(corners));
    for (int n = 0; n < 100; ++n) effects.step();
    check(effects.limbs().empty(), "gone within three seconds");
}

RE_TEST_DATA(what_has_no_skeleton_flies_in_faces) {
    Death death(game_dir);
    if (!death.whole()) return;
    auto stiff = std::make_shared<fcop::PosedBody>(*death.event.body);
    stiff->limbs.clear();
    death.event.body = stiff;
    fcop::Effects effects(death.data);
    effects.play(death.event);
    check(effects.limbs().empty() && !effects.pieces().empty(), "in faces, not in limbs");
}

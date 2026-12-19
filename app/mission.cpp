#include "mission.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/background.h"
#include "data/mission_file.h"
#include "platform/controls.h"

namespace {

constexpr int kPlayerClass = 1;
constexpr std::size_t kYaw = 16;   // field of the player actor
constexpr int kStepMs = 80;        // 8 ticks of 1/300 s are 80/3 ms
constexpr int kRespawnSteps = 75;  // two seconds
constexpr std::size_t kLegsTransform = 12;
constexpr float kEarshot = 24;  // vermutet: cells, farther sounds are not played

// ponytail: plain diamonds for the target and the shots in flight until the HUD and the shot models come.
void diamond(fcop::SceneMesh& out, const fcop::Vec3& at, float size, std::uint32_t color) {
    std::vector<fcop::TerrainVertex>& list = out.pages[fcop::kTexturePages].solid;
    for (int face = 0; face < 8; ++face) {
        const float x = (face & 1) ? size : -size, y = (face & 2) ? size : -size, z = (face & 4) ? size : -size;
        list.push_back({at.x + x, at.y, at.z, color, 0, 0});
        list.push_back({at.x, at.y + y * 2, at.z, color, 0, 0});
        list.push_back({at.x, at.y, at.z + z, color, 0, 0});
    }
}

}  // namespace

std::wstring load_level(const fcop::GameData& game, const std::wstring& name, Level& out) {
    const std::wstring path = game.root + L"\\missions\\" + name;
    const fcop::MissionFile mission = fcop::load_mission(path);
    if (!mission.error.empty()) return L"Cannot read " + path;
    fcop::TileShapes shapes;
    const std::wstring program = game.root + L"\\FCopLAPD.exe";
    if (!fcop::load_tile_shapes(program, shapes)) return L"Cannot read the face shapes from " + program;
    out.terrain = fcop::build_terrain(mission, shapes);
    if (!out.terrain.error.empty())
        return path + L": " + std::wstring(out.terrain.error.begin(), out.terrain.error.end());
    out.scene = fcop::build_scene(mission, out.terrain);
    if (!out.scene.error.empty()) return path + L": " + std::wstring(out.scene.error.begin(), out.scene.error.end());
    const std::wstring global_path = game.root + L"\\missions\\GlblData";
    const fcop::MissionFile global = fcop::load_mission(global_path);
    if (!global.error.empty()) return L"Cannot read " + global_path;
    out.effects = fcop::load_effects(global, mission);
    if (!out.effects.error.empty())
        return path + L": " + std::wstring(out.effects.error.begin(), out.effects.error.end());
    return {};
}

bool Mission::has_player(const Level& level) {
    for (const fcop::Actor& a : level.scene.actors)
        if (a.kind == kPlayerClass) return true;
    return false;
}

Mission::Mission(fcop::Window& window, Level level, bool original_controls, Say say)
    : window_(window),
      level_(std::move(level)),
      voices_(fcop::background_mode()),
      original_(original_controls),
      say_(say) {
    // The first player actor is the one of a single player game; neither is drawn where the file puts it.
    std::vector<std::uint32_t> players;
    for (const fcop::Actor& a : level_.scene.actors)
        if (a.kind == kPlayerClass) {
            if (players.empty()) actor_ = a;
            players.push_back(a.number);
        }
    auto& instances = level_.scene.instances;
    instances.erase(std::remove_if(instances.begin(), instances.end(),
                                   [&](const fcop::Instance& i) {
                                       return std::find(players.begin(), players.end(), i.actor) != players.end();
                                   }),
                    instances.end());
    fresh_ = level_.scene;
    view_ = std::make_unique<fcop::TerrainView>(window_.device(), level_.terrain);
    view_->set_sprites(level_.effects.sprites);
    start();
    animate();
    window_.set_scene(
        [this](int width, int height) { return view_->draw(width, height, camera_.camera(), &still_, &moving_); });
}

Mission::~Mission() {
    window_.set_scene({});
}

// Everything as the mission begins: at first and after a death.
void Mission::start() {
    level_.scene = fresh_;
    world_ = std::make_unique<fcop::World>(level_.terrain, level_.scene);
    enemies_ = std::make_unique<fcop::Enemies>(level_.scene);
    combat_ = std::make_unique<fcop::Combat>(level_.scene);
    // ponytail: the world's boxes stand still, so what drives away leaves none behind and stops nobody.
    for (const fcop::Enemy& e : enemies_->all())
        if (e.path && e.speed > 0) world_->remove(e.actor);
    effects_ = std::make_unique<fcop::Effects>(level_.effects);
    player_ = fcop::Player{};
    player_.place(actor_.east, -actor_.south, actor_.i16(kYaw), *world_);
    camera_.reset(player_, *world_);
    destroyed_ = true;
    dead_ = 0;
}

// The other actors as time goes on, and the player in its pose.
void Mission::animate() {
    const float time = ticks_ / 300.0f;
    fcop::animate_terrain(level_.terrain, time);
    if (destroyed_) still_ = fcop::scene_mesh(level_.scene, false, 0, camera_.camera());
    destroyed_ = false;
    enemies_->pose(level_.scene);
    moving_ = fcop::scene_mesh(level_.scene, true, time, camera_.camera());
    if (const fcop::Body* target = combat_->target()) {
        const fcop::Vec3 centre = target->centre();
        diamond(moving_, {centre.x, target->box.high.y + 0.5f, centre.z}, 0.15f, 0xFFFFE000);
    }
    for (const fcop::Shot& shot : combat_->shots()) diamond(moving_, shot.at, 0.08f, 0xFFFF6000);
    fcop::add_particles(moving_, *effects_, camera_.camera());
    const auto slot = [&](std::size_t n) -> const fcop::Model* {
        if (n >= actor_.slots.size() || actor_.slots[n].type != "Cobj") return nullptr;
        const auto found = level_.scene.models.find(actor_.slots[n].number);
        return found == level_.scene.models.end() ? nullptr : &found->second;
    };
    const fcop::Model *legs = slot(0), *cockpit = slot(2);
    if (!legs) return;
    // Walking: the track of the state. Transforming: along the transform track, the hover is its last frame.
    int legs_frame = fcop::frame_at(*legs, player_.anim, player_.anim_ticks / 300.0f);
    if (player_.transform > 0 && kLegsTransform < legs->tracks.size()) {
        const fcop::Track& t = legs->tracks[kLegsTransform];
        legs_frame = t.from + static_cast<int>((t.to - t.from) * player_.transform);
    }
    const int cockpit_frame = cockpit ? static_cast<int>((cockpit->frames - 1) * player_.transform) : 0;
    constexpr float kRadian = 2 * 3.14159265f / fcop::kTurn;
    const int from_north = player_.heading + fcop::kTurn / 4;  // as models are turned
    const float heading = static_cast<float>(from_north) * kRadian;
    const fcop::Transform place = fcop::stand({player_.x, player_.y, player_.z}, heading);
    for (const fcop::Part& part : fcop::walker_parts(level_.scene, actor_, place, heading, legs_frame, cockpit_frame))
        fcop::add_frame(moving_, level_.scene.models.at(part.model), part.place, part.frame, time, camera_.camera());
}

void Mission::step(unsigned buttons, int turn) {
    ticks_ += fcop::kStepTicks;
    const fcop::Form form = player_.form;
    const float health = player_.health;
    const fcop::View view = camera_.view;
    player_.step(buttons, *world_, turn);
    enemies_->step(level_.scene, *combat_, player_, *world_);
    combat_->step(buttons, player_, *world_);
    effects_->step();
    for (const fcop::EffectEvent& event : combat_->take_events()) effects_->play(event);
    for (const fcop::SoundStart& s : effects_->take_sounds()) {
        say_("sound " + std::to_string(s.code) + " wave " + std::to_string(s.wave));
        const auto wave = level_.effects.waves.find(s.wave);
        if (wave != level_.effects.waves.end() && std::hypot(s.at.x - player_.x, s.at.z - player_.z) < kEarshot)
            voices_.play(wave->second, s.wave, s.most);
    }
    for (const std::uint32_t gone : combat_->take_destroyed()) {
        fcop::leave_wreck(level_.scene, gone);
        destroyed_ = true;
        say_("destroyed actor " + std::to_string(gone));
    }
    camera_.step(player_, *world_, buttons);
    if (player_.form != form) say_(player_.form == fcop::Form::Hover ? "hover" : "walker");
    if (camera_.view != view) say_(std::string("camera ") + fcop::view_name(camera_.view));
    if (player_.health < health) say_("damage, health " + std::to_string(static_cast<int>(player_.health * 100)) + "%");
    // Armour at zero: the mission begins again, there are no checkpoints.
    if (player_.state == fcop::State::Dead && ++dead_ > kRespawnSteps) {
        start();
        say_("mission restarted");
    }
}

void Mission::update(int ms, const std::vector<fcop::Input>& inputs, bool devices) {
    for (const fcop::Input& in : inputs) {
        if (in.type == fcop::Input::Press) {
            dragging_ = true;
            drag_from_ = in.x;
        } else if (in.type == fcop::Input::Release) {
            dragging_ = false;
        } else if (in.type == fcop::Input::Move && dragging_) {
            // Dragging sideways turns: a full picture width is about half a turn.
            drag_ += (in.x - drag_from_) * 3;
            drag_from_ = in.x;
        }
    }
    unsigned buttons = 0;
    int stick = 0;
    if (devices) {
        buttons = fcop::key_buttons([this](int vk) { return window_.held(vk); }, original_);
        const fcop::Pad pad = fcop::read_pad(original_);
        buttons |= pad.buttons;
        stick = pad.turn;
    }
    // Fixed steps; after a stall the game slows down instead of jumping.
    ms_left_ = std::min(ms_left_ + ms * 3, 5 * kStepMs);
    bool moved = false;
    while (ms_left_ >= kStepMs) {
        ms_left_ -= kStepMs;
        const int turn = stick + std::clamp(drag_, -32, 32);
        drag_ -= std::clamp(drag_, -32, 32);
        step(buttons, turn);
        moved = true;
    }
    if (moved) animate();
}

void Mission::hold(unsigned buttons, int steps) {
    for (int i = 0; i < steps; ++i) step(buttons, 0);
    animate();
}

bool Mission::walk_to(float x, float z) {
    fcop::Autopilot pilot(*world_, player_.x, player_.z, x, z);
    for (int i = 0; pilot.found() && !pilot.arrived() && i < 20000; ++i) step(pilot.buttons(player_), 0);
    // Coming to a stop.
    for (int i = 0; i < 30; ++i) step(0, 0);
    animate();
    return pilot.found() && pilot.arrived();
}

std::string Mission::where() const {
    char line[160];
    std::snprintf(line, sizeof(line), "at %.2f %.2f %.2f heading %d %s ammo %d %d %d", player_.x, player_.y, player_.z,
                  player_.heading, player_.form == fcop::Form::Hover ? "hover" : "walker", combat_->weapon(0).ammo,
                  combat_->weapon(1).ammo, combat_->weapon(2).ammo);
    std::string out = line;
    const fcop::Camera c = camera_.camera();
    std::snprintf(line, sizeof(line), " camera %.3f %.3f %.3f %.1f %.1f %s", c.x, c.y, c.z, c.yaw, c.pitch,
                  fcop::view_name(camera_.view));
    out += line;
    std::snprintf(line, sizeof(line), " health %d", static_cast<int>(player_.health * 100));
    out += line;
    if (const fcop::Body* target = combat_->target())
        out += " target " + std::to_string(target->actor) + " hp " + std::to_string(target->vitals.hit_points);
    return out;
}

#include "mission.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include "core/background.h"
#include "data/mission_file.h"
#include "data/music.h"
#include "platform/controls.h"
#include "sim/combat_math.h"
#include "sim/ejection.h"
#include "sim/gun_view.h"

namespace {

constexpr int kPlayerClass = 1;
constexpr std::size_t kYaw = 16;    // field of the player actor
constexpr int kStepMs = 80;         // 8 ticks of 1/300 s are 80/3 ms
constexpr int kRespawnSteps = 113;  // three seconds (program: UpdateScreenFlash 0x4075b0, 900 ticks)
// The white flash of a teleporter and what a step takes from it (program, and seen so in the original).
constexpr int kFlash = 300, kFlashFade = 12;
// Program: in Precinct Assault the walker comes back 1200 ticks after its death.
constexpr int kWalkerBackSteps = 150;
constexpr int kWalkerLost = 0x41;  // program: the sound of a walker lost in Precinct Assault
constexpr int kWalkerDown = 0x18;  // and in Crime War (WarnPlayer 0x405bf0)
constexpr std::size_t kLegsTransform = 12;
constexpr std::size_t kPilot = 5;       // slot of the player
constexpr float kActorEarshot = 17;     // cells: the original ends an actor's sound beyond that
constexpr std::size_t kActorLoops = 7;  // and the walker's
constexpr float kEarshot = 24;          // vermutet: cells, farther sounds are not played
constexpr float kArrived = 0.75f;       // cells: goto is there
constexpr float kPassed = 1.2f;         // and a hover past it
constexpr float kDrive = 0x92147;       // the most a hover does, as Player::vx
constexpr int kPatience = 3000;         // steps for a drive or a fight
constexpr int kSiege = 12000;           // steps for one actor to fall, a boss may dive out of reach for a while
constexpr float kMortarFrom = 5;        // cells, nearer the own blast reaches
constexpr float kRocketsFrom = 3;
constexpr float kFarthest = 20;    // clear looks this far
constexpr float kReach = 12;       // the lock goes no further
constexpr int kWorthRockets = 40;  // hit points

constexpr float kRadian = 2 * 3.14159265f / fcop::kTurn;
// The map scrolls up to 512 of these a tick, four position units of 8192 a cell each.
constexpr int kScrollTop = 512;
// What the map shows beyond the area that can be entered: its middle stays this far inside.
constexpr float kMapInsideEast = 14, kMapInsideSouth = 10;

// A box in a model's space as the map shows it. The front of a model is its z.
fcop::hud::Footprint footprint(const fcop::Vec3& centre, const fcop::Vec3& half, const fcop::Transform& place) {
    const fcop::Vec3 middle = fcop::apply(place, centre);
    return {middle.x, -middle.z, half.x, half.z};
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
    if (!fcop::hud::load_art(global, out.art)) return L"Cannot read the displays from " + global_path;
    if (!fcop::load_result_texts(program, out.art.result) && fcop::precinct_assault(out.scene.actors))
        return L"Cannot read the words of the result screen from " + program;
    out.name = name;
    out.speech = fcop::load_speech(mission);
    fcop::music_wav(mission, out.music);
    out.scripts = fcop::load_scripts(mission);
    if (!out.scripts.error.empty())
        return path + L": " + std::wstring(out.scripts.error.begin(), out.scripts.error.end());
    out.effects = fcop::load_effects(global, mission);
    if (!out.effects.error.empty())
        return path + L": " + std::wstring(out.effects.error.begin(), out.effects.error.end());
    // The second walker is loaded for two players only, and M4A1 lists it before the first one: it goes behind all
    // others, so that the first player actor of the list is the one who plays, for every part of the engine.
    std::stable_partition(out.scene.actors.begin(), out.scene.actors.end(), [&](const fcop::Actor& a) {
        const auto found = out.scripts.actors.find(a.number);
        return a.kind != kPlayerClass || found == out.scripts.actors.end() || found->second.condition.empty();
    });
    return {};
}

bool Mission::has_player(const Level& level) {
    for (const fcop::Actor& a : level.scene.actors)
        if (a.kind == kPlayerClass) return true;
    return false;
}

Mission::Mission(fcop::Window& window, Level level, bool original_controls, Say say, const fcop::Loadout& weapons,
                 int opponent, int difficulty)
    : opponent_(opponent),
      window_(window),
      level_(std::move(level)),
      voices_(fcop::background_mode()),
      music_(std::move(level_.music)),
      bindings_(fcop::layout_bindings(fcop::layout_of(original_controls))),
      weapons_(weapons),
      difficulty_(difficulty),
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
    for (const fcop::Actor& a : fresh_.actors) {
        // Program: of a turret the gun is on radar and map, its base has the flag that keeps it off them.
        const bool turret = (a.kind == 8 || a.kind == 33 || a.kind == 36) && !a.slots.empty();
        shown_[a.number] = {fcop::radar_byte(a), turret ? a.slots[0].number : 0};
    }
    view_ = std::make_unique<fcop::TerrainView>(window_.device(), level_.terrain, level_.art.images());
    view_->set_sprites(level_.effects.sprites);
    start();
    animate();
    window_.set_scene([this](int width, int height) { return render(width, height); });
}

Mission::~Mission() {
    window_.set_scene({});
}

// Where the mission file puts it.
void Mission::place_walker() {
    player_ = fcop::Player{};
    player_.difficulty = difficulty_;
    // A negative heading starts it as hover.
    const int yaw = actor_.i16(kYaw);
    player_.place(actor_.east, -actor_.south, std::abs(yaw), *world_);
    if (yaw < 0) player_.start_as_hover();
    player_.unhurt = unhurt_;
    player_.super_jump = super_jump_;
    camera_.reset(player_, *world_);
    dead_ = 0;
}

// Everything as the mission begins: at first and after a death.
void Mission::start() {
    level_.scene = fresh_;
    // What has been found stays found when the mission begins again.
    bool kept[3] = {};
    for (int i = 0; i < 3; ++i) kept[i] = script_ && found(i);
    unhurt_ = super_jump_ = black_ = false;
    // The script goes first: it decides which actors the mission has at all.
    script_ = std::make_unique<fcop::Triggers>(level_.scripts, 1);
    script_->machine().set_variable(19, opponent_);
    secrets(kept);
    script_->load(level_.scene, weapons_, difficulty_);
    // The spawners leave the scene first: their copies bring their own boxes into the world.
    enemies_ = std::make_unique<fcop::Enemies>(level_.scene);
    world_ = std::make_unique<fcop::World>(level_.terrain, level_.scene);
    combat_ = std::make_unique<fcop::Combat>(level_.scene, weapons_, &level_.effects, difficulty_);
    movers_ = std::make_unique<fcop::Movers>(level_.scene, *world_, *combat_);
    fields_ = std::make_unique<fcop::ForceFields>(level_.scene);
    supplies_ = std::make_unique<fcop::Supplies>(level_.scene);
    map_ = false;
    hush();
    music_.rewind();
    own_sounds_.clear();
    // A class 27 actor with flag 0x40 (field 32) is left to its states (sim/enemies_popup.cpp).
    for (const fcop::Actor& a : level_.scene.actors)
        if (a.u8(13) && !(a.kind == 27 && (a.u8(32) & 0x40))) own_sounds_[a.number] = a.u8(13);
    effects_ = std::make_unique<fcop::Effects>(level_.effects);
    ground_ = std::make_unique<fcop::Ground>(level_.terrain);
    met_.clear();
    hung_.clear();
    place_walker();
    destroyed_ = true;
    dead_ = 0;
    pilot_.reset();
    flash_ = 0;
    ticks_ = 0;
    won_ = false;
    precinct_ = fcop::precinct_assault(fresh_.actors);
    result_.reset();
    leaving_ = false;
    win_ = -1;
    walking_ = hovering_ = 0;
    // A new speaker cuts off what was being said.
    speaker_ = std::make_unique<fcop::Voices>(fcop::background_mode());
    speaker_->set_volume(volumes_.voice);
    radio_ = std::make_unique<fcop::Radio>(level_.speech);
    script_->start(level_.scene, *combat_, *enemies_, *movers_, *fields_, *radio_);
    enemies_->muster(*combat_, player_, script_->machine());
    read_radar();
    say_script();
    run_radio(0);
}

void Mission::set_volumes(const fcop::Volumes& volumes) {
    volumes_ = volumes;
    voices_.set_volume(volumes.effects);
    music_.set_volume(volumes.music);
    speaker_->set_volume(volumes.voice);
}

void Mission::secrets(const bool (&found)[3]) {
    for (int i = 0; i < 3; ++i) script_->machine().set_variable(kSecretVariable + i, found[i] ? 1 : 0);
}

bool Mission::cheat_keys(unsigned keys, bool f10) {
    const fcop::Cheat which = cheat_keys_.step(keys, f10);
    if (which != fcop::Cheat::None) cheat(which);
    return which != fcop::Cheat::None;
}

void Mission::cheat(fcop::Cheat which) {
    const auto give = [&](unsigned what) { combat_->give(what, -1, player_); };
    const int slot = static_cast<int>(which);
    switch (which) {
        case fcop::Cheat::Armour:
            give(fcop::kArmour);
            break;
        case fcop::Cheat::MaxArmour:
            combat_->max_armour(player_);
            break;
        case fcop::Cheat::Gun:
        case fcop::Cheat::Heavy:
        case fcop::Cheat::Special:
            give(fcop::kRefillGun << (slot - static_cast<int>(fcop::Cheat::Gun)));
            break;
        case fcop::Cheat::BoostGun:
        case fcop::Cheat::BoostHeavy:
        case fcop::Cheat::BoostSpecial:
            give(fcop::kPowerGun << (slot - static_cast<int>(fcop::Cheat::BoostGun)));
            break;
        case fcop::Cheat::Points:
            script_->machine().set_variable(25, script_->machine().variable(25) + 200);
            break;
        case fcop::Cheat::Win:
            script_->win();
            break;
        case fcop::Cheat::Invulnerable:
            player_.unhurt = unhurt_ = true;
            break;
        case fcop::Cheat::SuperJump:
            player_.super_jump = super_jump_ = true;
            break;
        case fcop::Cheat::Black:
            black_ = !black_;
            break;
        case fcop::Cheat::None:
            break;
    }
    say_("cheat " + std::to_string(slot));
}

void Mission::read_radar() {
    markers_.clear();
    for (const fcop::Actor& a : level_.scene.actors) {
        const std::vector<fcop::Marker> marks = fcop::markers(a);
        markers_.insert(markers_.end(), marks.begin(), marks.end());
        const auto found = shown_.find(a.number);
        if (found != shown_.end()) found->second.byte = fcop::radar_byte(a);
    }
}

void Mission::say_script() {
    for (const std::string& line : script_->take_log()) say_(line);
}

void Mission::run_radio(int ticks) {
    if (const fcop::SpeechClip* clip = radio_->step(ticks)) {
        speaker_->say(clip->voice);
        say_("radio " + clip->name);
    }
}

bool Mission::radio(const std::string& name) {
    if (!radio_->play(name)) return false;
    run_radio(0);
    animate();
    return true;
}

// The other actors as time goes on, and the player in its pose.
const fcop::Model* Mission::model(std::size_t slot) const {
    if (slot >= actor_.slots.size() || actor_.slots[slot].type != "Cobj") return nullptr;
    const auto found = level_.scene.models.find(actor_.slots[slot].number);
    return found == level_.scene.models.end() ? nullptr : &found->second;
}

// Walking: the track of the state. Transforming: along the transform track, the hover is its last frame.
int Mission::legs_frame(const fcop::Model& legs) const {
    if (player_.transform <= 0 || kLegsTransform >= legs.tracks.size())
        return fcop::frame_at(legs, player_.anim, player_.anim_ticks / 300.0f);
    const fcop::Track& t = legs.tracks[kLegsTransform];
    return t.from + static_cast<int>((t.to - t.from) * player_.transform);
}

void Mission::animate() {
    const float time = ticks_ / 300.0f;
    fcop::animate_terrain(level_.terrain, time);
    if (destroyed_) {
        sorted_ = {};
        still_ = fcop::scene_mesh(level_.scene, false, 0, camera_.camera(), &sorted_);
    }
    destroyed_ = false;
    enemies_->pose(level_.scene);
    moving_ = fcop::scene_mesh(level_.scene, true, time, camera_.camera());
    fcop::cover_standing(moving_, sorted_, camera_.camera());
    fcop::add_shots(moving_, level_.scene, *combat_, time, camera_.camera());
    fcop::add_guns(moving_, *combat_, camera_.camera());
    for (const fcop::Station& s : supplies_->stations())
        if (s.state == fcop::Station::State::Serving)
            fcop::add_recharge(moving_, level_.effects, {player_.x, player_.y + camera_.centre_up, player_.z},
                               player_.heading, s.ticks, camera_.camera());
    fcop::add_particles(moving_, *effects_, camera_.camera());
    supplies_->draw(moving_, level_.scene, time, camera_.camera());
    if (const std::uint32_t* picture = radio_picture()) {
        view_->set_video(picture);
        fcop::add_screens(moving_, level_.scene);
    }
    const std::vector<fcop::Part> walker = walker_parts(combat_->lean());
    for (const fcop::Part& part : walker)
        fcop::add_frame(moving_, level_.scene.models.at(part.model), part.place, part.frame, time, camera_.camera(),
                        part.shift);
    // Program: a new actor is not seen before it first flies.
    if (const fcop::Model* pilot = model(kPilot); pilot && pilot_ && pilot_->ticks)
        fcop::add_frame(moving_, *pilot, fcop::shot_place(*pilot_), 0, time, camera_.camera());
    cast_shadows(walker, time);
}

// On the highest floor below, under the player by the first of its parts, the legs.
void Mission::cast_shadows(const std::vector<fcop::Part>& walker, float time) {
    const auto cast = [&](const fcop::Model& model, const fcop::Transform& place, int frame) {
        fcop::World::Floor floor;
        if (world_->floor(place.t.x, place.t.z, place.t.y + 0.25f, floor))
            fcop::add_shadow(moving_, model, place, frame, floor.height);
    };
    for (const fcop::Instance& i : level_.scene.instances) {
        if (!i.shadow || i.hidden) continue;
        const fcop::Model& model = level_.scene.models.at(i.model);
        cast(model, i.place, fcop::shown_frame(i, model, time));
    }
    if (!walker.empty() && player_.stealth <= 0 && (fcop::vitals(actor_).flags & fcop::kShadow))
        cast(level_.scene.models.at(walker[0].model), walker[0].place, walker[0].frame);
}

std::vector<fcop::Part> Mission::walker_parts(const fcop::Lean& lean) const {
    const fcop::Model *legs = model(0), *cockpit = model(2);
    if (!legs) return {};
    const int cockpit_frame = cockpit ? static_cast<int>((cockpit->frames - 1) * player_.transform) : 0;
    const int from_north = player_.heading + fcop::kTurn / 4;  // as models are turned
    const float heading = static_cast<float>(from_north) * kRadian;
    const fcop::Transform place = fcop::stand({player_.x, player_.y, player_.z}, heading);
    std::vector<fcop::Part> parts = fcop::walker_parts(level_.scene, actor_, place, heading, legs_frame(*legs),
                                                       cockpit_frame, combat_->kick(), lean);
    // Program: a hidden walker shimmers, its texture runs down.
    if (player_.stealth > 0)
        for (fcop::Part& part : parts) part.shift.v = (ticks_ >> 2) & 63;
    // Cheat: the texture shift across of the player's actor, the other colour.
    if (black_)
        for (fcop::Part& part : parts) part.shift.u = 0x80 - part.shift.u;
    return parts;
}

// The first mount of the cockpit, where the program hangs what it shows on the player.
// What hangs on an actor from the start, by its damage table, or by a script, starts once and lasts until a script
// takes it down or the actor goes.
void Mission::hang_effects() {
    constexpr std::uint32_t kOneEffect = 0x40000;  // the number is that of an effect, not of a table
    for (const fcop::Body& body : combat_->bodies()) {
        if (body.part >= 0) continue;
        if (!body.alive && !body.falling) {  // what still falls is still there
            met_.erase(body.actor);
        } else if (met_.insert(body.actor).second && !(body.vitals.flags & kOneEffect)) {
            const auto table = level_.effects.damage.find(body.vitals.effects);
            if (table != level_.effects.damage.end() && table->second.first)
                script_->attach(body.actor, table->second.first);
        }
    }
    const auto& wanted = script_->attached();
    for (auto one = hung_.begin(); one != hung_.end();) {
        const bool stays = met_.count(one->first) != 0;
        if (stays && wanted.count(*one)) {
            ++one;
            continue;
        }
        effects_->take_down(one->first, one->second);
        one = hung_.erase(one);
    }
    for (const auto& one : wanted) {
        if (!met_.count(one.first) || !hung_.insert(one).second) continue;
        const fcop::Body& body = *combat_->body(one.first);
        const fcop::Vec3 centre = body.centre();
        std::optional<fcop::Vec3> own;                             // its own place from there
        auto shape = std::make_shared<std::vector<fcop::Vec3>>();  // for the beams that start at a vertex
        for (const fcop::Instance& i : level_.scene.instances) {
            if (i.actor != one.first) continue;
            if (!own) own = {i.place.t.x - centre.x, i.place.t.y - centre.y, i.place.t.z - centre.z};
            if (i.hidden) continue;
            const fcop::Model& model = level_.scene.models.at(i.model);
            for (const fcop::Vec3& v : fcop::pose(model, fcop::shown_frame(i, model, ticks_ / 300.0f))) {
                const fcop::Vec3 at = fcop::apply(i.place, v);
                shape->push_back({at.x - centre.x, at.y - centre.y, at.z - centre.z});
            }
        }
        effects_->hang(one.first, one.second, centre, body.radius, shape, own.value_or(fcop::Vec3{}));
    }
}

fcop::Vec3 Mission::cockpit_point() const {
    const std::vector<fcop::Part> parts = walker_parts(combat_->lean());
    if (parts.size() < 2) return {player_.x, player_.y + camera_.centre_up, player_.z};
    return fcop::apply(parts[1].place, fcop::top_of(level_.scene.models.at(parts[1].model), 0, parts[1].frame));
}

// Program: none leaves a walker that drowned.
void Mission::eject_pilot() {
    if (pilot_ && !fcop::fly_on(*pilot_, *world_)) pilot_.reset();
    if (player_.state != fcop::State::Dead || dead_ || player_.drowning()) return;
    const std::vector<fcop::Part> parts = walker_parts(combat_->lean());
    const fcop::Model* cockpit = model(2);
    if (parts.size() < 2 || !cockpit || cockpit->bounds.empty()) return;
    const std::size_t frame = std::min<std::size_t>(parts[1].frame, cockpit->bounds.size() - 1);
    const fcop::Camera eye = camera_.camera();
    pilot_ = fcop::eject(fcop::apply(parts[1].place, cockpit->bounds[frame].centre), {eye.x, eye.y, eye.z},
                         ticks_ / fcop::kStepTicks & 15);
}

// An actor with a sound of its own (class field 13) makes it as long as it is there and near.
void Mission::run_loops() {
    struct Loop {
        float away;
        std::uint32_t id;
        int code;
    };
    std::vector<Loop> around;
    for (const fcop::Body& b : combat_->bodies()) {
        if (!b.alive) continue;
        const float x = std::abs(b.centre().x - player_.x), z = std::abs(b.centre().z - player_.z);
        const float away = std::max(x, z) + std::min(x, z) / 2;  // as the original measures it
        if (away >= kActorEarshot) continue;
        const auto own = own_sounds_.find(b.actor);
        if (own != own_sounds_.end() && own->second) around.push_back({away, b.actor, own->second});
    }
    std::sort(around.begin(), around.end(), [](const Loop& a, const Loop& b) { return a.away < b.away; });

    std::map<std::uint32_t, int> want;
    std::map<int, int> alike;  // of one wave only so many at once
    const auto add = [&](std::uint32_t id, int code) {
        const fcop::SoundEntry* s = level_.effects.sound(code, true);
        if (s && s->player && level_.effects.waves.count(s->wave) && alike[s->wave]++ < s->most) want[id] = code;
    };
    if (player_.sound.loop && player_.state != fcop::State::Dead) add(0, player_.sound.loop);
    for (std::size_t i = 0; i < around.size() && want.size() <= kActorLoops; ++i) add(around[i].id, around[i].code);

    for (auto playing = loops_.begin(); playing != loops_.end();) {
        const auto wanted = want.find(playing->first);
        if (wanted != want.end() && wanted->second == playing->second) {
            ++playing;
            continue;
        }
        say_("sound " + std::to_string(playing->second) + " off");
        voices_.stop(playing->first);
        playing = loops_.erase(playing);
    }
    for (const auto& [id, code] : want) {
        if (!loops_.emplace(id, code).second) continue;
        const int wave = level_.effects.sound(code, true)->wave;
        say_("sound " + std::to_string(code) + " wave " + std::to_string(wave) + " loop");
        voices_.loop(id, level_.effects.waves.at(wave));
    }
}

void Mission::hush() {
    for (const auto& [id, code] : loops_) voices_.stop(id);
    loops_.clear();
}

void Mission::run_music() {
    if (music_.step(fcop::kStepTicks)) say_("music from block " + std::to_string(music_.block()));
}

void Mission::step(unsigned buttons, int turn) {
    const unsigned pressed = buttons & ~held_;
    held_ = buttons;
    if (result_) return step_result(pressed);
    if (won_) return;
    if ((pressed & fcop::kMapKey) && player_.state != fcop::State::Dead) toggle_map();
    // The map pauses the mission.
    if (map_) {
        map_ticks_ += fcop::kStepTicks;
        scroll_map(buttons);
        return;
    }
    ticks_ += fcop::kStepTicks;
    run_music();
    run_radio(fcop::kStepTicks);
    const fcop::Form form = player_.form;
    const float health = player_.health;
    const fcop::View view = camera_.view;
    move_all(buttons, pressed, turn);
    play_effects();
    const std::vector<std::uint32_t> wrecked = combat_->take_destroyed();
    for (const std::uint32_t gone : wrecked) {
        fcop::leave_wreck(level_.scene, gone);
        destroyed_ = true;
        say_("destroyed actor " + std::to_string(gone));
    }
    if (!wrecked.empty()) enemies_->replan();
    fit_walker_bounds();
    if (script_->step(player_, *world_, combat_->take_hits(), wrecked, combat_->take_fired(), supplies_->take_served(),
                      (pressed & fcop::kAction) != 0)) {
        destroyed_ = true;
        read_radar();
    }
    say_script();
    flash_ = std::max(0, flash_ - kFlashFade);
    if (fcop::Vec3 to; script_->take_sent(to)) {
        // The program moves the walker and leaves its speed; it falls from there to the floor.
        player_.x = to.x;
        player_.y = to.y;
        player_.z = to.z;
        player_.on = 0;
        flash_ = kFlash;
        say_("teleported");
    }
    eject_pilot();
    camera_.in_zone = script_->camera_zone(player_);
    camera_.recharging = supplies_->serving();
    camera_.step(player_, *world_, buttons);
    for (const auto& [actor, code] : script_->take_sounds()) own_sounds_[actor] = code;
    camera_.select(script_->take_view());  // a message arrives for the next step
    if (player_.form != form) say_(player_.form == fcop::Form::Hover ? "hover" : "walker");
    if (camera_.view != view) say_(std::string("camera ") + fcop::view_name(camera_.view));
    if (player_.health < health) say_("damage, health " + std::to_string(static_cast<int>(player_.health * 100)) + "%");
    if (precinct_ && player_.state != fcop::State::Dead)
        (player_.form == fcop::Form::Hover ? hovering_ : walking_) += fcop::kStepTicks;
    end_or_restart();
}

void Mission::step_result(unsigned pressed) {
    // The match stands still behind its result screen, the music goes on.
    run_music();
    map_ticks_ += fcop::kStepTicks;
    if ((pressed & fcop::kView) || ((pressed & fcop::kMapKey) && last_)) {
        leaving_ = true;
    } else if (pressed & fcop::kMapKey) {
        // assumption: after the last level it is played again.
        if (won_) opponent_ = std::min(opponent_ + 1, 9);
        start();
        say_("match again at level " + std::to_string(opponent_ + 1));
    }
}

void Mission::toggle_map() {
    map_ = !map_;
    pause();
    map_east_ = player_.x;
    map_south_ = -player_.z;
    scroll_east_ = scroll_south_ = 0;
    say_(map_ ? "map open" : "map closed");
}

void Mission::move_all(unsigned buttons, unsigned pressed, int turn) {
    // A supply station holds the walker until it has served.
    const unsigned held = supplies_->serving() ? buttons & fcop::kView : buttons;
    movers_->step(level_.scene, *world_, *combat_, player_, (pressed & fcop::kAction) != 0);
    fields_->step(player_, enemies_.get());
    player_.step(held, *world_, supplies_->serving() ? 0 : turn);
    supplies_->step(level_.scene, buttons, player_, *combat_);
    enemies_->command(level_.scene, *combat_, player_, script_->machine(), *supplies_);
    enemies_->step(level_.scene, *combat_, player_, *world_, script_->spawns());
    enemies_->pose(level_.scene);  // the scripts look where their boxes ride, with a picture of this step or without
    combat_->settle_arms();
    const std::vector<fcop::Part> level = walker_parts({});  // the fight leans the arms itself, toward its new lock
    if (const auto arms = fcop::walker_arms(level_.scene, actor_, level))
        combat_->arms(*arms, level[1].place.t, fcop::model_radius(level_.scene, level[2].model));
    combat_->step(held, player_, *world_);
}

void Mission::play_effects() {
    const fcop::Bounds walker = fcop::combat_math::player_box(player_);
    using fcop::combat_math::operator+, fcop::combat_math::operator*;
    effects_->surroundings({ground_.get(), player_.state != fcop::State::Dead, (walker.low + walker.high) * 0.5f,
                            (walker.high.y - walker.low.y) / 2});
    hang_effects();
    effects_->step();
    for (const fcop::EffectEvent& event : combat_->take_events()) {
        if (event.column < 0) {
            effects_->play(event);
            continue;
        }
        // Before the wreck takes the model's place.
        for (const fcop::EffectEvent& part : fcop::by_part(level_.scene, event, ticks_ / 300.0)) effects_->play(part);
    }
    for (const fcop::Shot& shot : combat_->shots()) effects_->follow(shot.id, shot.at, shot.way);
    for (const fcop::Body& body : combat_->bodies())
        if ((body.alive || body.falling) && body.part < 0)
            effects_->follow(fcop::kCarried | body.actor, body.centre(), {});
    for (const fcop::Station& s : supplies_->stations()) {
        if (s.state != fcop::Station::State::Serving) continue;
        // Effect 200 as its beams alone: its sound and the two rings it leads to are made where a station serves.
        const fcop::Vec3 at = cockpit_point();
        if (s.ticks == 0) effects_->play({at, 200, 1, 0, false, 0, -1, fcop::kServed, true});
        effects_->follow(fcop::kServed, at, {});
    }
    for (const int code : player_.sound.once) effects_->play({{player_.x, player_.y, player_.z}, 0, 0, code});
    player_.sound.once.clear();
    if (const int cue = script_->take_cue(); cue > 0 && cue < 0x82)
        effects_->play({{player_.x, player_.y, player_.z}, 0, 0, cue});
    run_loops();
    for (const fcop::SoundStart& s : effects_->take_sounds()) {
        say_("sound " + std::to_string(s.code) + " wave " + std::to_string(s.wave));
        const auto wave = level_.effects.waves.find(s.wave);
        if (wave != level_.effects.waves.end() && std::hypot(s.at.x - player_.x, s.at.z - player_.z) < kEarshot)
            voices_.play(wave->second, s.wave, s.most);
    }
}

// The box around the legs in this frame: its radius touches the trigger boxes, its middle holds the camera.
void Mission::fit_walker_bounds() {
    const fcop::Model* legs = model(0);
    if (!legs || legs->bounds.empty()) return;
    const fcop::FrameBound& b =
        legs->bounds[std::min(static_cast<std::size_t>(legs_frame(*legs)), legs->bounds.size() - 1)];
    player_.radius = b.radius;
    player_.legs = b;
    if (const fcop::Model* cockpit = model(2); cockpit && !cockpit->bounds.empty()) {
        const std::size_t frame = static_cast<std::size_t>((cockpit->frames - 1) * player_.transform);
        player_.cockpit = cockpit->bounds[std::min(frame, cockpit->bounds.size() - 1)];
        using fcop::combat_math::operator+;
        player_.cockpit.centre = player_.cockpit.centre + fcop::top_of(*legs, 0, legs_frame(*legs));
    }
    camera_.centre_up = b.centre.y;
    camera_.centre_ahead = b.centre.z;
}

void Mission::end_or_restart() {
    if (precinct_ && script_->outcome() != fcop::Outcome::Running) return finish();
    if (script_->outcome() == fcop::Outcome::Won) {
        won_ = true;
        pause();
        say_("mission won");
        return;
    }
    // Armour at zero or the scripts give up: the mission begins again, there are no checkpoints. In Precinct Assault
    // only the walker comes back.
    if (precinct_ && player_.state == fcop::State::Dead) {
        if (!dead_) {
            enemies_->replan();
            script_->walker_died(combat_->walker_hit_by());
            player_.sound.once.push_back(kWalkerLost);
        }
        if (++dead_ > kWalkerBackSteps) {
            place_walker();
            combat_->rearm(player_);
            script_->walker_back();
            say_("walker back");
        }
        return;
    }
    if (player_.state == fcop::State::Dead && !dead_ && !player_.drowning()) player_.sound.once.push_back(kWalkerDown);
    if ((player_.state == fcop::State::Dead && ++dead_ > kRespawnSteps) || script_->outcome() == fcop::Outcome::Lost) {
        start();
        ++restarts_;
        say_("mission restarted");
    }
}

void Mission::finish() {
    const fcop::ScriptMachine& m = script_->machine();
    won_ = script_->outcome() == fcop::Outcome::Won;
    win_ = won_ ? opponent_ : -1;
    fcop::hud::Result r;
    r.won = won_;
    r.level = opponent_ + 1;
    for (int side = 0; side < 2; ++side) {
        const fcop::Tally& t = script_->tally(side);
        int* v = r.values[side];
        std::copy(std::begin(t.counts), std::end(t.counts), v);
        // Variables: 33, 34 outposts, 25, 26 points, 31, 32 points scored.
        const int rest[] = {m.variable(33 + side), m.variable(25 + side), m.variable(31 + side),
                            t.first_death,         t.first_outpost,       side ? 0 : walking_,
                            side ? 0 : hovering_,  walking_ + hovering_};  // the program shows the time of the match on
                                                                           // both sides
        std::copy(std::begin(rest), std::end(rest), v + std::size(t.counts));
    }
    result_ = r;
    map_ = false;
    hush();
    say_(won_ ? "mission won" : "mission lost");
}

std::string Mission::state() const {
    std::string out;
    char line[96];
    const auto add = [&](const char* format, auto... values) {
        std::snprintf(line, sizeof(line), format, values...);
        out += line;
    };
    const fcop::ScriptMachine& m = script_->machine();
    for (int i = 0; i < fcop::ScriptMachine::kVariables; ++i) add("v%d ", m.variable(i));
    for (int i = 0; i < fcop::ScriptMachine::kPointed; ++i) add("p%d ", m.pointed(i));
    for (int i = 0; i < fcop::ScriptMachine::kFlags; ++i) add("f%d ", m.flag(i));
    for (const fcop::Instance& i : level_.scene.instances)
        add("\ni %u %u %d %.3f %.3f %.3f", i.actor, i.model, i.track, i.place.t.x, i.place.t.y, i.place.t.z);
    for (const fcop::Actor& a : level_.scene.actors)
        if (const fcop::Body* body = combat_->body(a.number))
            add("\nb %u %d %u %d", a.number, body->vitals.hit_points, body->vitals.flags, body->alive ? 1 : 0);
    for (const fcop::Enemy& e : enemies_->all()) add("\ne %u", e.actor);
    add("\nplayer %.3f %.3f %.3f %d %.3f", player_.x, player_.y, player_.z, player_.heading, player_.health);
    return out;
}

void Mission::scroll_map(unsigned buttons) {
    const auto axis = [](int& speed, float& at, int wanted) {
        if (!wanted || (speed > 0 && wanted < 0) || (speed < 0 && wanted > 0)) speed = 0;
        speed = std::clamp(speed + wanted * fcop::kStepTicks, -kScrollTop, kScrollTop);
        at += static_cast<float>(speed * fcop::kStepTicks * 4) / 8192;
    };
    const auto held = [buttons](unsigned b) { return (buttons & b) ? 1 : 0; };
    axis(scroll_east_, map_east_, held(fcop::kRight) - held(fcop::kLeft));
    axis(scroll_south_, map_south_, held(fcop::kBack) - held(fcop::kForward));
    if (buttons & fcop::kAction) {
        map_east_ = player_.x;
        map_south_ = -player_.z;
    }
    const float low = static_cast<float>(level_.terrain.border);
    const float east = level_.terrain.width - low, south = level_.terrain.depth - low;
    map_east_ = std::clamp(map_east_, low + kMapInsideEast, std::max(low + kMapInsideEast, east - kMapInsideEast));
    map_south_ =
        std::clamp(map_south_, low + kMapInsideSouth, std::max(low + kMapInsideSouth, south - kMapInsideSouth));
}

const std::uint32_t* Mission::radio_picture() const {
    const int frame = radio_->frame();
    if (frame < 0) return nullptr;
    return radio_->current()->picture.data() + static_cast<std::size_t>(frame) * fcop::kVideoWidth * fcop::kVideoHeight;
}

std::optional<fcop::hud::Contact> Mission::contact(const fcop::Instance& i) const {
    // What a spawner made has its number plus a multiple of 0x10000.
    const auto found = shown_.find(i.actor & 0xFFFF);
    if (found == shown_.end() || i.hidden || (found->second.gun && found->second.gun != i.model)) return {};
    fcop::hud::Contact c;
    c.byte = found->second.byte;
    // A turret that was taken shows its side.
    const fcop::Body* body = combat_->body(i.actor);
    if (body && body->radar >= 0) c.byte = body->radar;
    if (!(c.byte & 31)) return {};
    c.east = i.place.t.x;
    c.south = -i.place.t.z;
    c.heading = std::atan2(-i.place.m[2][2], i.place.m[0][2]);
    const fcop::Model& model = level_.scene.models.at(i.model);
    if (const fcop::FrameBound* box = fcop::frame_bound(model, fcop::shown_frame(i, model, ticks_ / 300.0f)))
        c.box = footprint(box->centre, box->half, i.place);
    return c;
}

fcop::hud::State Mission::hud_state() const {
    fcop::hud::State s;
    s.ticks = ticks_ + map_ticks_;
    s.flash = flash_;
    s.armour = player_.health;
    for (int i = 0; i < fcop::kWeapons; ++i) s.weapons[i] = {combat_->weapon(i).ammo, combat_->weapon(i).power};
    s.east = player_.x;
    s.south = -player_.z;
    s.heading = player_.heading * kRadian;
    s.markers = markers_;
    s.video = radio_picture();

    // Program: the player's is the box it collides with, which grows with the change to the hover (0x441cf0).
    const fcop::World::Body walker = player_.contact_body();
    s.box = footprint(walker.centre, walker.half, walker.place);

    std::set<std::uint32_t> seen;
    const auto add = [&](const fcop::Instance& i) {
        const std::optional<fcop::hud::Contact> c = contact(i);
        if (c && seen.insert(i.actor).second) s.contacts.push_back(*c);
    };
    // A station leaves radar and map as soon as it has served. In the program's list the stations come before the
    // guns of the turrets and what the spawners made.
    for (const fcop::Station& station : supplies_->stations())
        if (station.state < fcop::Station::State::Serving) add(station.body);
    for (const fcop::Item& item : supplies_->items())
        if (item.gone < 0) add(item.body);
    for (const fcop::Instance& i : level_.scene.instances) add(i);
    if (precinct_) {
        const fcop::ScriptMachine& m = script_->machine();
        fcop::hud::Score score;
        for (int side = 0; side < 2; ++side) {
            score.points[side] = m.variable(25 + side);
            score.tanks[side] = m.variable(27 + 2 * side);
            score.jets[side] = m.variable(28 + 2 * side);
        }
        score.level = opponent_ + 1;
        score.outposts_free = m.variable(33) + m.variable(34) <= 3;
        for (const fcop::Body& b : combat_->bodies())
            if (b.kind == 37 && b.part < 0 && b.alive && b.full > 0)
                score.opponent = static_cast<float>(b.vitals.hit_points) / b.full;
        s.score = score;
    }
    return s;
}

bool Mission::render(int width, int height) {
    overlay_.vertices.clear();
    overlay_.runs.clear();
    fcop::hud::State state = hud_state();
    const float scale = std::min(width / 640.0f, height / 480.0f);
    if (map_) {
        const float low = static_cast<float>(level_.terrain.border);
        const fcop::hud::MapView view{map_east_, map_south_, low, level_.terrain.width - low,
                                      level_.terrain.depth - low};
        fcop::hud::draw_map(overlay_, state, view, width, height);
        fcop::Camera top{map_east_, 200, -map_south_, 0, -90};
        top.ortho = fcop::hud::kMapScale * scale;
        return view_->draw(width, height, top, nullptr, nullptr, &overlay_);
    }
    const fcop::Camera eye = camera_.camera();
    if (const fcop::Body* target = combat_->target()) {
        const fcop::Vec3 at = target->centre(), gun = fcop::gun_point(player_);
        state.target = fcop::project(eye, at.x, at.y, at.z, width, height, state.target_x, state.target_y);
        state.line = fcop::project(eye, gun.x, gun.y, gun.z, width, height, state.gun_x, state.gun_y);
    }
    if (result_)
        fcop::hud::draw_result(overlay_, level_.art, *result_, map_ticks_, width, height);
    else
        fcop::hud::draw(overlay_, level_.art, state, width, height);
    return view_->draw(width, height, eye, &still_, &moving_, &overlay_);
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
        buttons = fcop::key_buttons([this](int vk) { return window_.held(vk); }, bindings_);
        re::GamepadState state = window_.gamepad();
        fcop::drop_spent(state, pad_spent_);
        const fcop::Pad pad = fcop::read_pad(state, bindings_);
        buttons |= pad.buttons;
        stick = pad.turn;
        // The cheat keys of the PC version, only with F10.
        constexpr int kF1 = 0x70, kF10 = 0x79;
        unsigned keys = 0;
        for (int i = 0; i < 6; ++i) keys |= window_.held(kF1 + i) ? 1u << i : 0u;
        cheat_keys(keys, window_.held(kF10));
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
    // The map lies still, its picture is made with every frame.
    if (moved && !map_) animate();
}

void Mission::act(unsigned buttons, int turn) {
    step(buttons, turn);
    if (picture_ && ++filmed_ % every_ == 0) {
        animate();
        picture_();
    }
}

void Mission::hold(unsigned buttons, int steps) {
    for (int i = 0; i < steps; ++i) act(buttons, 0);
    animate();
}

unsigned Mission::arms() const {
    const fcop::Body* t = combat_->target();
    if (!t || (thrifty_ && !combat_->clear_shot(player_, *world_))) return 0;
    const bool rockets = !saving_ && t->vitals.hit_points >= kWorthRockets &&
                         std::hypot(t->centre().x - player_.x, t->centre().z - player_.z) > kRocketsFrom;
    return rockets ? fcop::kGun | fcop::kHeavy : fcop::kGun;
}

bool Mission::walk_to(float x, float z) {
    const int restarts = restarts_;
    const auto there = [&] { return std::hypot(player_.x - x, player_.z - z) < kArrived; };
    // It fires at whatever gets locked on along the way, as a player would.
    const fcop::Stepper step = [this](unsigned buttons, int turn) { act(buttons | arms(), turn); };
    for (int tries = 0, lost = 0; tries < 40 && lost < 5 && !there() && restarts == restarts_ && !over(); ++tries) {
        const std::vector<fcop::Move> way = search_(*world_, player_, x, z, kArrived);
        // Somebody may stand in the way for a moment. And some jumps are only found from the right spot (the search
        // goes in half cells from where it stands), so it takes a step to each side before it gives up.
        if (way.empty()) {
            constexpr unsigned kAside[] = {0, fcop::kJinkRight, fcop::kBack, fcop::kJinkLeft, fcop::kForward};
            const unsigned aside = kAside[lost++];
            for (int i = 0; i < (aside ? 6 : 80); ++i) step(aside, 0);
        }
        for (const fcop::Move& move : way) {
            fcop::perform(move, player_, step);
            // Something has come between: look again from here.
            if (std::hypot(player_.x - move.end.x, player_.z - move.end.z) > 0.2f || restarts != restarts_) break;
        }
    }
    animate();
    return there() && restarts == restarts_;
}

bool Mission::drive_to(float x, float z) {
    const int restarts = restarts_;
    const auto gap = [&] { return std::hypot(player_.x - x, player_.z - z); };
    for (int i = 0; i < 200 && (player_.transforming || player_.form != fcop::Form::Hover); ++i)
        act(player_.transforming ? 0 : int{fcop::kTransform}, 0);
    for (int i = 0; i < kPatience && gap() >= kPassed && restarts == restarts_ && !over(); ++i) {
        // It wants to go straight there at full speed. What is missing to that is where it pushes, with whatever key
        // comes closest, and where it turns.
        const float left = std::max(gap(), 0.01f);
        const float ax = (x - player_.x) / left * kDrive - player_.vx,
                    az = (z - player_.z) / left * kDrive - player_.vz;
        const int wanted = fcop::heading_to(player_, player_.x + ax, player_.z + az);
        const int off =
            ((wanted - player_.heading) % fcop::kTurn + fcop::kTurn * 3 / 2) % fcop::kTurn - fcop::kTurn / 2;
        const int aside = std::abs(off);
        unsigned buttons = arms();
        if (aside < fcop::kTurn * 3 / 16) buttons |= fcop::kForward;
        if (aside > fcop::kTurn * 5 / 16) buttons |= fcop::kBack;
        if (aside > fcop::kTurn / 16 && aside < fcop::kTurn * 7 / 16)
            buttons |= off > 0 ? fcop::kJinkRight : fcop::kJinkLeft;
        act(buttons, std::clamp(off, -32, 32));
    }
    animate();
    return gap() < kPassed && restarts == restarts_;
}

bool Mission::destroy(std::uint32_t actor, bool heavy) {
    // The nearest living one of that number: spawners add a multiple of 0x10000.
    std::uint32_t chosen = 0;
    float nearest = 1e9f;
    bool fallen = false;
    for (const fcop::Body& b : combat_->bodies()) {
        const float away = std::hypot(b.centre().x - player_.x, b.centre().z - player_.z);
        if ((b.actor & 0xFFFF) != actor || b.part >= 0) continue;
        if (!b.alive) fallen = true;
        if (b.alive && away < nearest) {
            chosen = b.actor;
            nearest = away;
        }
    }
    if (!chosen) return fallen;  // shot down on the way already
    const int restarts = restarts_;
    bool gone = false;
    for (int i = 0; i < kSiege && restarts == restarts_; ++i) {
        const fcop::Body* body = combat_->body(chosen);
        gone = !body || !body->alive;
        if (gone || over()) break;
        fcop::Vec3 at = body->centre();
        std::uint32_t mark = chosen;
        // While that one is out of reach it turns on the nearest armed one it sees; not in a force field, which it has
        // to work against to get at the one it is after.
        if (!fields_->draws() && std::hypot(at.x - player_.x, at.z - player_.z) > kReach) {
            const fcop::Vec3 eye{player_.x, player_.y + 1, player_.z};
            float closest = kReach;
            for (const fcop::Enemy& e : enemies_->all()) {
                const fcop::Body* b = combat_->body(e.actor);
                if (!b || !combat_->foe(*b) || e.weapons.empty()) continue;
                const fcop::Vec3 there = b->centre();
                const float gap = std::hypot(there.x - player_.x, there.z - player_.z);
                fcop::Vec3 hit;
                if (gap >= closest || world_->blocked(eye, there, hit)) continue;
                closest = gap;
                at = there;
                mark = e.actor;
            }
        }
        const int turn = fcop::turn_to(player_.heading, fcop::heading_to(player_, at.x, at.z));
        const bool locked = combat_->target() && combat_->target()->actor == mark;
        const float away = std::hypot(at.x - player_.x, at.z - player_.z);
        // The gun takes whatever is locked on, mortar and rockets help. The
        // key that changes the target only goes between the two nearest, so what is in front has to go first.
        unsigned buttons = arms();  // the gun hurts only what it is locked on
        if (locked && away > kMortarFrom) buttons |= fcop::kSpecial;
        // A force field draws it off, behind the next edge: it walks against that while it shoots.
        if (fields_->draws() && away > kMortarFrom && std::abs(turn) < 128) buttons |= fcop::kForward;
        if (locked && (heavy || combat_->weapon(0).ammo == 0)) buttons |= fcop::kHeavy;
        if (!locked && std::abs(turn) < 32 && i % 16 == 0) buttons |= fcop::kTarget;
        act(buttons, turn);
    }
    animate();
    return gone && restarts == restarts_;
}

bool Mission::clear(int quiet) {
    const int restarts = restarts_;
    for (int i = 0, idle = 0; i < kPatience && idle < quiet && restarts == restarts_ && !over(); ++i) {
        const fcop::Vec3 eye{player_.x, player_.y + 1, player_.z};
        const fcop::Body* mark = nullptr;
        float away = kFarthest;
        for (const fcop::Enemy& e : enemies_->all()) {
            const fcop::Body* b = combat_->body(e.actor);
            if (!b || !b->alive || !combat_->foe(*b) || e.weapons.empty()) continue;
            const fcop::Vec3 there = b->centre();
            const float gap = std::hypot(there.x - player_.x, there.z - player_.z);
            fcop::Vec3 hit;
            if (gap >= away || world_->blocked(eye, there, hit)) continue;
            away = gap;
            mark = b;
        }
        if (!mark) {
            ++idle;
            act(arms(), 0);
            continue;
        }
        idle = 0;
        const int turn = fcop::turn_to(player_.heading, fcop::heading_to(player_, mark->centre().x, mark->centre().z));
        const bool ahead = std::abs(turn) < 32;
        const bool locked = combat_->target() && combat_->target()->actor == mark->actor;
        unsigned buttons = arms();
        if (locked && away > kMortarFrom) buttons |= fcop::kSpecial;
        if (ahead && !locked && i % 16 == 0) buttons |= fcop::kTarget;
        // It does not stand still under fire.
        buttons |= i / 40 % 2 ? fcop::kJinkLeft : fcop::kJinkRight;
        act(buttons, turn);
    }
    animate();
    return restarts == restarts_;
}

bool Mission::is_command(const std::string& line) {
    const std::string verb = line.substr(0, line.find(' '));
    for (const char* known : {"hold", "goto", "drive", "kill", "blast", "clear", "thrift", "save", "cheat", "won"})
        if (verb == known) return true;
    return false;
}

bool Mission::command(const std::string& line) {
    static const std::map<std::string, unsigned> kNames = {
        {"none", 0},
        {"forward", fcop::kForward},
        {"back", fcop::kBack},
        {"right", fcop::kRight},
        {"left", fcop::kLeft},
        {"jump", fcop::kJump},
        {"action", fcop::kAction},
        {"jinkright", fcop::kJinkRight},
        {"jinkleft", fcop::kJinkLeft},
        {"transform", fcop::kTransform},
        {"view", fcop::kView},
        {"gun", fcop::kGun},
        {"heavy", fcop::kHeavy},
        {"special", fcop::kSpecial},
        {"target", fcop::kTarget},
        {"map", fcop::kMapKey},
    };
    char word[64] = {};
    int number = 0;
    float east = 0, north = 0;
    if (std::sscanf(line.c_str(), "goto %f %f", &east, &north) == 2) return walk_to(east, north);
    if (std::sscanf(line.c_str(), "drive %f %f", &east, &north) == 2) return drive_to(east, north);
    if (std::sscanf(line.c_str(), "kill %d", &number) == 1) return destroy(static_cast<std::uint32_t>(number));
    // The same with the heavy weapon on top.
    if (std::sscanf(line.c_str(), "blast %d", &number) == 1) return destroy(static_cast<std::uint32_t>(number), true);
    if (std::sscanf(line.c_str(), "clear %d", &number) == 1) return clear(number);
    if (line == "won") return won_;
    if (line == "thrift") return thrifty_ = true;
    if (line == "save") return saving_ = true;
    if (std::sscanf(line.c_str(), "cheat %63s", word) == 1) {
        // F6 first: the program keeps a known code, further digits would be appended to it.
        cheat_keys(1u << 5, true);
        cheat_keys(0, true);
        for (const char* c = word; *c; ++c) {
            if (*c < '1' || *c > '4') return false;
            cheat_keys(1u << (*c - '1'), true);
            cheat_keys(0, true);
        }
        const bool applied = cheat_keys(1u << 4, true);
        cheat_keys(0, false);
        hold(0, 1);
        return applied;
    }
    if (std::sscanf(line.c_str(), "hold %63s %d", word, &number) != 2) return false;
    // "forward+jump" as buttons.
    const std::string names = word;
    unsigned buttons = 0;
    for (std::size_t from = 0, to; from <= names.size(); from = to + 1) {
        to = std::min(names.find('+', from), names.size());
        const auto found = kNames.find(names.substr(from, to - from));
        if (found == kNames.end()) return false;
        buttons |= found->second;
    }
    hold(buttons, number);
    return true;
}

void Mission::place(float x, float z, int heading) {
    const bool hover = player_.form == fcop::Form::Hover;
    player_.place(x, z, heading < 0 ? player_.heading : heading % fcop::kTurn, *world_);
    if (hover) player_.start_as_hover();
    camera_.reset(player_, *world_);
    animate();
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
    std::snprintf(line, sizeof(line), " boost %d %d %d", combat_->weapon(0).power, combat_->weapon(1).power,
                  combat_->weapon(2).power);
    out += line;
    std::snprintf(line, sizeof(line), " weapons %d %d %d", combat_->weapon(0).id, combat_->weapon(1).id,
                  combat_->weapon(2).id);
    out += line;
    if (combat_->riot_shield().on) out += " shield";
    if (map_) {
        std::snprintf(line, sizeof(line), " map %.2f %.2f", map_east_, map_south_);
        out += line;
    }
    if (const fcop::SpeechClip* clip = radio_->current())
        out += " radio " + clip->name + " frame " + std::to_string(radio_->frame());
    if (const fcop::Body* target = combat_->target())
        out += " target " + std::to_string(target->actor) + " hp " + std::to_string(target->vitals.hit_points);
    return out;
}

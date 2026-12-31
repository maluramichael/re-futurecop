#pragma once
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "data/effects.h"
#include "data/game_data.h"
#include "data/scene.h"
#include "data/scripts.h"
#include "data/speech.h"
#include "data/terrain.h"
#include "hud/hud.h"
#include "mission_music.h"
#include "platform/bindings.h"
#include "platform/sound.h"
#include "platform/terrain_view.h"
#include "platform/volume.h"
#include "platform/window.h"
#include "sim/autopilot.h"
#include "sim/chase_camera.h"
#include "sim/cheats.h"
#include "sim/combat.h"
#include "sim/enemies.h"
#include "sim/force_field.h"
#include "sim/movers.h"
#include "sim/player.h"
#include "sim/radio.h"
#include "sim/supplies.h"
#include "sim/triggers.h"

// One mission as it is played: the ground, the actors, the X1-Alpha and the camera behind it.
struct Level {
    fcop::Terrain terrain;
    fcop::Scene scene;
    fcop::EffectData effects;
    fcop::hud::Art art;  // the pictures of the displays
    std::wstring name;   // of the mission file
    std::vector<fcop::SpeechClip> speech;
    std::vector<std::uint8_t> music;  // a WAV file, empty: none
    fcop::MissionScripts scripts;
};
// Empty when the mission could be loaded, else why not.
std::wstring load_level(const fcop::GameData& game, const std::wstring& name, Level& out);

class Mission {
public:
    using Say = void (*)(const std::string&);
    // The level needs a player. Draws into the window until destroyed.
    Mission(fcop::Window& window, Level level, bool original_controls, Say say,
            const fcop::Loadout& weapons = fcop::kStartLoadout, int opponent = 0, int difficulty = fcop::kNormal);
    ~Mission();
    Mission(const Mission&) = delete;
    Mission& operator=(const Mission&) = delete;

    static bool has_player(const Level& level);

    // Plays ms of real time with what the player holds; devices false leaves keyboard and gamepad alone (scripts).
    void update(int ms, const std::vector<fcop::Input>& inputs, bool devices);
    // For scripts: holds buttons for a number of steps, lets the autopilot walk to a place or destroy an actor. All
    // run at once, not in real time, and use nothing a player has not. false when there is no way there, the actor is
    // not to be had or the mission began again.
    void hold(unsigned buttons, int steps);
    bool walk_to(float x, float z);
    // The same as a hover, straight ahead: it does not look for a way, the route names the bends.
    bool drive_to(float x, float z);
    bool destroy(std::uint32_t actor, bool heavy = false);
    // Fights whoever is nearest, with all weapons, until nobody is in sight for so many steps.
    bool clear(int quiet);
    // One line of a route: "hold <buttons> <steps>", "goto <x> <z>", "drive <x> <z>", "kill <actor>", "blast <actor>"
    // (kill with the heavy weapon too), "clear <quiet steps>", "thrift", "save", "cheat <1 to 4 ...>" (the PC cheat
    // with those F keys) or "won", all a player can do, and "tough": from there on no combat damage and no actor in the
    // way. false for anything else and when a command did not come to its end.
    bool command(const std::string& line);
    static bool is_command(const std::string& line);
    // Calls picture after every so many steps of the commands above, with the frame ready to be captured.
    void film(std::function<void()> picture, int every) {
        picture_ = std::move(picture);
        every_ = every;
    }
    void place(float x, float z, int heading = -1);
    // While a menu over it stands: what goes on sounding stops. The next step starts it again.
    void pause() {
        hush();
        music_.pause();
    }
    // A menu lies over the mission: it stands still, and a pad button that is still down when the menu closes does
    // nothing until it was let go.
    void menu_opened() {
        pause();
        pad_spent_ = 0xFFFF;
    }
    void set_controls(fcop::Bindings bindings) { bindings_ = std::move(bindings); }
    void set_volumes(const fcop::Volumes& volumes);
    // The secret weapons: what the saved game has found, before the first step, and what it has after the mission,
    // won or not (script variables 35 to 37: gun, heavy, special).
    void secrets(const bool (&found)[3]);
    bool found(int slot) const { return script_->machine().variable(kSecretVariable + slot) != 0; }
    // One step of the cheat keys: F1 to F6 as bits 0 to 5, and F10. update() reads them from the keyboard.
    // true when this step applied a cheat.
    bool cheat_keys(unsigned keys, bool f10);
    // Where walk_to gets a way from: a test hands out those of an earlier run (tests/way_book.h).
    using Search =
        std::function<std::vector<fcop::Move>(const fcop::World&, const fcop::Player&, float x, float z, float reach)>;
    void search_with(Search search) { search_ = std::move(search); }
    // For tests.
    int ticks() const { return ticks_; }
    fcop::hud::State hud_state() const;
    const fcop::Combat& combat() const { return *combat_; }
    const fcop::Effects& effects() const { return *effects_; }
    const fcop::ScriptMachine& scripts() const { return script_->machine(); }
    fcop::ScriptMachine& memory() { return script_->machine(); }  // to order what a test has not earned
    void post(int op, int to, int what, int value) { script_->post(op, to, what, value); }
    // The armour is gone: the next steps end in the restart. For scripts and tests.
    void die() { player_.health = 0; }
    // The power-up of all three weapons, as if just picked up. For scripts and tests.
    void boost() { combat_->give(fcop::kPowerGun | fcop::kPowerHeavy | fcop::kPowerSpecial, -1, player_); }
    // The scripts have ended the mission with success; it stands still from then on. A failed one begins again, a
    // match of Precinct Assault stops at its result screen either way.
    bool won() const { return won_; }
    // The mission or the match is decided: the autopilot stops.
    bool over() const { return won_ || result_.has_value(); }
    bool precinct() const { return precinct_; }
    // The result screen of a match, or nullptr. There the map key plays again, the next level after a win, and the
    // camera key leaves.
    const fcop::hud::Result* result() const { return result_ ? &*result_ : nullptr; }
    bool leaving() const { return leaving_; }
    // The level (0 to 9) of a match that has just been won, once; -1 else.
    int take_win() { return std::exchange(win_, -1); }
    // This was the last match here: both keys leave.
    void last_match() { last_ = true; }
    // The state the scripts, the gates and the actors are in, as text: equal for equal states.
    std::string state() const;
    // Asks for a radio message by the name of its stream; false when the mission has none of that name.
    bool radio(const std::string& name);
    std::string where() const;

private:
    static constexpr int kSecretVariable = 35;

    void start();
    void cheat(fcop::Cheat which);
    // The match is decided: what its result screen says.
    void finish();
    void place_walker();
    void step(unsigned buttons, int turn);
    // The parts of a step.
    void step_result(unsigned pressed);
    void toggle_map();
    void move_all(unsigned buttons, unsigned pressed, int turn);
    void play_effects();
    void fit_walker_bounds();
    void end_or_restart();
    // What a command fires at the locked target: the gun, and the heavy weapon at what is worth it.
    unsigned arms() const;
    // Starts and ends the sounds that go on: the walker's own and those of the actors around it.
    void run_loops();
    void hush();  // ends them all: the mission stands still
    void run_music();
    // A step of a command, filmed.
    void act(unsigned buttons, int turn);
    void animate();
    void cast_shadows(const std::vector<fcop::Part>& walker, float time);
    // Of the radio message on show, or nullptr.
    const std::uint32_t* radio_picture() const;
    // A model of the player actor, nullptr when the mission has none in that slot.
    const fcop::Model* model(std::size_t slot) const;
    int legs_frame(const fcop::Model& legs) const;
    std::vector<fcop::Part> walker_parts(const fcop::Lean& lean) const;
    void eject_pilot();
    fcop::Vec3 cockpit_point() const;
    void hang_effects();
    void scroll_map(unsigned buttons);
    // Lets the radio go on and starts the voice of a message that begins.
    void run_radio(int ticks);
    // Radar bytes and marks of the actors as they are now.
    void read_radar();
    // What the mission script did, for the developer log.
    void say_script();
    // How radar and map show an instance, nothing when they do not.
    std::optional<fcop::hud::Contact> contact(const fcop::Instance& i) const;
    // The frame: the mission with its displays, or the map.
    bool render(int width, int height);

    int opponent_ = 0;  // the level of Sky Captain
    fcop::Window& window_;
    Level level_;
    fcop::Scene fresh_;  // the scene as the mission starts
    std::unique_ptr<fcop::World> world_;
    std::unique_ptr<fcop::TerrainView> view_;
    fcop::Actor actor_;  // the player's
    fcop::Player player_;
    std::unique_ptr<fcop::Enemies> enemies_;
    std::unique_ptr<fcop::Combat> combat_;
    std::unique_ptr<fcop::Movers> movers_;
    std::unique_ptr<fcop::ForceFields> fields_;
    std::unique_ptr<fcop::Effects> effects_;
    std::unique_ptr<fcop::Ground> ground_;          // the floors of the map, for the beams that end on them
    std::set<std::uint32_t> met_;                   // actors that are there, their first effects hang
    std::set<std::pair<std::uint32_t, int>> hung_;  // actor and effect
    fcop::Voices voices_;
    std::map<std::uint32_t, int> loops_;       // going on: the sound code by actor, 0 the walker
    std::map<std::uint32_t, int> own_sounds_;  // of the actors that make one as long as they are there
    std::unique_ptr<fcop::Radio> radio_;
    std::unique_ptr<fcop::Voices> speaker_;  // of the radio, apart from the effects
    MissionMusic music_;
    fcop::Volumes volumes_;
    std::unique_ptr<fcop::Supplies> supplies_;
    std::unique_ptr<fcop::Triggers> script_;
    fcop::ChaseCamera camera_;
    fcop::SceneMesh still_, moving_;
    fcop::SceneMesh sorted_;  // of still_, for its cover: see cover_standing
    fcop::Bindings bindings_;
    std::uint16_t pad_spent_ = 0;  // buttons that belong to the menu until they are let go
    fcop::Loadout weapons_;
    int difficulty_;
    bool destroyed_ = false;  // still_ has to be built again
    bool won_ = false;
    bool thrifty_ = false;  // the autopilot saves its rounds: it fires only with a clear line to what it is locked on
    bool saving_ = false;   // and it keeps the heavy weapon for blast
    fcop::CheatKeys cheat_keys_;
    bool unhurt_ = false, super_jump_ = false, black_ = false;  // cheats, until the mission begins again
    Say say_;
    // How radar and map show the actors of the file, by number.
    struct Shown {
        int byte = 0;           // radar_byte()
        std::uint32_t gun = 0;  // the model of a turret's gun, 0 for all others
    };
    std::map<std::uint32_t, Shown> shown_;
    std::vector<fcop::Marker> markers_;
    fcop::Overlay overlay_;
    // The map screen: where it looks and how fast it scrolls.
    bool map_ = false;
    float map_east_ = 0, map_south_ = 0;
    int scroll_east_ = 0, scroll_south_ = 0;
    int map_ticks_ = 0;  // the blinking goes on while the mission stands still
    unsigned held_ = 0;  // the buttons of the step before
    int ticks_ = 0, ms_left_ = 0, dead_ = 0;
    std::optional<fcop::Shot> pilot_;  // on his way out of a dead walker
    int flash_ = 0;                    // of a teleporter, fading
    int drag_from_ = 0, drag_ = 0;
    bool dragging_ = false;
    int restarts_ = 0;
    bool precinct_ = false;
    std::optional<fcop::hud::Result> result_;
    bool leaving_ = false, last_ = false;
    int win_ = -1;
    int walking_ = 0, hovering_ = 0;  // ticks the walker was one or the other
    std::function<void()> picture_;
    Search search_ = [](const fcop::World& world, const fcop::Player& from, float x, float z, float reach) {
        return fcop::find_way(world, from, x, z, reach);
    };
    int every_ = 1, filmed_ = 0;
};

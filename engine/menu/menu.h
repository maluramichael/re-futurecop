#pragma once
#include <string>
#include <vector>

#include "data/menu_art.h"

namespace fcop {

constexpr int kMenuWidth = 640, kMenuHeight = 480;

// What the player picked. Defaults are those of the original's "new game" (docs/menue.md).
struct Choice {
    bool crime_war = true;  // false: Precinct Assault
    int players = 1;
    int difficulty[2] = {1, 1};                 // 0 hard, 1 normal, 2 easy
    int weapon[2][3] = {{0, 0, 0}, {0, 0, 0}};  // per player: gun, heavy, special
    int mission = 0;                            // Crime War, 0..7 in play order
    int arena = 1;                              // Precinct Assault, 0..5
    int progress = 0;                           // Crime War missions completed, 0..8
    int beaten[6] = {};                         // Precinct Assault: highest opponent level beaten per arena
    int opponent[6] = {};                       // Precinct Assault: opponent level picked per arena, 0..9
    bool secret[3] = {};                        // the fifth weapon of gun, heavy and special has been found
};

// The mission container and loading picture of a choice (names in FCopLAPD/missions), and the film after its end.
struct MissionFiles {
    const wchar_t* container;
    const wchar_t* loading_picture;
    const char* film;
};
MissionFiles mission_files(const Choice& choice);
// Mission 7 is two maps: the files of the one that follows the won first one, nullptr after every other. Program:
// 0x40a670, there is no film in between.
const MissionFiles* second_part(const std::wstring& container);

// What the game starts without: pictures, relative to the game folder, and the names of the films (without ".mpg").
struct OptionalFiles {
    std::vector<std::wstring> pictures;
    std::vector<std::wstring> films;
};
OptionalFiles optional_files();

// A level of the teleporter (app/internal_menu.h): where the menu would have to stand to start it.
struct Destination {
    std::string name;  // as the teleporter shows it
    std::wstring container;
    bool crime_war = true;
    int index = 0;        // Choice::mission or Choice::arena
    bool second = false;  // the second map of mission 7
};
// Every level of the menu whose mission file is in the folder, in play order.
std::vector<Destination> destinations(const std::wstring& root);

enum class MenuAction { None, NewGame, Load, Save, Host, Join, Preferences, Quit, Film, Start };

struct MenuResult {
    MenuAction action = MenuAction::None;
    const char* film = nullptr;  // file name without folder and ".mpg", for MenuAction::Film
    int sound = -1;              // menu sound 0..8, -1 none
};

// One rectangle of the menu that reacts to the mouse.
struct Widget {
    int id = 0;  // see menu.cpp
    int x = 0, y = 0, w = 0, h = 0;
    int normal = 0, pressed = 0;  // picture ids, 0 draws nothing
};

// The one menu screen of the original: actions and mission map on top, weapon panels below. Coordinates are those
// of the 640x480 screen. No window, no sound: results say what should happen.
class Menu {
public:
    explicit Menu(const MenuArt& art) : art_(art) {}

    Choice choice;

    MenuResult move(int x, int y);
    MenuResult press(int x, int y);
    MenuResult release(int x, int y);
    void tick(int ms);  // weapon animations
    void compose(Image& out) const;
    void reset() { choice = Choice(); }

    // The clickable rectangles of the current state, in drawing order.
    std::vector<Widget> widgets() const;

private:
    Widget widget(int id, int x, int y, int normal, int pressed) const;
    MenuResult activate(int id);
    MenuResult push_button(int id);
    int hit(int x, int y) const;  // index into widgets(), -1 none
    bool locked_weapon(int slot, int index) const;

    const MenuArt& art_;
    int held_ = -1;  // id of the button the mouse went down on
    bool inside_ = false;
    int frame_ = 0, elapsed_ = 0;
};

// Widget ids. kPlayers is the button labelled "mode" (one or two players), kMap the one labelled "map" (Crime War
// or Precinct Assault).
enum : int {
    kNewGame,
    kLoad,
    kSave,
    kHost,
    kJoin,
    kPreferences,
    kHelp,
    kQuit,
    kPlayers,
    kMap,
    kBriefing,
    kStart,
    kZone,  // kZone + 0..7
    kZoneFilm = kZone + 8,
    kWeaponNext,  // + player * 3 + slot
    kWeaponPrevious = kWeaponNext + 6,
    kHarder = kWeaponPrevious + 6,  // + player
    kEasier = kHarder + 2,
    kOpponentUp = kEasier + 2,
    kOpponentDown,
};

}  // namespace fcop

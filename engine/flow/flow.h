#pragma once
#include <functional>
#include <string>
#include <vector>

#include "gfx/image.h"
#include "menu/menu.h"

namespace fcop {

// From the start of the program to the start of a mission, in the order of the original: legal notice, logo and
// intro film, menu, loading picture of the chosen mission. No window, no sound, no films: the program shows what
// compose() draws, plays film() and reports its end.
enum class Screen { Legal, Film, Menu, Loading, Done };
enum class Question { NewGame, Quit };

// What the player has after a jump of the teleporter: what they carry, what a new game starts with, or the hidden
// weapon of every slot.
enum class Kit { Carried, Fresh, Full };
// The choice of the menu for a jump from `now` to a level.
Choice jump_choice(const Choice& now, const Destination& to, Kit kit);

class Flow {
public:
    // root is the folder with missions\. confirm asks the player before something is thrown away.
    Flow(const MenuArt& art, std::wstring root, bool skip_intro, std::function<bool(Question)> confirm);

    Screen screen() const { return screen_; }
    // Screen::Film: name of the film without folder and ".mpg".
    const std::string& film() const { return films_.front(); }
    // Call when the film ended or cannot be played.
    void film_finished();
    // From anywhere to the loading picture of that choice, second: of the second map of mission 7.
    void jump(const Choice& choice, bool second);
    // The mission of the menu's choice is won: it counts as completed, its film runs and the menu follows. The first
    // part of mission 7 leads to the loading picture of the second instead.
    void mission_won();
    // Of the mission to load: the choice of the menu, or its second part.
    MissionFiles files() const;
    // A match of Precinct Assault at this opponent level (0 to 9) is won. It counts when it was the level picked in
    // the menu; true when the arena is beaten for good: then leave_mission() shows its film.
    bool arena_won(int level);
    // The player left the mission: the main screen follows, after a beaten arena its film first.
    void leave_mission();

    // Mouse in the coordinates of the 640x480 screen.
    void move(int x, int y);
    void press(int x, int y);
    void release(int x, int y);
    void confirm_key();  // Enter, Space
    void escape();
    void tick(int ms);

    // The picture of the current screen; black while a film runs.
    void compose(Image& out) const;
    // The menu sound to play now, -1 none.
    int take_sound();

    // What the Save and Load buttons write and read; empty: they do nothing.
    std::wstring save_path;
    // A message for the player, empty: none.
    std::wstring take_message();
    // The player asked for the preferences.
    bool take_preferences();

    Menu menu;

private:
    void play(std::vector<std::string> films, Screen after);
    void apply(const MenuResult& result);
    void quit();
    void start();

    const MenuArt& art_;
    std::wstring root_;
    std::function<bool(Question)> confirm_;
    Screen screen_ = Screen::Menu, after_ = Screen::Menu;
    std::vector<std::string> films_;
    Image still_;  // legal notice or loading picture
    int shown_ms_ = 0;
    int sound_ = -1;
    std::wstring message_;
    bool preferences_ = false;
    bool arena_film_ = false;
    bool second_part_ = false;
};

}  // namespace fcop

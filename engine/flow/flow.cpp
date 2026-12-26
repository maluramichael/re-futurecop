#include "flow/flow.h"

#include <algorithm>
#include <utility>

#include "flow/save.h"

namespace fcop {
namespace {

constexpr int kLegalMs = 3000;

}  // namespace

Flow::Flow(const MenuArt& art, std::wstring root, bool skip_intro, std::function<bool(Question)> confirm)
    : menu(art), art_(art), root_(std::move(root)), confirm_(std::move(confirm)) {
    if (skip_intro) return;
    // The file is 640x512; its lower rows are empty and fall off the screen.
    Image legal;
    if (load_bmp(root_ + L"\\missions\\Legal_E.BMP", legal)) {
        still_ = {kMenuWidth, kMenuHeight, std::vector<uint32_t>(static_cast<size_t>(kMenuWidth) * kMenuHeight, 0)};
        blit(still_, legal, 0, 0);
        screen_ = Screen::Legal;
        films_ = {"ea_logo", "intro"};
    } else {
        play({"ea_logo", "intro"}, Screen::Menu);
    }
}

Choice jump_choice(const Choice& now, const Destination& to, Kit kit) {
    Choice c = now;
    if (kit == Kit::Fresh) {
        c = Choice();
        for (int p = 0; p < 2; ++p) c.difficulty[p] = now.difficulty[p];
    } else if (kit == Kit::Full) {
        c.progress = 8;
        for (bool& found : c.secret) found = true;
        for (auto& player : c.weapon)
            for (int& weapon : player) weapon = 4;
    }
    c.crime_war = to.crime_war;
    (to.crime_war ? c.mission : c.arena) = to.index;
    return c;
}

void Flow::jump(const Choice& choice, bool second) {
    menu.choice = choice;
    second_part_ = second;
    arena_film_ = false;
    start();
}

void Flow::play(std::vector<std::string> films, Screen after) {
    films_ = std::move(films);
    after_ = after;
    screen_ = Screen::Film;
}

void Flow::film_finished() {
    if (screen_ != Screen::Film) return;
    films_.erase(films_.begin());
    if (films_.empty()) screen_ = after_;
}

MissionFiles Flow::files() const {
    const MissionFiles first = mission_files(menu.choice);
    return second_part_ ? *second_part(first.container) : first;
}

void Flow::mission_won() {
    Choice& c = menu.choice;
    if (!second_part_ && second_part(mission_files(c).container)) {
        second_part_ = true;
        start();
        return;
    }
    second_part_ = false;
    // Kept until the player saves, as in the original.
    if (c.crime_war) c.progress = std::max(c.progress, c.mission + 1);
    play({mission_files(c).film}, Screen::Menu);
}

bool Flow::arena_won(int level) {
    Choice& c = menu.choice;
    int &beaten = c.beaten[c.arena], &chosen = c.opponent[c.arena];
    // Program: only a win at the picked level counts, and only when that is the highest one or all are beaten.
    if (level != chosen || (beaten > chosen && beaten != 10)) return false;
    if (beaten < 9) {
        ++beaten;
        ++chosen;
        return false;
    }
    beaten = 10;
    return arena_film_ = true;
}

void Flow::leave_mission() {
    screen_ = Screen::Menu;
    second_part_ = false;
    if (std::exchange(arena_film_, false)) play({mission_files(menu.choice).film}, Screen::Menu);
}

void Flow::quit() {
    if (confirm_(Question::Quit)) play({"credits"}, Screen::Done);
}

void Flow::start() {
    const MissionFiles files = this->files();
    still_ = {kMenuWidth, kMenuHeight, std::vector<uint32_t>(static_cast<size_t>(kMenuWidth) * kMenuHeight, 0)};
    Image picture;
    if (load_bmp(root_ + L"\\missions\\" + files.loading_picture + L".BMP", picture)) blit(still_, picture, 0, 0);
    // The label and the full progress bar, where the original draws them.
    if (const Image* label = menu_picture(art_, 176)) blit(still_, *label, 216, 270);
    if (const Image* bar = menu_picture(art_, 177)) blit(still_, *bar, 220, 274);
    screen_ = Screen::Loading;
}

void Flow::apply(const MenuResult& r) {
    if (r.sound >= 0) sound_ = r.sound;
    switch (r.action) {
        case MenuAction::NewGame:
            if (confirm_(Question::NewGame)) menu.reset();
            break;
        case MenuAction::Film:
            play({r.film}, Screen::Menu);
            break;
        case MenuAction::Quit:
            quit();
            break;
        case MenuAction::Start:
            second_part_ = false;
            start();
            break;
        case MenuAction::Save:
            if (save_path.empty()) break;
            message_ = save_game(save_path, menu.choice) ? L"Game saved." : L"The game could not be saved.";
            break;
        case MenuAction::Load:
            if (!save_path.empty() && !load_game(save_path, menu.choice)) message_ = L"There is no valid saved game.";
            break;
        case MenuAction::Preferences:
            preferences_ = true;
            break;
        // Network games belong to a later step (docs/plan.md).
        default:
            break;
    }
}

void Flow::move(int x, int y) {
    if (screen_ == Screen::Menu) apply(menu.move(x, y));
}

void Flow::press(int x, int y) {
    if (screen_ == Screen::Menu)
        apply(menu.press(x, y));
    else
        confirm_key();
}

void Flow::release(int x, int y) {
    if (screen_ == Screen::Menu) apply(menu.release(x, y));
}

void Flow::confirm_key() {
    if (screen_ == Screen::Film) {
        film_finished();
    } else if (screen_ == Screen::Legal) {
        screen_ = Screen::Film;
        after_ = Screen::Menu;
    }
}

void Flow::escape() {
    if (screen_ == Screen::Menu)
        quit();
    else if (screen_ == Screen::Loading)
        screen_ = Screen::Menu;  // until the mission itself exists
    else
        confirm_key();
}

void Flow::tick(int ms) {
    if (screen_ == Screen::Menu) menu.tick(ms);
    if (screen_ != Screen::Legal) return;
    shown_ms_ += ms;
    if (shown_ms_ >= kLegalMs) confirm_key();
}

void Flow::compose(Image& out) const {
    if (screen_ == Screen::Menu) {
        menu.compose(out);
    } else if (screen_ == Screen::Legal || screen_ == Screen::Loading) {
        out = still_;
    } else {
        out = {kMenuWidth, kMenuHeight, std::vector<uint32_t>(static_cast<size_t>(kMenuWidth) * kMenuHeight, 0)};
    }
}

std::wstring Flow::take_message() {
    return std::exchange(message_, {});
}

bool Flow::take_preferences() {
    return std::exchange(preferences_, false);
}

int Flow::take_sound() {
    return std::exchange(sound_, -1);
}

}  // namespace fcop

// Layout and picture ids are facts about the original's menu (docs/menue.md), checked against febmp.bin of the own
// copy. All picture ids count from 1.
#include "menu/menu.h"

#include <algorithm>

#include "core/os.h"

namespace fcop {
namespace {

struct Spot {
    int x, y, normal, pressed;
};

// The buttons of the upper half, in the order of the widget ids kNewGame..kStart.
constexpr Spot kTop[] = {{68, 32, 82, 83},  {68, 62, 63, 64},  {68, 92, 135, 136}, {68, 147, 43, 44},
                         {68, 177, 50, 51}, {68, 229, 92, 93}, {68, 259, 35, 36},  {68, 289, 98, 99},
                         {465, 62, 76, 77}, {465, 32, 69, 70}, {275, 291, 7, 8},   {420, 291, 130, 132}};

// Map zones: position and the picture of the selected zone. Item order is the mission order.
struct Zone {
    int x, y, selected, label;
};
constexpr Zone kCrimeZones[] = {{442, 97, 27, 26},  {376, 103, 151, 150}, {425, 182, 61, 133}, {443, 230, 142, 38},
                                {457, 148, 34, 55}, {472, 198, 134, 58},  {395, 208, 59, 140}, {489, 230, 62, 60}};
constexpr Zone kArenaZones[] = {{321, 145, 90, 91},   {490, 171, 139, 138}, {419, 136, 42, 41},
                                {443, 230, 142, 140}, {484, 97, 12, 11},    {342, 165, 10, 9}};
constexpr int kSecretArena = 5;

struct Mission {
    const wchar_t* container;
    const wchar_t* loading_picture;
    const char* briefing;
    const char* after;  // film shown when the mission is won, and again from the map
};
constexpr Mission kCrime[] = {{L"M2C", L"LdGrf", "brief1", "po_griff"},   {L"M3A", L"LdCuc", "brief2", "po_zuma"},
                              {L"M3B", L"LdMaw", "brief3", "po_walka"},   {L"OV", L"LdOV", "brief4", "po_venice"},
                              {L"M1A1", L"LdHg", "brief5", "po_hell"},    {L"Un", L"LdUN", "brief6", "po_studio"},
                              {L"LAX1", L"LdLAX1", "brief7", "po_space"}, {L"M4A1", L"LdLb", "brief8", "po_lbeach"}};
constexpr Mission kArena[] = {
    {L"Slim", L"LdSlim", "multibrf", "po_slim"}, {L"ConFt", L"LdConF", "multibrf", "po_jungle"},
    {L"HK", L"LdHk", "multibrf", "po_hk"},       {L"OVMP", L"LdOVMP", "multibrf", "po_ovmp"},
    {L"Mp", L"Load", "multibrf", "po_mp"},       {L"JOKE", L"LdJk", "multibrf", "po_joke"}};

// Weapon panels: pictures of the weapon icon and its stat card, per slot and weapon.
constexpr int kIcon[3][5] = {{74, 22, 56, 20, 123}, {37, 13, 39, 24, 52}, {78, 143, 88, 137, 28}};
constexpr int kCard[3][5] = {{75, 23, 57, 21, 101}, {40, 14, 45, 25, 53}, {79, 73, 89, 124, 29}};
constexpr int kSlotY[3] = {333, 382, 431};
constexpr int kNextArrow[3][2] = {{32, 33}, {48, 49}, {127, 128}};
constexpr int kPreviousArrow[3][2] = {{30, 31}, {46, 47}, {125, 126}};
constexpr int kAnimation[3][8] = {{87, 129, 160, 161, 162, 163, 164, 165},
                                  {166, 167, 168, 169, 170, 171, 172, 173},
                                  {159, 153, 154, 155, 156, 157, 158, 152}};
constexpr int kDifficultyLabel[3] = {17, 84, 19};
constexpr int kLevel[10] = {103, 105, 106, 107, 108, 109, 110, 111, 112, 104};
constexpr int kOpponentPicture[10] = {113, 115, 116, 117, 118, 119, 120, 121, 122, 114};
constexpr int kFrameMs = 66;

// Weapons open after each completed Crime War mission, one bit per weapon. The fifth of a slot is the secret one, open
// once a mission has set its script variable (Choice::secret), in both modes (program 0x40a260).
constexpr unsigned kCrimeWeapons[9][3] = {{1, 1, 1},  {3, 3, 1},   {3, 3, 3},    {3, 7, 7},   {7, 7, 7},
                                          {7, 7, 15}, {7, 15, 15}, {15, 15, 15}, {15, 15, 15}};
constexpr unsigned kArenaWeapons[3] = {15, 7, 11};

// Menu sounds by what happened.
constexpr int kSoundClick = 0, kSoundStart = 1, kSoundLevel = 2, kSoundNothing = 3, kSoundDifficulty = 4,
              kSoundWeapon = 5, kSoundMode = 6, kSoundPlayers = 7, kSoundUnchanged = 8;

bool is_radio(int id) {
    return id >= kZone && id < kZone + 8;
}

}  // namespace

MissionFiles mission_files(const Choice& c) {
    const Mission& m = c.crime_war ? kCrime[c.mission] : kArena[c.arena];
    return {m.container, m.loading_picture, m.after};
}

const MissionFiles* second_part(const std::wstring& container) {
    static const MissionFiles kTwo{L"LAX2", L"LdLAX2", "po_space"};
    return container == L"LAX1" ? &kTwo : nullptr;
}

OptionalFiles optional_files() {
    OptionalFiles out{{L"missions\\Legal_E.BMP", L"missions\\Load.BMP", L"missions\\LdLAX2.BMP"},
                      {L"ea_logo", L"intro", L"cwrules", L"multibrf", L"po_space", L"credits"}};
    const auto add = [&](const Mission& m) {
        const std::wstring picture = std::wstring(L"missions\\") + m.loading_picture + L".BMP";
        if (std::find(out.pictures.begin(), out.pictures.end(), picture) == out.pictures.end())
            out.pictures.push_back(picture);
        for (const char* film : {m.briefing, m.after}) {
            const std::wstring name = wide(film);
            if (std::find(out.films.begin(), out.films.end(), name) == out.films.end()) out.films.push_back(name);
        }
    };
    for (const Mission& m : kCrime) add(m);
    for (const Mission& m : kArena) add(m);
    return out;
}

std::vector<Destination> destinations(const std::wstring& root) {
    // The places as docs/testing.md names them, in the order of the tables above.
    constexpr const char* kPlaces[] = {"Griffith Park",      "Zuma Beach",  "La Brea Tar Pits", "Venice Beach",
                                       "Hell's Gate Prison", "Studio City", "LAX Spaceport",    "Long Beach"};
    constexpr const char* kArenas[] = {"Proving Grounds", "Urban Jungle", "Hollywood Keys",
                                       "Venice Beach",    "La Cantina",   "Bug Hunt"};
    std::vector<Destination> out;
    const auto add = [&](const std::string& name, const wchar_t* container, bool crime_war, int index, bool second) {
        const std::wstring path = root + L"\\missions\\" + container;
        if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
            out.push_back({name + " (" + utf8(container) + ")", container, crime_war, index, second});
    };
    for (int i = 0; i < 8; ++i) {
        const std::string name = std::to_string(i + 1) + " " + kPlaces[i];
        add(name, kCrime[i].container, true, i, false);
        if (const MissionFiles* next = second_part(kCrime[i].container))
            add(name + " part 2", next->container, true, i, true);
    }
    for (int i = 0; i < 6; ++i) add(std::string("Arena: ") + kArenas[i], kArena[i].container, false, i, false);
    return out;
}

// A widget is as large as its picture, that of the pressed state when nothing is drawn otherwise.
Widget Menu::widget(int id, int x, int y, int normal, int pressed) const {
    Widget w{id, x, y, 0, 0, normal, pressed};
    const Image* picture = menu_picture(art_, normal ? normal : pressed);
    if (picture) {
        w.w = picture->width;
        w.h = picture->height;
    }
    return w;
}

std::vector<Widget> Menu::widgets() const {
    std::vector<Widget> list;
    const bool completed = choice.crime_war ? choice.mission < choice.progress : choice.beaten[choice.arena] >= 10;
    for (int i = kNewGame; i <= kStart; ++i) {
        // Precinct Assault has no briefing button.
        if (i == kBriefing && !choice.crime_war) continue;
        list.push_back(widget(i, kTop[i].x, kTop[i].y, kTop[i].normal, kTop[i].pressed));
    }
    // Weapon panels: player 1 on the left, player 2 mirrored on the right.
    for (int p = 0; p < choice.players; ++p) {
        const int dx = p * 326;  // 479 - 153
        for (int s = 0; s < 3; ++s) {
            list.push_back(widget(kWeaponNext + p * 3 + s, 153 + dx, kSlotY[s], kNextArrow[s][0], kNextArrow[s][1]));
            list.push_back(widget(kWeaponPrevious + p * 3 + s, 153 + dx, kSlotY[s] + 31, kPreviousArrow[s][0],
                                  kPreviousArrow[s][1]));
        }
        list.push_back(widget(kHarder + p, 83 + dx, 453, 5, 6));
        list.push_back(widget(kEasier + p, 3 + dx, 453, 3, 4));
    }
    if (!choice.crime_war && choice.players == 1) {
        list.push_back(widget(kOpponentUp, 416, 453, 5, 6));
        list.push_back(widget(kOpponentDown, 329, 453, 3, 4));
    }
    const Zone* zones = choice.crime_war ? kCrimeZones : kArenaZones;
    const int count = choice.crime_war ? 8 : 6;
    bool all_beaten = true;
    for (int i = 0; i < kSecretArena; ++i) all_beaten = all_beaten && choice.beaten[i] >= 10;
    const int selected = choice.crime_war ? choice.mission : choice.arena;
    for (int i = 0; i < count; ++i) {
        if (!choice.crime_war && i == kSecretArena && !all_beaten) continue;
        // The selected zone keeps its lit picture, the others show the map underneath.
        list.push_back(
            widget(kZone + i, zones[i].x, zones[i].y, i == selected ? zones[i].selected : 0, zones[i].selected));
    }
    if (completed) list.push_back(widget(kZoneFilm, 300, 98, 80, 81));
    return list;
}

int Menu::hit(int x, int y) const {
    const std::vector<Widget> list = widgets();
    int found = -1;
    // Zone rectangles overlap: as in the original the later one wins.
    for (size_t i = 0; i < list.size(); ++i) {
        const Widget& w = list[i];
        if (x >= w.x && y >= w.y && x < w.x + w.w && y < w.y + w.h) found = static_cast<int>(i);
    }
    return found;
}

MenuResult Menu::move(int x, int y) {
    const int i = hit(x, y);
    inside_ = held_ >= 0 && i >= 0 && widgets()[i].id == held_;
    return {};
}

MenuResult Menu::press(int x, int y) {
    const int i = hit(x, y);
    held_ = -1;
    inside_ = false;
    if (i < 0) return {MenuAction::None, nullptr, kSoundNothing};
    const int id = widgets()[i].id;
    if (is_radio(id)) return activate(id);  // zones react to the press
    held_ = id;
    inside_ = true;
    return {};
}

MenuResult Menu::release(int x, int y) {
    move(x, y);
    const int id = held_;
    const bool click = id >= 0 && inside_;
    held_ = -1;
    inside_ = false;
    return click ? activate(id) : MenuResult();
}

bool Menu::locked_weapon(int slot, int index) const {
    if (index == 4) return !choice.secret[slot];
    const unsigned open = choice.crime_war ? kCrimeWeapons[choice.progress][slot] : kArenaWeapons[slot];
    return !(open & (1u << index));
}

MenuResult Menu::activate(int id) {
    MenuResult r{MenuAction::None, nullptr, kSoundClick};
    if (id >= kZone && id < kZone + 8) {
        const int i = id - kZone;
        if (!choice.crime_war)
            choice.arena = i;
        else if (i <= choice.progress)
            choice.mission = i;
        else
            r.sound = kSoundNothing;  // not reached yet
    } else if (id >= kWeaponNext && id < kHarder) {
        const bool next = id < kWeaponPrevious;
        const int at = id - (next ? kWeaponNext : kWeaponPrevious), p = at / 3, s = at % 3;
        int w = choice.weapon[p][s];
        do w = (w + (next ? 1 : 4)) % 5;
        while (w != choice.weapon[p][s] && locked_weapon(s, w));
        r.sound = w == choice.weapon[p][s] ? kSoundUnchanged : kSoundWeapon;
        choice.weapon[p][s] = w;
    } else if (id >= kHarder && id < kOpponentUp) {
        const bool harder = id < kEasier;
        int& d = choice.difficulty[id - (harder ? kHarder : kEasier)];
        d = (d + (harder ? 2 : 1)) % 3;  // wraps like the original
        r.sound = kSoundDifficulty;
    } else if (id == kOpponentUp || id == kOpponentDown) {
        // An opponent level above the highest one beaten in this arena cannot be picked.
        int& level = choice.opponent[choice.arena];
        const int next = level + (id == kOpponentUp ? 1 : -1);
        if (next < 0 || next > 9 || next > choice.beaten[choice.arena]) return r;
        level = next;
        r.sound = kSoundLevel;
    } else {
        r = push_button(id);
    }
    return r;
}

// The buttons that are no zone, weapon, difficulty or opponent level.
MenuResult Menu::push_button(int id) {
    MenuResult r{MenuAction::None, nullptr, kSoundClick};
    switch (id) {
        case kNewGame:
            r.action = MenuAction::NewGame;
            break;
        case kLoad:
            r.action = MenuAction::Load;
            break;
        case kSave:
            r.action = MenuAction::Save;
            break;
        case kHost:
            r.action = MenuAction::Host;
            break;
        case kJoin:
            r.action = MenuAction::Join;
            break;
        case kPreferences:
            r.action = MenuAction::Preferences;
            break;
        case kQuit:
            r.action = MenuAction::Quit;
            break;
        case kHelp:
            r = {MenuAction::Film, choice.crime_war ? "cwrules" : "multibrf", kSoundClick};
            break;
        case kBriefing:
            r = {MenuAction::Film, kCrime[choice.mission].briefing, kSoundClick};
            break;
        case kZoneFilm:
            r = {MenuAction::Film, (choice.crime_war ? kCrime[choice.mission] : kArena[choice.arena]).after,
                 kSoundClick};
            break;
        case kStart:
            r = {MenuAction::Start, nullptr, kSoundStart};
            break;
        case kPlayers:
            choice.players = 3 - choice.players;
            r.sound = kSoundPlayers;
            break;
        case kMap:
            choice.crime_war = !choice.crime_war;
            for (auto& player : choice.weapon)
                for (int& w : player) w = 0;
            r.sound = kSoundMode;
            break;
        default:
            break;
    }
    return r;
}

void Menu::tick(int ms) {
    elapsed_ += ms;
    frame_ = (frame_ + elapsed_ / kFrameMs) % 8;
    elapsed_ %= kFrameMs;
}

void Menu::compose(Image& out) const {
    out.width = kMenuWidth;
    out.height = kMenuHeight;
    out.pixels.assign(static_cast<size_t>(kMenuWidth) * kMenuHeight, 0);
    const auto draw = [&](int id, int x, int y) {
        if (const Image* picture = menu_picture(art_, id)) blit(out, *picture, x, y);
    };

    draw(65, 0, 0);                              // upper half
    draw(66, 0, 324);                            // panel of player 1
    draw(choice.crime_war ? 148 : 149, 6, 346);  // the mech
    if (choice.players == 2) {
        draw(67, 320, 324);
        draw(choice.crime_war ? 147 : 148, 332, 346);
    } else {
        draw(choice.crime_war ? 15 : 68, 320, 324);
    }
    draw(choice.crime_war ? 71 : 72, 296, 95);  // the map

    draw(choice.crime_war ? 16 : 86, 290, 32);
    draw(choice.players, 290, 62);

    for (const Widget& w : widgets()) draw(w.id == held_ && inside_ ? w.pressed : w.normal, w.x, w.y);

    for (int p = 0; p < choice.players; ++p) {
        const int dx = p * 326;
        for (int s = 0; s < 3; ++s) {
            draw(kIcon[s][choice.weapon[p][s]], 104 + dx, kSlotY[s]);
            draw(kCard[s][choice.weapon[p][s]], 176 + dx, kSlotY[s] - 2);
            draw(kAnimation[s][(frame_ + 2) % 8], 154 + dx, kSlotY[s] + 11);
        }
        draw(kDifficultyLabel[choice.difficulty[p]], 18 + p * 326, 453);
    }
    if (!choice.crime_war && choice.players == 1) {
        draw(kLevel[choice.opponent[choice.arena]], 394, 453);
        draw(kOpponentPicture[choice.opponent[choice.arena]], 335, 348);
    }

    const Zone& zone = choice.crime_war ? kCrimeZones[choice.mission] : kArenaZones[choice.arena];
    draw(zone.label, 305, 269);
    if (choice.crime_war ? choice.mission < choice.progress : choice.beaten[choice.arena] >= 10) draw(18, 305, 256);
}

}  // namespace fcop

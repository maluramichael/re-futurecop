#include "futurecop_launcher.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "core/os.h"
#include "core/settings.h"
#include "data/game_data.h"
#include "data/menu_art.h"
#include "re/launcher/command.h"

extern const unsigned char futurecop_title[], futurecop_icon[];
extern const unsigned int futurecop_title_size, futurecop_icon_size;

namespace fcop::launcher {

using namespace re::launcher;
namespace ui = re::launcher::ui;

namespace {

// Draws a part of src enlarged to (x, y) of the picture, its border fading out. The ground of both is black, so the
// brighter pixel wins and the parts may overlap.
void place(Picture& out, const Image& src, const RECT& part, int x, int y, float scale) {
    const int width = static_cast<int>((part.right - part.left - 1) * scale);
    const int height = static_cast<int>((part.bottom - part.top - 1) * scale);
    for (int row = 0; row < height; ++row) {
        for (int column = 0; column < width; ++column) {
            const float from_x = part.left + column / scale, from_y = part.top + row / scale;
            const int left = static_cast<int>(from_x), top = static_cast<int>(from_y);
            const float right = from_x - left, down = from_y - top;
            uint32_t& pixel = out.argb[static_cast<size_t>(y + row) * out.width + x + column];
            const float fade = std::min(1.0f, std::min({column, row, width - 1 - column, height - 1 - row}) / 24.0f);
            for (int shift = 0; shift < 24; shift += 8) {
                const auto at = [&](int i, int j) {
                    return static_cast<float>(src.pixels[static_cast<size_t>(j) * src.width + i] >> shift & 0xFF);
                };
                const float value = (at(left, top) * (1 - right) + at(left + 1, top) * right) * (1 - down) +
                                    (at(left, top + 1) * (1 - right) + at(left + 1, top + 1) * right) * down;
                const uint32_t channel = static_cast<uint32_t>(std::lround(value * fade));
                if (channel > (pixel >> shift & 0xFF)) pixel = (pixel & ~(0xFFu << shift)) | channel << shift;
            }
        }
    }
}

}  // namespace

Info info() {
    return {"re-futurecop", "Future Cop", FUTURECOP_VERSION, "FUTURECOP", {"futurecop"}};
}

ui::Theme theme() {
    ui::Theme t;
    t.dark = ui::rgb(0x1C2C4A);  // the tile of the icon, its cyan as main colour
    t.light = ui::rgb(0xE8F6F5);
    t.main = ui::rgb(0x5FE0D8);
    t.on_main = ui::rgb(0x08131F);
    t.hot = ui::rgb(0xB6F4EF);
    t.table = ui::rgb(0x060A14);
    t.play = ui::rgb(0xC4161C);
    t.on_play = ui::rgb(0xFFFFFF);
    ui::decode_png(futurecop_title, futurecop_title_size, &t.title);
    ui::decode_png(futurecop_icon, futurecop_icon_size, &t.icon);
    t.folder_hint = "Your Future Cop CD or an installation with FCopLAPD\\missions.";
    t.piece_lines = {{"game", "How it starts"}, {"picture", "Window and size"}, {"controls", "Modern or original"}};
    return t;
}

Picture Launcher::title_picture() {
    if (!folder_state().ok) return {};
    MenuArt art;
    const GameData game = find_game_data(wide(folder()));
    // The last picture of febmp.bin: the badge between hover and walker on black, text above and below.
    constexpr size_t kAd = 177;
    if (!load_menu_art(game.root + L"\\febmp.bin", art) || art.size() <= kAd) return {};
    const Image& ad = art[kAd];
    if (ad.width != 640 || ad.height != 480) return {};
    // The three without the text, arranged upright: the machines below the name, the badge in the middle, where the
    // open box still shows it, and nothing but black under Play.
    Picture out{640, 800, std::vector<uint32_t>(640 * 800, 0xFF000000u)};
    place(out, ad, {35, 170, 201, 301}, 30, 185, 1.6f);     // hover
    place(out, ad, {465, 118, 626, 306}, 360, 140, 1.6f);   // walker
    place(out, ad, {205, 147, 436, 318}, 142, 372, 1.55f);  // badge
    return out;
}

bool Launcher::save() {
    const std::string& named = switches().ini;
    if (!background() || !named.empty()) load_settings(wide(named.empty() ? join_path(dir(), "futurecop.ini") : named));
    return re::launcher::Launcher::save();
}

void Launcher::declare() {
    texts.language = "en";  // the labels of this game have no other language yet, a mix of two reads badly
    IniSpec game{"game", "futurecop.ini"};
    game.ansi = true;         // the engine reads it with the functions of Windows
    game.beside_only = true;  // and only beside its exe
    add_ini(game);

    // The engine reads the file itself. An unattended run of it takes nothing but data= from there, so only then the
    // launcher hands the settings on as switches; otherwise a switch would beat the Preferences of the running game.
    const auto unattended = [this](const Model&) { return background(); };
    const auto setting = [&](const char* page, Kind kind, const char* id, const char* label,
                             const char* key) -> Control& {
        return model.add(page, kind, id, label).stored("game", "futurecop", key).passed_when(unattended);
    };

    model.add("", Kind::Path, "game_dir", "Game folder").stored("game", "futurecop", "data").as_switch("-data");

    model.add_page("game", "Game");
    setting("game", Kind::Check, "skip_intro", "Skip legal notice, logo and intro", "skip_intro")
        .with_default("1")
        .as_flag({"-skipintro"});

    model.add_page("picture", "Picture");
    Control& size = model.add("picture", Kind::Choice, "size", "Window size");
    size.choices.push_back({"0x0", "Automatic"});
    for (const char* s : {"640x480", "960x720", "1280x960", "1440x1080", "1600x1200", "1920x1440"}) {
        std::string label = s;
        label.replace(label.find('x'), 1, " x ");
        size.choices.push_back({s, label});
    }
    size.editable = true;
    size.with_default("0x0")
        .with_help("Automatic is the largest whole multiple of 640x480 that fits the screen.")
        .stored_size("game", "futurecop", "width", "height")
        .as_switch("-res")
        .passed_when(unattended);
    size.arg.none = "0x0";
    setting("picture", Kind::Check, "fullscreen", "Borderless full screen", "window")
        .with_words("borderless", "window")
        .with_help("Alt+Enter toggles it while the game runs.")
        .as_flag({"-fullscreen"}, {"-windowed"});
    setting("picture", Kind::Check, "integer_scale", "Scale by whole numbers only", "integer_scale")
        .as_flag({"-integer"});
    setting("picture", Kind::Check, "borders", "Blurred borders", "borders")
        .with_words("blur", "black")
        .with_default("blur")
        .with_help("Beside the 4:3 picture; off is black.")
        .as_flag({"-borders", "blur"}, {"-borders", "black"});

    model.add_page("controls", "Controls");
    setting("controls", Kind::Choice, "controls", "Key layout", "controls")
        .with_choices({{"modern", "Modern (W A S D)"}, {"original", "Original (number pad)"}})
        .with_default("modern")
        .with_help("Modern: W S A D, Q E side step, Space jump, F transform. Original: number pad, Z jump.")
        .as_switch("-controls");

    // For one start only: passed to the game, never stored (but the last one, which the players' files have).
    model.add_page("workshop", "Workshop", true);
    const char* const once = "For one start";
    const auto level = [](const Model& m) { return m.value("-level").empty(); };
    const auto viewer = [level](const Model& m) {
        return level(m) || m.checked("-play") ? "Only with a mission and without playing it." : "";
    };
    Control& mission = model.add("workshop", Kind::Choice, "-level", "Open a mission file");
    mission.choices.push_back({"", "Start at the menu"});
    for (const char* name :
         {"M2C", "M3A", "M3B", "OV", "LAX1", "LAX2", "M1A1", "M4A1", "ConFt", "HK", "Mp", "OVMP", "Slim", "Un", "JOKE"})
        mission.choices.push_back({name, name});
    mission.editable = true;
    mission.in_group(once).with_help("A free camera over the map.").as_switch("-level");
    model.add("workshop", Kind::Check, "-play", "Play it without the menu")
        .in_group(once)
        .as_flag({"-play"})
        .disabled_when([level](const Model& m) { return level(m) ? "Choose a mission first." : ""; });
    Control& difficulty = model.add("workshop", Kind::Choice, "-difficulty", "Difficulty");
    difficulty.choices = {{"", "As chosen in the menu"}, {"0", "Hard"}, {"1", "Normal"}, {"2", "Easy"}};
    difficulty.in_group(once).with_help("Without the menu it is normal.").as_switch("-difficulty");
    model.add("workshop", Kind::Number, "-opponent", "Precinct Assault opponent")
        .in_group(once)
        .with_range(0, 9, 1)
        .with_help("Its level on a Precinct Assault map played without the menu, 0 to 9.")
        .as_switch("-opponent")
        .disabled_when([](const Model& m) { return m.checked("-play") ? "" : "Play a mission without the menu."; });
    model.find("-opponent")->whole = true;
    model.add("workshop", Kind::Text, "-weapons", "Weapons")
        .in_group(once)
        .with_help("Gun, heavy and special weapon as the menu counts them, 0 to 4: 0 3 0.")
        .as_switch("-weapons")
        .with_check([](const Model&, const std::string& v) {
            int a, b, c, end = 0;
            const bool three = std::sscanf(v.c_str(), "%d %d %d %n", &a, &b, &c, &end) == 3 && !v[end];
            return v.empty() || (three && std::min({a, b, c}) >= 0 && std::max({a, b, c}) <= 4)
                       ? std::string()
                       : "Weapons: three numbers from 0 to 4 with spaces.";
        });
    model.add("workshop", Kind::Text, "-camera", "Free camera")
        .in_group(once)
        .with_help("x,y,z,yaw,pitch and a field of view if you like.")
        .as_switch("-camera")
        .disabled_when(viewer)
        .with_check([](const Model&, const std::string& v) {
            float f[5];
            return v.empty() || std::sscanf(v.c_str(), "%f,%f,%f,%f,%f", f, f + 1, f + 2, f + 3, f + 4) == 5
                       ? std::string()
                       : "Free camera: x,y,z,yaw,pitch with commas.";
        });
    model.add("workshop", Kind::Number, "-model", "Show one model only")
        .in_group(once)
        .with_range(0, 100000, 1)
        .with_help("Its number in the mission, Enter or Space shows the next one.")
        .as_switch("-model")
        .disabled_when(viewer);
    model.find("-model")->whole = true;
    model.add("workshop", Kind::Number, "-time", "Animation time")
        .in_group(once)
        .with_range(0, 100000, 1)
        .with_help("Seconds, for a picture or a script.")
        .as_switch("-time")
        .disabled_when(viewer);
    Control& script = model.add("workshop", Kind::Path, "-script", "Script");
    script.path_kind = PathKind::OpenFile;
    script.filter = "Script|*.route;*.txt|All files|*.*";
    script.in_group(once).with_help("Plays its inputs unseen and ends.").as_switch("-script");
    Control& shot = model.add("workshop", Kind::Path, "-shot", "Save the first picture");
    shot.path_kind = PathKind::SaveFile;
    shot.filter = "Picture|*.bmp";
    shot.in_group(once).with_help("Unseen, ends after it.").as_switch("-shot");
    model.add("workshop", Kind::Check, "-quit", "End after the first picture").in_group(once).as_flag({"-quit"});
    model.add("workshop", Kind::Text, "launcher_args", "Extra switches")
        .in_group("Every start")
        .with_help("Added to the command line as typed.")
        .stored("game", "futurecop", "launcher_args")
        .as_switch("", Form::Raw);
}

FolderState Launcher::check_folder(const std::string& folder) {
    if (folder.empty()) return {false, Severity::Error, tr("Choose the folder of your CD or installation.")};
    const GameData game = find_game_data(wide(folder));
    if (game.error.empty()) return {true, Severity::Ok, tr("Ready to play.")};
    std::string why = utf8(game.error);
    why = why.substr(0, why.find("\nChoose"));  // the advice of the game to its own player, here the field says it
    std::replace(why.begin(), why.end(), '\n', ' ');
    return {false, Severity::Error, why};
}

// As the engine reads the file (core/settings.cpp), so that a box shows what the game will do.
std::optional<std::string> Launcher::read_value(const Control& control, const IniFile& ini, const IniRef& ref) {
    std::optional<std::string> value = ini.get(ref.section, ref.key);
    if (!value || value->empty()) return std::nullopt;
    const auto word = [&](const char* one, const char* other) {
        return std::string(iequals(*value, one) ? one : other);
    };
    if (control.id == "fullscreen") return word("borderless", "window");
    if (control.id == "borders") return word("black", "blur");
    if (control.id == "controls") return word("original", "modern");
    if (control.id == "skip_intro" || control.id == "integer_scale")
        return std::string(std::atoi(value->c_str()) ? "1" : "0");
    if (control.id == "size") {
        const int width = std::atoi(ini.get(ref.section, "width").value_or("").c_str());
        const int height = std::atoi(ini.get(ref.section, "height").value_or("").c_str());
        if (width <= 0 || height <= 0) return std::string("0");  // the game takes its own size then
        return std::to_string(ref.key == "width" ? width : height);
    }
    return value;
}

// "data=" empty means the folder of the exe and stays so, wherever the program is moved.
bool Launcher::write_value(const Control& control, IniFile& ini, const std::string& ini_id) {
    if (control.id == "game_dir" && iequals(control.value, dir()))
        return ini.set(control.ini[0].section, control.ini[0].key, "");
    return re::launcher::Launcher::write_value(control, ini, ini_id);
}

// The engine takes the three weapons as three arguments.
std::vector<std::string> Launcher::arguments() {
    std::vector<std::string> out = model.arguments();
    const auto at = std::find(out.begin(), out.end(), "-weapons");
    if (at != out.end() && at + 1 != out.end()) {
        const std::vector<std::string> three = split_command_line(*(at + 1));
        const auto next = out.erase(at + 1);
        out.insert(next, three.begin(), three.end());
    }
    return out;
}

}  // namespace fcop::launcher

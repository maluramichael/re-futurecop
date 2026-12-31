#include "futurecop_launcher.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "core/os.h"
#include "core/settings.h"
#include "data/game_data.h"
#include "platform/bindings.h"
#include "re/key_names.h"
#include "re/launcher/command.h"
#include "re/launcher/performance.h"

extern const unsigned char futurecop_title[], futurecop_lettering[], futurecop_spine[], futurecop_icon[];
extern const unsigned int futurecop_title_size, futurecop_lettering_size, futurecop_spine_size, futurecop_icon_size;

namespace fcop::launcher {

using namespace re::launcher;
namespace ui = re::launcher::ui;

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
    ui::decode_png(futurecop_lettering, futurecop_lettering_size, &t.lettering);
    ui::decode_png(futurecop_spine, futurecop_spine_size, &t.spine);
    ui::decode_png(futurecop_icon, futurecop_icon_size, &t.icon);
    t.folder_hint = "Your Future Cop CD or an installation with FCopLAPD\\missions.";
    t.piece_lines = {{"game", "How it starts"},
                     {"picture", "Window and size"},
                     {"sound", "How loud"},
                     {"controls", "Modern or original"}};
    return t;
}

namespace {

// A row per action for the keyboard and one for the gamepad, empty: as the layout.
void add_bindings(Model& model) {
    std::vector<std::string> names;
    for (int key = 1; key <= 0xFF; ++key)
        if (can_bind(key)) names.push_back(re::key_list_text({key}));
    for (const ActionSetting& a : kActionSettings) {
        Control& keys = model.add("controls", Kind::Keys, a.key, a.label)
                            .stored("game", "futurecop", a.key)
                            .in_group("Your own keys (empty: as the layout)");
        keys.key_names = names;
    }
    std::vector<Choice> buttons = {{"", "As the layout"}};
    for (const char* name : kPadInputNames) buttons.push_back({name, name});
    for (const ActionSetting& a : kActionSettings)
        model.add("controls", Kind::Choice, a.pad, a.label)
            .stored("game", "futurecop", a.pad)
            .in_group("Your own gamepad buttons")
            .with_choices(buttons);
}

}  // namespace

std::string View::key_name(const ui::KeyInput& input) const {
    const int key = input.code ? input.code : re::key_from_name(input.name);
    return can_bind(key) ? re::key_list_text({key}) : std::string();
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
    add_performance_display(model, "picture", "game", "futurecop");

    model.add_page("sound", "Sound");
    for (const VolumeSetting& v : kVolumeSettings) {
        Control& volume = model.add("sound", Kind::Slider, v.key, v.label)
                              .stored("game", "futurecop", v.key)
                              .with_range(0, 100, 5)
                              .with_default(std::to_string(Settings{}.*v.value));
        volume.whole = true;
        if (v.value == &Settings::master_volume) volume.with_help("The clicks of the menu stay as they are.");
        if (v.value == &Settings::sfx_volume)
            volume.with_help("50 is the level the original starts with, for music, radio and films too.");
    }

    model.add_page("controls", "Controls");
    setting("controls", Kind::Choice, "controls", "Key layout", "controls")
        .with_choices({{"modern", "Modern (W A S D)"}, {"original", "Original (number pad)"}})
        .with_default("modern")
        .with_help("Modern: W S A D, Q E side step, Space jump, F transform. Original: number pad, Z jump.")
        .as_switch("-controls");
    Control& menu_key = setting("controls", Kind::Choice, "menu_key", "Key of the menu in the game", "menu_key");
    for (int f = 1; f <= 12; ++f) menu_key.choices.push_back({"F" + std::to_string(f), "F" + std::to_string(f)});
    menu_key.with_default("F10")
        .with_help("Settings while you play. F10 held with F1 to F5 types the cheats of the original.")
        .as_switch("-menukey");

    add_bindings(model);

    // For one start only: passed to the game, never stored (but the last one, which the players' files have).
    model.add_page("workshop", "Workshop", true);
    setting("workshop", Kind::Check, "cheats", "Teleporter for testers", "cheats")
        .in_group("Testing")
        .with_help("In the game F10 opens a menu that takes you into every level.")
        .as_flag({"-cheats"});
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
    difficulty.choices = {{"", "From the menu"}, {"0", "Hard"}, {"1", "Normal"}, {"2", "Easy"}};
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
    const char* const videos = "Video of the autopilot";
    Control& video = model.add("workshop", Kind::Path, "-showcase-record", "Record the run as a video");
    video.path_kind = PathKind::SaveFile;
    video.filter = "Video|*.mp4";
    video.in_group(videos)
        .with_help(
            "Unseen, 1920 x 1080, needs ffmpeg. Every mission, or the mission file chosen above. Ends by itself.")
        .as_switch("-showcase-record");
    const auto no_video = [](const Model& m) { return m.value("-showcase-record").empty() ? "Record a video." : ""; };
    model.add("workshop", Kind::Number, "-showcase-speed", "Speed of the video")
        .in_group(videos)
        .with_range(1, 1000, 0.1)
        .with_help("1 is the speed of the game.")
        .as_switch("-showcase-speed")
        .disabled_when(no_video);
    model.add("workshop", Kind::Check, "-showcase-nomusic", "No background music")
        .in_group(videos)
        .with_help("Effects and radio messages stay.")
        .as_flag({"-showcase-nomusic"})
        .disabled_when(no_video);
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
    if (control.id == "skip_intro" || control.id == "integer_scale" || control.id == "cheats")
        return std::string(std::atoi(value->c_str()) ? "1" : "0");
    if (control.kind == Kind::Keys) return re::key_list_text(own_keys(*value));
    for (const ActionSetting& a : kActionSettings)
        if (control.id == a.pad) return pad_input_name(*value);
    if (control.kind == Kind::Slider) return std::to_string(std::clamp(std::atoi(value->c_str()), 0, 100));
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

#include "futurecop_launcher.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "core/os.h"
#include "core/settings.h"
#include "data/game_data.h"
#include "platform/bindings.h"
#include "re/key_names.h"
#include "re/launcher/performance.h"
#include "re/launcher/standard.h"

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

constexpr int kF1 = 0x70, kF12 = 0x7B;  // virtual key codes, the keys menu_key can be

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
    // F1 to F12 too, for the menu key: the list of names of a row of an action leaves out what it cannot take.
    return can_bind(key) || (key >= kF1 && key <= kF12) ? re::key_list_text({key}) : std::string();
}

bool Launcher::save() {
    const std::string& named = switches().ini;
    if (!background() || !named.empty()) {
        const std::wstring path = wide(named.empty() ? join_path(dir(), "futurecop.ini") : named);
        load_settings(path);
        rename_old_words(path);
    }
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
    const auto passed = [&](Control& c) -> Control& { return c.passed_when(unattended); };
    const std::string in = "game", section = "futurecop";

    model.add("", Kind::Path, "game_dir", "Game folder").stored(in, section, "data").as_switch("-data");

    model.add_page("game", "Game");
    passed(add_skip_intro(model, in, section)).with_help("The legal notice, logo and intro.").as_flag({"-skipintro"});
    passed(add_cheats(model, in, section))
        .with_help("Adds the tab Cheats, with the teleporter, to the menu behind F10.")
        .as_flag({"-cheats"});
    add_close_on_play(model, in, section);

    model.add_page("picture", "Picture");
    Control& size = add_window_size(model, in, section);
    size.choices = {{"0x0", "Automatic"}};
    for (const char* s : {"640x480", "960x720", "1280x960", "1440x1080", "1600x1200", "1920x1440"}) {
        std::string label = s;
        label.replace(label.find('x'), 1, " x ");
        size.choices.push_back({s, label});
    }
    passed(size)
        .with_help("Automatic is the largest whole multiple of 640x480 that fits the screen.")
        .as_switch("-res");
    size.arg.none = "0x0";
    Control& window = passed(add_window_mode(model, in, section, false, "windowed"));
    window.on = "borderless";  // the two switches of the game are those of a check box
    window.off = "windowed";
    window.as_flag({"-fullscreen"}, {"-windowed"});
    passed(add_integer_scale(model, in, section)).as_flag({"-integer"});
    passed(add_borders(model, in, section)).as_switch("-borders");
    add_performance_display(model, "picture", in, section);

    model.add_page("sound", "Sound");
    for (const VolumeSetting& v : kVolumeSettings) {
        const int initial = Settings{}.*v.value;
        const auto* const shared = std::find(std::begin(re::settings::kVolumeKeys), std::end(re::settings::kVolumeKeys),
                                             std::string_view(v.key));
        Control& volume =
            shared != std::end(re::settings::kVolumeKeys)
                ? add_volume(model, in, section,
                             static_cast<re::settings::Volume>(shared - std::begin(re::settings::kVolumeKeys)), initial)
                : model.add("sound", Kind::Slider, v.key, v.label)
                      .stored(in, section, v.key)
                      .with_range(0, 100, 5)
                      .with_default(std::to_string(initial));
        volume.whole = true;
        if (v.value == &Settings::master_volume) volume.with_help("The clicks of the menu stay as they are.");
        if (v.value == &Settings::sfx_volume)
            volume.with_help("50 is the level the original starts with, for music, radio and films too.");
    }

    model.add_page("controls", "Controls");
    passed(model.add("controls", Kind::Choice, "controls", "Key layout").stored(in, section, "controls"))
        .with_choices({{"modern", "Modern (W A S D)"}, {"original", "Original (number pad)"}})
        .with_default("modern")
        .with_help("Modern: W S A D, Q E side step, Space jump, F transform. Original: number pad, Z jump.")
        .as_switch("-controls");
    Control& menu_key = passed(add_menu_key(model, in, section));
    for (int key = kF1; key <= kF12; ++key) menu_key.key_names.push_back(re::key_list_text({key}));
    menu_key.with_help("Settings while you play. F10 held with F1 to F5 types the cheats of the original.")
        .as_switch("-menukey");

    add_bindings(model);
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
    if (control.id == re::settings::kWindowKey) return word("borderless", "windowed");
    if (control.id == re::settings::kBordersKey) return word("black", "blur");
    if (control.id == "controls") return word("original", "modern");
    if (control.kind == Kind::Check) return std::string(reads_on(*value) ? "1" : "0");
    if (control.id == re::settings::kMenuKeyKey) {
        const int f = menu_key_number(*value);
        return f ? std::optional<std::string>("F" + std::to_string(f)) : std::nullopt;
    }
    if (control.kind == Kind::Keys) return re::key_list_text(own_keys(*value));
    for (const ActionSetting& a : kActionSettings)
        if (control.id == a.pad) return pad_input_name(*value);
    if (control.kind == Kind::Slider) return std::to_string(std::clamp(std::atoi(value->c_str()), 0, 100));
    if (control.id == kWindowSizeId) {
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

}  // namespace fcop::launcher

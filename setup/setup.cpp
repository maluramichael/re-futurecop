#include "anvil_setup.h"
#include "core/os.h"
#include "core/settings.h"
#include "data/game_data.h"
#include "re/file.h"
#include "re/os.h"
#include "re/strings.h"

namespace {

using namespace re::setup;

GameCheck check_game(const std::string& game) {
    if (!fcop::find_game_data(fcop::wide(game)).error.empty())
        return {GameState::Missing, "No usable game data in this folder (FCopLAPD\\missions is needed)."};
    return {GameState::Known, "Ready to install."};
}

std::wstring ini_path(const Places& places) {
    return fcop::wide(re::join_path(places.install_dir, "futurecop.ini"));
}

std::vector<std::string> likely_folders(const Spec& spec) {
    // The discovery hook receives no Places. Keep a test run out of the player's real installation.
    std::string root;
    const auto args = re::command_line();
    for (size_t i = 1; i < args.size(); ++i)
        if (re::iequals(args[i - 1], "/testroot") || re::iequals(args[i - 1], "-testroot")) root = args[i];

    std::vector<std::string> folders;
    const auto earlier = fcop::data_folder(ini_path(places_for(spec, "", root)));
    if (!earlier.empty()) folders.push_back(fcop::utf8(earlier));
    const DWORD drives = GetLogicalDrives();
    for (int i = 2; i < 26; ++i) {  // Leave floppy drives alone.
        if (!(drives & (1u << i))) continue;
        const std::string drive = {static_cast<char>('A' + i), ':', '\\'};
        if (re::dir_exists(drive + "FCopLAPD\\missions")) folders.push_back(drive);
    }
    return folders;
}

bool remember_game(const Places& places, const Choice& choice, const Progress&, std::string* error) {
    const auto ini = ini_path(places);
    auto settings = fcop::load_settings(ini);
    const auto game = fcop::wide(choice.game);
    if (settings.data == game) return true;  // Keep the exact file, including settings from older versions.
    settings.data = game;
    if (fcop::save_settings(ini, settings)) return true;
    *error = "Could not write " + fcop::utf8(ini);
    return false;
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    auto spec = re::setup::packed_spec();
    spec.display_name = spec.publisher = spec.menu_folder = spec.name;
    spec.background_env = "FUTURECOP_BACKGROUND";
    spec.icon_file = spec.engine;
    spec.links = {{spec.name, spec.launcher, "", false}, {spec.name, spec.launcher, "", true}};
    spec.texts.intro =
        "re-futurecop is a new engine for Future Cop: L.A.P.D. (1998). It needs your own CD or "
        "installation of the game and does not change it.";
    spec.texts.game_label = "Game data (your CD or an installation):";
    spec.texts.browse_title = "Choose your Future Cop CD or installation";
    spec.texts.kept = "Your settings and saved game are kept.";
    spec.check = check_game;
    spec.likely_folders = [&spec] { return likely_folders(spec); };
    spec.after_install = remember_game;
    return re::setup::run(instance, spec);
}

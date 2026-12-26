// What re-futurecop-launcher adds to the launcher of anvil (re::launcher): the controls of this game, futurecop.ini,
// its game folder and its pictures. One control per key of futurecop.ini and per start switch of futurecop.exe
// (tests/test_launcher.cpp holds this).
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "re/launcher/box_view.h"

namespace fcop::launcher {

re::launcher::Info info();
// Colours, icon and the pictures of the box (launcher/art).
re::launcher::ui::Theme theme();

class Launcher : public re::launcher::Launcher {
public:
    using re::launcher::Launcher::Launcher;

    // A missing futurecop.ini is written with its comments first, as the game does it, so the player finds the keys.
    bool save() override;

protected:
    void declare() override;
    re::launcher::FolderState check_folder(const std::string& folder) override;
    std::optional<std::string> read_value(const re::launcher::Control& control, const re::launcher::IniFile& ini,
                                          const re::launcher::IniRef& ref) override;
    bool write_value(const re::launcher::Control& control, re::launcher::IniFile& ini,
                     const std::string& ini_id) override;
    std::vector<std::string> arguments() override;
};

}  // namespace fcop::launcher

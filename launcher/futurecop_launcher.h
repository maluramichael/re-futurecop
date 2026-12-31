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

class View : public re::launcher::ui::BoxView {
public:
    using BoxView::BoxView;

    // A pressed key as the game reads it, "" if it cannot be used. By its code where there is one: anvil names the keys
    // for punctuation after the keyboard layout, an umlaut would be no name for the game.
    std::string key_name(const re::launcher::ui::KeyInput& input) const override;
};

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

// The menu behind F10, the same in every rebuild (anvil re/menu.h): the settings while the game runs, and for testers a
// teleporter into every level. The original has none of this. The teleporter only shows with cheats=1, which the
// launcher or futurecop.ini switch. F10 with F1 to F5 held still types the cheats of the original: the menu opens when
// its key comes up and nothing else was pressed meanwhile.
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/settings.h"
#include "data/font.h"
#include "flow/flow.h"
#include "platform/bindings.h"
#include "platform/window.h"
#include "re/menu.h"

// Where the teleporter leads and what the player has there.
struct Jump {
    fcop::Destination to;
    fcop::Kit kit;
};

class InternalMenu {
public:
    // The rows of the menu, levels: the names the tab Cheats offers, none without it.
    static std::vector<re::menu::Entry> entries(const std::vector<const char*>& levels);

    // original: the layout behind controls=original, for the keys the rows show.
    InternalMenu(fcop::Font font, std::vector<fcop::Destination> destinations, fcop::Bindings original);
    InternalMenu(const InternalMenu&) = delete;
    InternalMenu& operator=(const InternalMenu&) = delete;

    // True: the input was for this menu, nobody else gets it. may_open: the screen behind can stand still. now: the
    // settings as they count, read when the menu opens.
    bool input(const fcop::Input& in, bool may_open, const fcop::Settings& now);
    bool is_open() const { return menu_.is_open(); }
    // It waits for the key an action shall have.
    bool capturing() const { return menu_.capturing(); }
    // A setting was changed past the menu while it is open.
    void refresh(const fcop::Settings& now);
    // Over the frame that stands behind it; the mouse of input() is in the pixels of that frame.
    void draw(fcop::Image& frame);
    // The level the player chose to go to, once.
    std::optional<Jump> take_jump() { return std::exchange(jump_, std::nullopt); }
    // The settings the player changed, once: key and value as futurecop.ini holds them. settings() has them all.
    std::vector<std::pair<std::wstring, std::wstring>> take_changes() { return std::exchange(changes_, {}); }
    const fcop::Settings& settings() const { return now_; }
    // The selected row and its value, for the log.
    std::string selected() const;

private:
    void open(const fcop::Settings& now);
    void choose(const char* id);
    // key: the menu key.
    bool key_up(const fcop::Input& in, int key, bool may_open, const fcop::Settings& now);
    bool mouse(const fcop::Input& in);
    std::string hint(std::string_view id) const;
    std::string key_text(int key) const;
    void clear_key();
    fcop::Bindings bindings() const;
    re::menu::Canvas canvas(fcop::Image* out) const;
    re::menu::Store store();

    fcop::Font font_;
    std::vector<fcop::Destination> destinations_;
    std::vector<const char*> levels_;  // their names, for the menu
    fcop::Bindings original_;
    fcop::Settings now_;
    std::vector<std::pair<std::wstring, std::wstring>> changes_;
    std::optional<Jump> jump_;
    bool armed_ = false, f10_ = false;      // the menu key is down and nothing else came; F10 is down
    float scale_ = 1, left_ = 0, top_ = 0;  // of the area the menu is laid out in, in the frame
    re::menu::Menu menu_;
};

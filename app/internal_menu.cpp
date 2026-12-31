#include "internal_menu.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>

#include "core/os.h"
#include "menu/menu.h"
#include "re/key_names.h"
#include "sim/player.h"

namespace {

using re::menu::Entry;
using re::menu::Kind;
using re::menu::Nav;

constexpr int kF1 = 0x70;  // VK_F1
// The layout, in the 640x480 of the game's menu.
constexpr re::menu::Style kStyle{{0, 0, fcop::kMenuWidth, fcop::kMenuHeight}, 480, 22, 14, 0};

constexpr const char* kSizes[] = {"0x0", "640x480", "960x720", "1280x960", "1440x1080", "1600x1200", "1920x1440"};
constexpr const char* kKeys[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"};
constexpr const char* kWindows[] = {"window", "borderless"};
constexpr const char* kBorders[] = {"black", "blur"};
constexpr const char* kControls[] = {"modern", "original"};
constexpr const char* kKits[] = {"as carried", "as in a new game", "everything"};

// The value of a row for a key while the player has not just pressed one: which action it is, below 0. The row then
// shows what key_text() finds for it, so that the keys of the layout and several of one's own can be seen too.
constexpr int row_of(std::size_t action) {
    return -1 - static_cast<int>(action);
}

// The choices of a pad button: "" is what the layout has.
const std::vector<const char*>& pad_choices() {
    static const std::vector<const char*> kChoices = [] {
        std::vector<const char*> out = {""};
        out.insert(out.end(), std::begin(fcop::kPadInputNames), std::end(fcop::kPadInputNames));
        return out;
    }();
    return kChoices;
}

template <std::size_t N>
constexpr Entry choice(const char* id, const char* tab, const char* key, const char* const (&names)[N], int def = 0) {
    return {id, tab, Kind::Choice, "futurecop", key, def, 0, static_cast<int>(N) - 1, 1, names};
}

std::string label_of(std::string_view id) {
    for (const fcop::VolumeSetting& v : fcop::kVolumeSettings)
        if (id == v.key) return v.label;
    for (const fcop::ActionSetting& a : fcop::kActionSettings)
        if (id == a.key || id == a.pad) return a.label;
    static const std::map<std::string, std::string, std::less<>> kLabels = {
        {"skip_intro", "Skip legal notice, logo and intro"},
        {"size", "Window size"},
        {"fullscreen", "Borderless full screen"},
        {"integer_scale", "Scale by whole numbers only"},
        {"borders", "Blurred borders"},
        {"controls", "Key layout"},
        {"menu_key", "Key of this menu"},
        {"performance_display", "Performance display (Ctrl+F11)"},
        {"performance_corner", "Corner of the display"},
        {"off", "Off"},
        {"small", "Small"},
        {"detailed", "Detailed"},
        {"top_left", "top left"},
        {"top_right", "top right"},
        {"bottom_left", "bottom left"},
        {"bottom_right", "bottom right"},
        {"level", "Level"},
        {"kit", "Weapons there"},
        {"go", "Go there"},
        {"0x0", "automatic"},
        {"", "as the layout"},
        {"modern", "modern (W A S D)"},
        {"original", "original (number pad)"}};
    const auto found = kLabels.find(id);
    return found != kLabels.end() ? found->second : std::string(id);
}

std::vector<Entry> entries(const std::vector<const char*>& levels) {
    std::vector<Entry> out = {
        {"skip_intro", "Game", Kind::Toggle, "futurecop", "skip_intro", 1},
        choice("size", "Picture", "size", kSizes),
        {"fullscreen", "Picture", Kind::Toggle, "futurecop", "window", 0, 0, 1, 1, kWindows},
        {"integer_scale", "Picture", Kind::Toggle, "futurecop", "integer_scale"},
        {"borders", "Picture", Kind::Toggle, "futurecop", "borders", 1, 0, 1, 1, kBorders},
    };
    for (const Entry& entry : re::perf::menu_entries("Picture", "futurecop")) out.push_back(entry);
    for (const fcop::VolumeSetting& v : fcop::kVolumeSettings)
        out.push_back({v.key, "Sound", Kind::Number, "futurecop", v.key, fcop::Settings{}.*v.value, 0, 100, 5});
    out.push_back(choice("controls", "Controls", "controls", kControls));
    out.push_back(choice("menu_key", "Controls", "menu_key", kKeys, 9));
    for (std::size_t i = 0; i < fcop::kActionCount; ++i)
        out.push_back(
            {fcop::kActionSettings[i].key, "Keys", Kind::Key, "futurecop", fcop::kActionSettings[i].key, row_of(i)});
    for (const fcop::ActionSetting& a : fcop::kActionSettings)
        out.push_back({a.pad, "Gamepad", Kind::Choice, "futurecop", a.pad, 0, 0,
                       static_cast<int>(pad_choices().size()) - 1, 1, pad_choices().data()});
    if (levels.empty()) return out;
    const auto cheat = [&](const char* id, Kind kind, int max, const char* const* names) {
        Entry entry{id, "Teleporter", kind, nullptr, nullptr, 0, 0, max, 1, names};
        entry.developer = true;
        out.push_back(entry);
    };
    cheat("level", Kind::Choice, static_cast<int>(levels.size()) - 1, levels.data());
    cheat("kit", Kind::Choice, static_cast<int>(std::size(kKits)) - 1, kKits);
    cheat("go", Kind::Action, 0, nullptr);
    return out;
}

}  // namespace

InternalMenu::InternalMenu(fcop::Font font, std::vector<fcop::Destination> destinations, fcop::Bindings original)
    : font_(std::move(font)), destinations_(std::move(destinations)), original_(std::move(original)), menu_({}, {}) {
    for (const fcop::Destination& d : destinations_) levels_.push_back(d.name.c_str());
    re::menu::Hooks hooks;
    hooks.label = label_of;
    hooks.changed = [this](const char* id, int) { choose(id); };
    hooks.act = [this](const char*) {
        jump_ = Jump{destinations_[static_cast<std::size_t>(menu_.value("level"))],
                     static_cast<fcop::Kit>(menu_.value("kit"))};
        menu_.close();
    };
    hooks.key_name = [this](int key) { return key_text(key); };
    hooks.hint = [this](std::string_view id) { return hint(id); };
    menu_ = re::menu::Menu(entries(levels_), std::move(hooks));
}

re::menu::Store InternalMenu::store() {
    const auto read = [this](const char*, const char* key) -> std::optional<std::string> {
        const std::string k = key;
        const fcop::Settings& s = now_;
        if (k == "skip_intro") return std::string(s.skip_intro ? "1" : "0");
        if (k == "size") return std::to_string(s.width) + "x" + std::to_string(s.height);
        if (k == "window") return std::string(kWindows[s.fullscreen]);
        if (k == "integer_scale") return std::string(s.integer_scale ? "1" : "0");
        if (k == "borders") return std::string(kBorders[s.blur_borders]);
        if (k == "controls") return std::string(kControls[s.original_controls]);
        if (k == "menu_key") return std::string(kKeys[s.menu_key - 1]);
        if (k == re::perf::kLevelKey) return std::string(re::perf::kLevelNames[static_cast<int>(s.performance)]);
        if (k == re::perf::kCornerKey)
            return std::string(re::perf::kCornerNames[static_cast<int>(s.performance_corner)]);
        for (const fcop::VolumeSetting& v : fcop::kVolumeSettings)
            if (k == v.key) return std::to_string(s.*v.value);
        for (std::size_t i = 0; i < fcop::kActionCount; ++i)
            if (k == fcop::kActionSettings[i].pad) return fcop::pad_input_name(s.pad_buttons[i]);
        return std::nullopt;
    };
    const auto write = [this](const char*, const char* key, const std::string& value) {
        const std::string k = key;
        const auto put = [this](const std::string& name, const std::string& text) {
            changes_.emplace_back(fcop::wide(name), fcop::wide(text));
        };
        if (k == "size") {
            const std::size_t at = value.find('x');
            now_.width = std::stoi(value.substr(0, at));
            now_.height = std::stoi(value.substr(at + 1));
            put("width", value.substr(0, at));
            put("height", value.substr(at + 1));
            return;
        }
        if (k == "skip_intro") now_.skip_intro = value == "1";
        if (k == "window") now_.fullscreen = value == kWindows[1];
        if (k == "integer_scale") now_.integer_scale = value == "1";
        if (k == "borders") now_.blur_borders = value == kBorders[1];
        if (k == "controls") now_.original_controls = value == kControls[1];
        if (k == "menu_key") now_.menu_key = std::stoi(value.substr(1));
        if (k == re::perf::kLevelKey) now_.performance = re::perf::level_from(value);
        if (k == re::perf::kCornerKey) now_.performance_corner = re::perf::corner_from(value);
        for (const fcop::VolumeSetting& v : fcop::kVolumeSettings)
            if (k == v.key) now_.*v.value = std::stoi(value);
        for (std::size_t i = 0; i < fcop::kActionCount; ++i) {
            if (k == fcop::kActionSettings[i].key) now_.keys[i] = value;
            if (k == fcop::kActionSettings[i].pad) now_.pad_buttons[i] = value;
        }
        put(k, value);
    };
    return {read, write};
}

fcop::Bindings InternalMenu::bindings() const {
    return now_.original_controls ? fcop::bindings_of(now_, original_) : fcop::bindings_of(now_, fcop::Layout::Modern);
}

// A key just pressed as the ini has it, of a row (row_of) the keys that count.
std::string InternalMenu::key_text(int key) const {
    if (key > 0) return re::key_list_text({key});
    const unsigned button = 1u << (-1 - key);
    const fcop::Bindings now = bindings();
    const std::string keys = fcop::keys_of(now, button);
    if (keys.empty() && button == fcop::kTransform && now.keys_chord) return "Action + Change target";
    return keys.empty() ? "-" : keys;
}

std::string InternalMenu::hint(std::string_view id) const {
    if (menu_.capturing()) return "Press a key, not F1 to F6 or F10; Esc cancels";
    for (std::size_t i = 0; i < fcop::kActionCount; ++i) {
        if (id == fcop::kActionSettings[i].key) return "Enter, then the new key; Delete: as the layout";
        if (id != fcop::kActionSettings[i].pad) continue;
        const std::string now = fcop::pad_of(bindings(), 1u << i);
        return "Now: " + (now.empty() ? "nothing" : now);
    }
    return "Arrows, Page Up and Down, Enter; Esc closes";
}

// The selected row, if it is a key: back to the layout.
void InternalMenu::clear_key() {
    const Entry& row = *menu_.rows()[static_cast<std::size_t>(menu_.row())];
    if (row.kind != Kind::Key) return;
    const re::menu::Store settings = store();
    settings.write(row.section, row.key, "");
    menu_.load(settings);
}

// A changed setting counts at once. Level and weapons are not kept.
void InternalMenu::choose(const char* id) {
    if (std::string_view(id) == "level" || std::string_view(id) == "kit") return;
    const re::menu::Store settings = store();
    menu_.save(settings);
    menu_.load(settings);
}

void InternalMenu::open(const fcop::Settings& now) {
    now_ = now;
    menu_.load(store());
    menu_.set_developer(now_.cheats && !destinations_.empty());
    menu_.open();
}

void InternalMenu::refresh(const fcop::Settings& now) {
    now_ = now;
    menu_.load(store());
}

bool InternalMenu::input(const fcop::Input& in, bool may_open, const fcop::Settings& now) {
    if (in.type == fcop::Input::Move || in.type == fcop::Input::Press || in.type == fcop::Input::Release)
        return is_open() && mouse(in);
    const int key = kF1 - 1 + (is_open() ? now_ : now).menu_key;
    if (in.type == fcop::Input::KeyUp) {
        if (in.key == VK_F10) f10_ = false;
        if (in.key != key || !std::exchange(armed_, false)) return is_open();
        if (is_open())
            menu_.close();
        else if (may_open)
            open(now);
        else
            return false;
        return true;
    }
    if (in.key == VK_F10) f10_ = true;
    // Another key while the menu key is held: that was a cheat code, not a wish for the menu.
    armed_ = in.key == key && (key == VK_F10 || !f10_);
    if (!is_open()) return false;
    if (menu_.capturing() && in.key != key && fcop::can_bind(in.key)) return menu_.capture(in.key);
    if (!menu_.capturing() && in.key == VK_DELETE) clear_key();
    static const std::map<int, Nav> kNav = {
        {VK_UP, Nav::Up},          {VK_DOWN, Nav::Down},    {VK_LEFT, Nav::Left},   {VK_RIGHT, Nav::Right},
        {VK_PRIOR, Nav::PrevTab},  {VK_NEXT, Nav::NextTab}, {VK_TAB, Nav::NextTab}, {VK_RETURN, Nav::Activate},
        {VK_SPACE, Nav::Activate}, {VK_ESCAPE, Nav::Back}};
    const auto found = kNav.find(in.key);
    if (found != kNav.end()) menu_.nav(found->second);
    return true;
}

bool InternalMenu::mouse(const fcop::Input& in) {
    if (in.type == fcop::Input::Release) return true;
    const int x = static_cast<int>((in.x - left_) / scale_), y = static_cast<int>((in.y - top_) / scale_);
    const re::menu::Hit at = re::menu::hit(menu_.layout(canvas(nullptr), kStyle), x, y);
    const bool click = in.type == fcop::Input::Press;
    if (at.area == re::menu::Hit::Area::Tab && click) menu_.select(at.index, 0);
    if (at.area == re::menu::Hit::Area::Row && menu_.select(menu_.tab(), at.index) && click) menu_.nav(Nav::Activate);
    return true;
}

re::menu::Canvas InternalMenu::canvas(fcop::Image* out) const {
    re::menu::Canvas c;
    c.text_width = [this](const std::string& text) { return fcop::text_width(font_, text); };
    if (!out) return c;
    // A rectangle of the layout in the pixels of the frame, clipped to it.
    const auto area = [this, out](float x, float y, float w, float h, const auto& paint) {
        const int x0 = static_cast<int>(left_ + x * scale_), x1 = static_cast<int>(left_ + (x + w) * scale_);
        const int y0 = static_cast<int>(top_ + y * scale_), y1 = static_cast<int>(top_ + (y + h) * scale_);
        for (int j = std::max(y0, 0); j < std::min(y1, out->height); ++j)
            for (int i = std::max(x0, 0); i < std::min(x1, out->width); ++i)
                paint(out->pixels[static_cast<std::size_t>(j) * out->width + i], i - x0, j - y0);
    };
    c.fill = [area](int x, int y, int w, int h, std::uint32_t argb) {
        area(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h),
             [argb](std::uint32_t& pixel, int, int) { pixel = fcop::mix(pixel, argb); });
    };
    c.text = [this, out](int x, int y, const std::string& text, std::uint32_t color) {
        fcop::draw_text(*out, font_, left_ + x * scale_, top_ + y * scale_, scale_, text, color);
    };
    return c;
}

void InternalMenu::draw(fcop::Image& frame) {
    scale_ = std::min(frame.width / static_cast<float>(fcop::kMenuWidth),
                      frame.height / static_cast<float>(fcop::kMenuHeight));
    left_ = (frame.width - fcop::kMenuWidth * scale_) / 2;
    top_ = (frame.height - fcop::kMenuHeight * scale_) / 2;
    if (is_open()) menu_.draw(canvas(&frame), kStyle);
}

std::string InternalMenu::selected() const {
    if (!is_open()) return "closed";
    const std::vector<const Entry*> rows = menu_.rows();
    if (rows.empty()) return "open";
    const Entry& entry = *rows[static_cast<std::size_t>(menu_.row())];
    const std::string shown = menu_.shown(entry);
    return std::string(entry.tab) + " " + entry.id + (shown.empty() ? "" : " " + shown);
}

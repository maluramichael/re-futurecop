#include "platform/controls_file.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <memory>
#include <stdexcept>

#include "core/os.h"
#include "sim/player.h"

namespace fcop {
namespace {

// The order of the lines (FCopLAPD.exe: written by 0x417bc0, read by 0x417aa0, turned into actions by 0x416120).
constexpr unsigned kLines[] = {kForward, kBack,   kRight, kLeft,     kGun,       kAction, kSpecial,
                               kJump,    kMapKey, kView,  kJinkLeft, kJinkRight, kHeavy,  kTarget};
constexpr std::size_t kPlayers = 2;
constexpr std::size_t kLongestLine = 78;  // the original reads into 80 bytes, line end and zero included
constexpr std::size_t kLargestFile = 16 * 1024;

struct Name {
    std::string_view text;
    int code;
};
// The names of 0x48b2e8 with their virtual keys. The two square brackets are the wrong way round in the original; the
// code is what the player pressed.
constexpr Name kKeyNames[] = {
    {"Left", 0x25},      {"Right", 0x27},   {"Up", 0x26},        {"Down", 0x28},     {"NumPad0", 0x60},
    {"NumPad1", 0x61},   {"NumPad2", 0x62}, {"NumPad3", 0x63},   {"NumPad4", 0x64},  {"NumPad5", 0x65},
    {"NumPad6", 0x66},   {"NumPad7", 0x67}, {"NumPad8", 0x68},   {"NumPad9", 0x69},  {"NumPad -", 0x6D},
    {"+", 0x6B},         {"*", 0x6A},       {"NumPad /", 0x6F},  {"Ctrl", 0x11},     {"LShift", 0xA0},
    {"RShift", 0xA1},    {"LCtrl", 0xA2},   {"RCtrl", 0xA3},     {"F5", 0x74},       {"F6", 0x75},
    {"F7", 0x76},        {"F8", 0x77},      {"Space", 0x20},     {"End", 0x23},      {"Home", 0x24},
    {"Insert", 0x2D},    {"Delete", 0x2E},  {"Help", 0x2F},      {"Tab", 0x09},      {"Alt", 0x12},
    {"Backspace", 0x08}, {"Page Up", 0x21}, {"Page Down", 0x22}, {"NumPad .", 0x6E}, {"Menu", 0x5D},
    {"=", 0xBB},         {",", 0xBC},       {"-", 0xBD},         {".", 0xBE},        {"]", 0xDB},
    {"[", 0xDD},         {"'", 0xDE},       {"\\", 0xDC},        {"/", 0xBF},        {";", 0xBA},
    {"`", 0xC0},
};
// The names of 0x48b498; Button0 to Button9 are the first ten bits of PadInput. A gamepad has no Button10 to Button16.
constexpr Name kDirectionNames[] = {
    {"Left", kInputLeft}, {"Right", kInputRight}, {"Up", kInputUp}, {"Down", kInputDown}};
constexpr int kNumberedButtons = 10, kLastButton = 16;

// The number pad with Num Lock off, which the original does not know: there its keys then do nothing.
struct NumLockOff {
    int on, off;
};
constexpr NumLockOff kNumLockOff[] = {{0x60, 0x2D}, {0x61, 0x23}, {0x62, 0x28}, {0x63, 0x22},
                                      {0x64, 0x25}, {0x65, 0x0C}, {0x66, 0x27}, {0x67, 0x24},
                                      {0x68, 0x26}, {0x69, 0x21}, {0x6E, 0x2E}};

template <std::size_t N>
const Name* find_name(const Name (&names)[N], std::string_view text) {
    const auto found =
        std::find_if(std::begin(names), std::end(names), [&](const Name& name) { return name.text == text; });
    return found == std::end(names) ? nullptr : found;
}

// A name the table does not have stands for its first character, whatever follows: "A" is the key A.
int key_code(std::string_view name) {
    if (const Name* known = find_name(kKeyNames, name)) return known->code;
    return static_cast<unsigned char>(name[0]);
}

// Escape and F10 stay with the menus.
bool usable(int key) {
    return key >= VK_BACK && key < 0xFF && key != VK_ESCAPE && key != VK_F10;
}

// The PadInput, 0 for a button no gamepad has.
int pad_code(std::string_view name) {
    if (const Name* direction = find_name(kDirectionNames, name)) return direction->code;
    for (int i = 0; i <= kLastButton; ++i)
        if (name == "Button" + std::to_string(i)) return i < kNumberedButtons ? 1 << i : 0;
    throw std::runtime_error("no such joystick button");
}

// "Keyboard: Space" or "Joystick: Button0"; the character behind the colon is skipped unread.
void parse_line(std::string_view line, unsigned button, Bindings& out) {
    if (line.size() > kLongestLine) throw std::runtime_error("too long");
    const std::size_t colon = line.find(':');
    if (colon == std::string_view::npos || colon + 2 >= line.size()) throw std::runtime_error("not <device>: <key>");
    const std::string_view device = line.substr(0, colon), name = line.substr(colon + 2);
    if (device == "Keyboard") {
        const int key = key_code(name);
        if (usable(key)) out.keys.push_back({key, button});
    } else if (device == "Joystick") {
        if (const int input = pad_code(name)) out.pad.push_back({input, button});
    } else {
        throw std::runtime_error("unknown device");
    }
}

void add_num_lock_off(std::vector<Binding>& keys) {
    const std::vector<Binding> named = keys;
    for (const Binding& b : named)
        for (const NumLockOff& key : kNumLockOff) {
            const bool taken =
                std::any_of(named.begin(), named.end(), [&](const Binding& n) { return n.code == key.off; });
            if (key.on == b.code && !taken) keys.push_back({key.off, b.button});
        }
}

}  // namespace

Bindings parse_controls(std::string_view text) {
    Bindings players[kPlayers];
    std::size_t number = 0;
    for (Bindings& player : players)
        for (const unsigned button : kLines) {
            ++number;
            const std::size_t end = std::min(text.find('\n'), text.size());
            std::string_view line = text.substr(0, end);
            text.remove_prefix(std::min(end + 1, text.size()));
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            try {
                parse_line(line, button, player);
            } catch (const std::runtime_error& e) {
                throw std::runtime_error("line " + std::to_string(number) + ": " + e.what());
            }
        }
    Bindings& own = players[0];
    add_num_lock_off(own.keys);
    // An action has one key or one button in the file. A device it does not name at all keeps the layout, so that a
    // file for the keyboard does not switch the gamepad off.
    Bindings out = layout_bindings(Layout::Original);
    if (!own.keys.empty()) out.keys = std::move(own.keys);
    if (!own.pad.empty()) out.pad = std::move(own.pad);
    return out;
}

std::optional<Bindings> load_controls(const std::wstring& path) {
    const std::unique_ptr<FILE, int (*)(FILE*)> file(_wfopen(path.c_str(), L"rb"), &std::fclose);
    if (!file) return std::nullopt;
    std::string text(kLargestFile + 1, '\0');
    text.resize(std::fread(text.data(), 1, text.size(), file.get()));
    try {
        if (text.size() > kLargestFile) throw std::runtime_error("too large");
        return parse_controls(text);
    } catch (const std::runtime_error& e) {
        throw std::runtime_error(utf8(path) + ": " + e.what());
    }
}

}  // namespace fcop

// controls.txt of the original: only made-up files, none of the game.
#include <cstdio>
#include <initializer_list>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/os.h"
#include "platform/controls.h"
#include "platform/controls_file.h"
#include "re/test.h"
#include "sim/player.h"
#include "support.h"

using re::test::check;

namespace {

using Lines = std::vector<std::string>;

// Player 1 in the order of the file: forward, back, right, left, gun, action, special, jump, map, camera, side step
// left and right, heavy, change target.
const Lines kFirst = {"Keyboard: W",       "Keyboard: S",   "Keyboard: Right",   "Keyboard: NumPad4",
                      "Keyboard: LCtrl",   "Keyboard: ]",   "Keyboard: Page Up", "Keyboard: Space",
                      "Keyboard: 7",       "Keyboard: Tab", "Joystick: Button4", "Joystick: Right",
                      "Keyboard: NumPad8", "Keyboard: F5"};

std::string file_of(const Lines& first, const char* line_end = "\r\n") {
    std::string text;
    for (const std::string& line : first) text += line + line_end;
    for (std::size_t i = 0; i < kFirst.size(); ++i) text += std::string("Joystick: Button16") + line_end;
    return text;
}

std::string with_line(std::size_t at, const std::string& line) {
    Lines lines = kFirst;
    lines.at(at) = line;
    return file_of(lines);
}

unsigned pressed(const fcop::Bindings& bindings, std::initializer_list<int> keys) {
    const std::set<int> down(keys);
    return fcop::key_buttons([&](int vk) { return down.count(vk) != 0; }, bindings);
}

// Why the text is refused, empty when it is not.
std::string refusal(const std::string& text) {
    try {
        fcop::parse_controls(text);
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return {};
}

void write(const std::wstring& path, const std::string& text) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    check(f != nullptr, "test file");
    if (!f) return;
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
}

}  // namespace

RE_TEST(controls_txt_becomes_bindings) {
    const fcop::Bindings own = fcop::parse_controls(file_of(kFirst));
    const std::pair<int, unsigned> keys[] = {
        {'W', fcop::kForward},  {'S', fcop::kBack},    {VK_RIGHT, fcop::kRight},   {VK_NUMPAD4, fcop::kLeft},
        {VK_LEFT, fcop::kLeft},  // the 4 without Num Lock
        {0xA2, fcop::kGun},     {0xDB, fcop::kAction}, {VK_PRIOR, fcop::kSpecial}, {VK_SPACE, fcop::kJump},
        {'7', fcop::kMapKey},   {VK_TAB, fcop::kView}, {VK_NUMPAD8, fcop::kHeavy}, {0x74, fcop::kTarget}};
    for (const auto& [key, button] : keys) check(pressed(own, {key}) == button, "key " + std::to_string(key));
    check(pressed(own, {VK_NUMPAD5}) == 0 && pressed(own, {VK_MENU}) == 0, "the keys of the layout are gone");
    check(pressed(own, {0xDB, 0x74}) == (fcop::kAction | fcop::kTransform), "action and change target transform");
    check(own.pad.size() == 2 && fcop::pad_of(own, fcop::kJinkLeft) == "LB" &&
              fcop::pad_of(own, fcop::kJinkRight) == "Right" && fcop::keys_of(own, fcop::kJinkLeft).empty(),
          "two actions on the gamepad, all others off it");

    // The same without carriage returns, without the last line end, and with more behind the 28 lines.
    std::string plain = file_of(kFirst, "\n");
    check(refusal(plain + "anything").empty(), "text behind the last line");
    plain.pop_back();
    check(pressed(fcop::parse_controls(plain), {'W'}) == fcop::kForward, "no line end at the end");

    // A device the file does not name stays as the layout has it.
    Lines only_keys = kFirst;
    only_keys[10] = "Keyboard: Q";
    only_keys[11] = "Keyboard: E";
    const fcop::Bindings no_pad = fcop::parse_controls(file_of(only_keys));
    check(fcop::pad_of(no_pad, fcop::kGun) == "A" && pressed(no_pad, {'Q'}) == fcop::kJinkLeft, "the gamepad stays");

    // Num Lock off adds no second meaning to a key of the file.
    const fcop::Bindings taken = fcop::parse_controls(with_line(0, "Keyboard: Left"));
    check(pressed(taken, {VK_LEFT}) == fcop::kForward, "the arrow is what the file says");
    // Unknown names count by their first character; Escape and F10 (the code of y) stay with the menus.
    check(pressed(fcop::parse_controls(with_line(0, "Keyboard: Zebra")), {'Z'}) == fcop::kForward, "first character");
    check(pressed(fcop::parse_controls(with_line(0, "Keyboard: y")), {VK_F10}) == 0, "not F10");

    // The player's own keys in futurecop.ini win.
    fcop::Settings s;
    s.keys[0] = "I";
    const fcop::Bindings over = fcop::bindings_of(s, own);
    check(pressed(over, {'I'}) == fcop::kForward && pressed(over, {'W'}) == 0 && pressed(over, {'S'}) == fcop::kBack,
          "futurecop.ini goes over the file");
}

RE_TEST(broken_controls_txt_is_refused) {
    check(refusal(file_of(kFirst)).empty(), "the good one");
    const std::string bad_lines[] = {"",
                                     "Unknown",
                                     "Keyboard",
                                     "Keyboard:",
                                     "Keyboard: ",
                                     "keyboard: W",
                                     "Mouse: Left",
                                     "Joystick: Button17",
                                     "Joystick: ",
                                     "Joystick: Fire",
                                     "Keyboard: " + std::string(200, 'W')};
    for (const std::string& line : bad_lines)
        check(refusal(with_line(4, line)).find("line 5: ") == 0, "refused: " + line.substr(0, 20));
    check(!refusal("").empty() && !refusal(std::string(5000, '\0')).empty(), "empty, zeros");
    std::string cut = file_of(kFirst);
    cut.resize(cut.size() / 2);
    check(!refusal(cut).empty(), "the lines of player 2 are missing");

    const std::wstring path = fcop::test::exe_folder() + L"\\test-controls.txt";
    DeleteFileW(path.c_str());
    check(!fcop::load_controls(path), "no file, nothing chosen");
    write(path, file_of(kFirst));
    const auto good = fcop::load_controls(path);
    check(good && pressed(*good, {'W'}) == fcop::kForward, "read from the file");
    for (const std::string& text : {with_line(2, "Unknown"), file_of(kFirst) + std::string(20000, 'x')}) {
        write(path, text);
        std::string why;
        try {
            fcop::load_controls(path);
        } catch (const std::runtime_error& e) {
            why = e.what();
        }
        check(why.find("test-controls.txt: ") != std::string::npos, "names the file: " + why);
    }
    DeleteFileW(path.c_str());
}

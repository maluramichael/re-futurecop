#include "platform/bindings.h"

#include <algorithm>
#include <iterator>

#include "core/os.h"
#include "re/key_names.h"
#include "sim/player.h"

namespace fcop {
namespace {

// The first keyboard layout of the original, on the number pad; the second code is the same key with Num Lock off.
constexpr Binding kOriginalKeys[] = {
    {VK_NUMPAD8, kForward}, {VK_UP, kForward},        {VK_NUMPAD5, kBack},    {VK_CLEAR, kBack},
    {VK_NUMPAD6, kRight},   {VK_RIGHT, kRight},       {VK_NUMPAD4, kLeft},    {VK_LEFT, kLeft},
    {'Z', kJump},           {VK_NUMPAD2, kAction},    {VK_DOWN, kAction},     {VK_NUMPAD7, kJinkLeft},
    {VK_HOME, kJinkLeft},   {VK_NUMPAD9, kJinkRight}, {VK_PRIOR, kJinkRight}, {VK_TAB, kView},
    {VK_SPACE, kGun},       {VK_MENU, kHeavy},        {VK_CONTROL, kSpecial}, {VK_NUMPAD0, kTarget},
    {VK_INSERT, kTarget},   {'M', kMapKey},
};
constexpr Binding kModernKeys[] = {
    {'W', kForward},   {VK_UP, kForward}, {'S', kBack},       {VK_DOWN, kBack},  {'D', kRight},     {VK_RIGHT, kRight},
    {'A', kLeft},      {VK_LEFT, kLeft},  {'Q', kJinkLeft},   {'E', kJinkRight}, {VK_SPACE, kJump}, {VK_SHIFT, kAction},
    {'F', kTransform}, {'V', kView},      {VK_CONTROL, kGun}, {'J', kGun},       {VK_MENU, kHeavy}, {'K', kHeavy},
    {'C', kSpecial},   {'L', kSpecial},   {'R', kTarget},     {'M', kMapKey},
};
// The numbers of the original's first joystick layout.
constexpr Binding kOriginalPad[] = {
    {kInputUp, kForward},
    {kInputRight, kRight},
    {kInputDown, kBack},
    {kInputLeft, kLeft},
    {kInputY, kJump},
    {kInputLB, kAction},
    {kInputBack, kJinkLeft},
    {kInputStart, kJinkRight},
    {kInputRS, kView},
    // Assumed: fire on the first three buttons, change target on the one that transforms with action.
    {kInputA, kGun},
    {kInputB, kHeavy},
    {kInputX, kSpecial},
    {kInputRB, kTarget},
    {kInputLS, kMapKey},
};
// An Xbox pad.
constexpr Binding kModernPad[] = {
    {kInputUp, kForward},  {kInputRight, kRight}, {kInputDown, kBack},    {kInputLeft, kLeft}, {kInputRT, kGun},
    {kInputLT, kHeavy},    {kInputX, kSpecial},   {kInputRS, kTarget},    {kInputA, kJump},    {kInputB, kAction},
    {kInputY, kTransform}, {kInputLB, kJinkLeft}, {kInputRB, kJinkRight}, {kInputBack, kView}, {kInputStart, kMapKey},
};

constexpr unsigned button_of(std::size_t action) {
    return 1u << action;
}

int pad_input(const std::string& name) {
    for (std::size_t i = 0; i < std::size(kPadInputNames); ++i)
        if (_wcsicmp(wide(name).c_str(), wide(kPadInputNames[i]).c_str()) == 0) return 1 << i;
    return 0;
}

bool has_button(const std::vector<Binding>& bindings, unsigned button) {
    return std::any_of(bindings.begin(), bindings.end(), [&](const Binding& b) { return b.button == button; });
}

std::vector<Binding> over_layout(std::vector<Binding> own, const std::vector<Binding>& layout) {
    std::vector<Binding> out = own;
    for (const Binding& b : layout) {
        const bool taken = std::any_of(own.begin(), own.end(), [&](const Binding& o) { return o.code == b.code; });
        if (!taken && !has_button(own, b.button)) out.push_back(b);
    }
    return out;
}

}  // namespace

Bindings layout_bindings(Layout layout) {
    if (layout == Layout::Original)
        return {{std::begin(kOriginalKeys), std::end(kOriginalKeys)},
                {std::begin(kOriginalPad), std::end(kOriginalPad)},
                true,
                true};
    return {{std::begin(kModernKeys), std::end(kModernKeys)}, {std::begin(kModernPad), std::end(kModernPad)}};
}

Bindings bindings_of(const Settings& settings, Layout layout) {
    std::vector<Binding> keys, pad;
    for (std::size_t i = 0; i < kActionCount; ++i) {
        for (const int key : own_keys(settings.keys[i])) keys.push_back({key, button_of(i)});
        if (const int input = pad_input(settings.pad_buttons[i])) pad.push_back({input, button_of(i)});
    }
    const Bindings base = layout_bindings(layout);
    return {over_layout(keys, base.keys), over_layout(pad, base.pad), base.keys_chord && !has_button(keys, kTransform),
            base.pad_chord && !has_button(pad, kTransform)};
}

bool can_bind(int virtual_key) {
    constexpr int kF1 = 0x70, kF6 = 0x75, kLast = 0xFE;
    return virtual_key >= VK_BACK && virtual_key <= kLast && virtual_key != VK_ESCAPE && virtual_key != VK_F10 &&
           (virtual_key < kF1 || virtual_key > kF6);
}

std::vector<int> own_keys(const std::string& value) {
    std::vector<int> keys = re::keys_from_list(value);
    keys.erase(std::remove_if(keys.begin(), keys.end(), [](int key) { return !can_bind(key); }), keys.end());
    return keys;
}

std::string pad_input_name(const std::string& value) {
    const int input = pad_input(value);
    for (std::size_t i = 0; i < std::size(kPadInputNames); ++i)
        if (input == 1 << i) return kPadInputNames[i];
    return {};
}

std::string keys_of(const Bindings& bindings, unsigned button) {
    std::vector<int> keys;
    for (const Binding& b : bindings.keys)
        // VK_CLEAR has no name: the 5 of the number pad without Num Lock, beside which it stands.
        if (b.button == button && b.code != VK_CLEAR) keys.push_back(b.code);
    return re::key_list_text(keys);
}

std::string pad_of(const Bindings& bindings, unsigned button) {
    std::string out;
    for (const Binding& b : bindings.pad)
        for (std::size_t i = 0; i < std::size(kPadInputNames); ++i)
            if (b.button == button && b.code == 1 << i)
                out += (out.empty() ? "" : ",") + std::string(kPadInputNames[i]);
    return out;
}

}  // namespace fcop

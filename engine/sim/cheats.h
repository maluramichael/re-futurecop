#pragma once
#include <cstdint>
#include <string_view>

// The cheats of the PC version: with F10 held the keys F1 to F4 are the digits of a code, F5 applies it, F6 forgets
// it. The codes and what they do are read from the program (HandleCheatCode 0x44ec90, docs/spielablauf.md).
namespace fcop {

enum class Cheat {
    None,
    Armour,
    MaxArmour,
    Gun,  // the three refills and the three boosts in the order of the slots
    Heavy,
    Special,
    BoostGun,
    BoostHeavy,
    BoostSpecial,
    Points,  // 200 in Precinct Assault
    Win,
    Invulnerable,  // and no round is used up
    SuperJump,
    Black,  // the other colour of the walker, on and off
};

struct CheatCode {
    std::string_view keys;  // 1 to 4 for F1 to F4
    Cheat cheat;
};
constexpr CheatCode kCheats[] = {
    {"2143", Cheat::Armour},        {"331441221", Cheat::MaxArmour},   {"24131342", Cheat::Gun},
    {"43124312", Cheat::Heavy},     {"2124213", Cheat::Special},       {"44433341", Cheat::BoostGun},
    {"2224343", Cheat::BoostHeavy}, {"2421324", Cheat::BoostSpecial},  {"4243123", Cheat::Points},
    {"24243131", Cheat::Win},       {"44114132", Cheat::Invulnerable}, {"44442312314", Cheat::SuperJump},
    {"21433412", Cheat::Black}};

class CheatKeys {
public:
    // One step: which of F1 to F6 are down (bits 0 to 5) and whether F10 is. A cheat in the step F5 goes down.
    Cheat step(unsigned keys, bool f10) {
        const unsigned pressed = keys & ~last_;
        last_ = keys;
        if (!f10) return Cheat::None;
        int key = -1;  // as the program: the last of those that went down
        for (int i = 0; i < 6; ++i)
            if (pressed & (1u << i)) key = i;
        if (key >= 0 && key < 4) code_ = code_ * 4 + static_cast<std::uint32_t>(key);
        if (key == 5) code_ = 0;
        if (key != 4) return Cheat::None;
        // The program keeps the number typed, not the keys: F1 is the digit 0, so presses of F1 before a code that
        // itself does not begin with F1 change nothing. A known code stays, F5 applies it again.
        for (const CheatCode& c : kCheats)
            if (number(c.keys) == code_) return c.cheat;
        code_ = 0;
        return Cheat::None;
    }

private:
    static std::uint32_t number(std::string_view keys) {
        std::uint32_t n = 0;
        for (const char c : keys) n = n * 4 + static_cast<std::uint32_t>(c - '1');
        return n;
    }

    std::uint32_t code_ = 0;
    unsigned last_ = 0;
};

}  // namespace fcop

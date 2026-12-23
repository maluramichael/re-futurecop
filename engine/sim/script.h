#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "data/scripts.h"

// The stack machine of the mission scripts and what they remember: variables, flags and timers. What an operation
// does to the world is the caller's (sim/triggers.h). docs/formate.md lists the operations.
namespace fcop {

class ScriptMachine {
public:
    static constexpr int kVariables = 57, kPointed = 4, kTimers = 32, kFlags = 100;

    // An operation that reaches the world: radio (0x0C to 0x0F: a the message), property (0x2F: a the actor, b the
    // property) and the messages (0x38 to 0x3E: a the addressee, b the message, c its value). An actor number 0 has
    // already become the script's own. The result is read for 0x0E, 0x0F and 0x2F only.
    using Act = std::function<int(int op, int a, int b, int c)>;

    // The variables of a new game; seed for those the program fills with random numbers.
    ScriptMachine(Act act, unsigned seed);

    // Runs the script at code[at] for the actor self and returns the top of the stack at its end; an empty script
    // gives 1. argument is what the trigger hands over, id the other actor of it, on the stack from the start.
    int run(const Code& code, std::size_t at, int self = 0, int argument = 0, int id = -1);
    // Lets the timers run down, in 1/300 s.
    void tick(int ticks);

    // What the program itself sets, such as the weapons of the player.
    void set_variable(int i, int value) {
        if (i >= 0 && i < kVariables) variables_[i] = value;
    }
    void set_pointed(int i, int value) {
        if (i >= 0 && i < kPointed) pointed_[i] = value;
    }
    void set_flag(int i, int value) {
        if (i >= 0 && i < kFlags) flags_[i] = value;
    }
    int variable(int i) const { return i >= 0 && i < kVariables ? variables_[i] : 0; }
    int pointed(int i) const { return i >= 0 && i < kPointed ? pointed_[i] : 0; }
    int flag(int i) const { return i >= 0 && i < kFlags ? flags_[i] : 0; }
    // What a script did that the machine does not know, since the last call.
    std::vector<std::string> take_errors();

private:
    int& at(int op, int index);
    int random() { return static_cast<int>((rng_ = rng_ * 214013u + 2531011u) >> 16 & 0x7FFF); }

    Act act_;
    std::array<int, kVariables> variables_{};
    std::array<int, kPointed> pointed_{};
    std::array<int, kTimers> timers_{};
    std::array<int, kFlags> flags_{};
    std::array<int, 32> table_{};  // the random numbers a script can name
    std::vector<std::string> errors_;
    unsigned rng_;
    int nowhere_ = 0;
};

}  // namespace fcop

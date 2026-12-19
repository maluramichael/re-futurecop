#include "sim/script.h"

#include <algorithm>

namespace fcop {
namespace {

// The bank an operation on a variable, pointed variable, timer or flag works on: 0 to 3, by its place in its group.
enum Bank { kVariable, kPointer, kTimer, kFlag };

int bank_of(int op) {
    if (op >= 0x10 && op <= 0x13) return op - 0x10;
    return (op - (op >= 0x30 ? 0x30 : op >= 0x1D ? 0x1D : 0x15)) % 4;
}

}  // namespace

ScriptMachine::ScriptMachine(Act act, unsigned seed) : act_(std::move(act)), rng_(seed) {
    variables_[0] = 3;
    variables_[4] = 4;
    for (int i = 6; i <= 9; ++i) variables_[i] = random() % 1000;
    // Which weapons the player has: their numbers (load conditions of the weapon definitions).
    variables_[11] = 16;
    variables_[12] = 32;
    variables_[14] = 16;
    variables_[15] = 32;
    for (int& n : table_) n = random() % 1000;
    timers_.fill(-10);
}

int& ScriptMachine::at(int op, int index) {
    const int bank = bank_of(op);
    const int size = bank == kVariable ? kVariables : bank == kPointer ? kPointed : bank == kTimer ? kTimers : kFlags;
    if (index < 0 || index >= size) {
        errors_.push_back("script " + std::string(op_name(op)) + ": no index " + std::to_string(index));
        nowhere_ = 0;
        return nowhere_;
    }
    return bank == kVariable  ? variables_[index]
           : bank == kPointer ? pointed_[index]
           : bank == kTimer   ? timers_[index]
                              : flags_[index];
}

int ScriptMachine::run(const Code& code, std::size_t start, int self, int argument, int id) {
    if (start >= code.size() || !code[start]) return 1;
    std::vector<int> stack{1};
    if (id >= 0) stack.push_back(id);
    const auto pop = [&] {
        if (stack.empty()) {
            errors_.push_back("script at " + std::to_string(start) + ": stack is empty");
            return 0;
        }
        const int top = stack.back();
        stack.pop_back();
        return top;
    };
    // Sums and differences wrap as in the original.
    const auto sum = [](int x, int y) { return static_cast<int>(static_cast<unsigned>(x) + static_cast<unsigned>(y)); };
    const auto difference = [](int x, int y) {
        return static_cast<int>(static_cast<unsigned>(x) - static_cast<unsigned>(y));
    };

    Instruction in;
    for (std::size_t pc = start, next = 0; pc < code.size() && code[pc]; pc = next) {
        if (!decode(code, pc, in, next)) {
            errors_.push_back("unknown script opcode " + std::to_string(in.op) + " at " + std::to_string(pc));
            return 0;
        }
        const int op = in.op;
        if (op == kPush || (op >= 0x01 && op <= 0x04)) {
            stack.push_back(in.value);
            continue;
        }
        if (op == 0x05) {
            stack.push_back(argument);
            continue;
        }
        if (op == 0x08) {
            next = in.value;
            continue;
        }
        // Everything else takes one, two or three values; t is the top one.
        const int t = pop(), s = op > 0x1C ? pop() : 0, a = op > 0x37 ? pop() : 0;
        switch (op) {
            case 0x09:
                stack.push_back(!t);
                break;
            case 0x0B:
                // Below zero: a new number under -t; else one of 32 fixed ones.
                stack.push_back(t < 0 ? static_cast<int>(random() % -static_cast<long long>(t)) : table_[t & 31]);
                break;
            case 0x0C:
            case 0x0D:
                act_(op, t, 0, 0);
                break;
            case 0x0E:
            case 0x0F:
                stack.push_back(act_(op, t, 0, 0));
                break;
            case 0x10:
            case 0x11:
            case 0x13:
                stack.push_back(at(op, t));
                break;
            case 0x12:
                stack.push_back(at(op, t) / 5);
                break;
            case 0x14:
                if (!t) next = in.value;
                break;
            case 0x15:
            case 0x16:
            case 0x17:
            case 0x18: {
                int& v = at(op, t);
                v = sum(v, bank_of(op) == kTimer ? 5 : 1);
                stack.push_back(t);
                break;
            }
            case 0x19:
            case 0x1A:
            case 0x1B:
            case 0x1C: {
                int& v = at(op, t);
                v = difference(v, bank_of(op) == kTimer ? 5 : 1);
                stack.push_back(t);
                break;
            }
            case 0x1D:
            case 0x1E:
            case 0x20:
                at(op, t) = s;
                break;
            case 0x1F:
                at(op, t) = s * 5;
                break;
            case 0x21:
                stack.push_back(s == t);
                break;
            case 0x22:
                stack.push_back(s != t);
                break;
            case 0x23:
                stack.push_back(t < s);
                break;
            case 0x24:
                stack.push_back(t <= s);
                break;
            case 0x25:
                stack.push_back(s < t);
                break;
            case 0x26:
                stack.push_back(s <= t);
                break;
            case 0x27:
                stack.push_back(sum(t, s));
                break;
            case 0x28:
                stack.push_back(difference(s, t));
                break;
            case 0x29:
                stack.push_back(static_cast<int>(static_cast<unsigned>(s) * static_cast<unsigned>(t)));
                break;
            case 0x2A:
                stack.push_back(t ? static_cast<int>(static_cast<long long>(s) / t) : 0);
                break;
            case 0x2B:
                stack.push_back(t ? static_cast<int>(static_cast<long long>(s) % t) : 0);
                break;
            case 0x2C:
                stack.push_back(s && t);
                break;
            case 0x2D:
                stack.push_back(s || t);
                break;
            case 0x2E:
                if (!s) return t;
                break;
            case 0x2F:
                stack.push_back(act_(op, s ? s : self, t, 0));
                break;
            case 0x30:
            case 0x31:
            case 0x32:
            case 0x33:
            case 0x34:
            case 0x35:
            case 0x36:
            case 0x37: {
                int& v = at(op, t);
                const int by = bank_of(op) == kTimer ? s * 5 : s;
                v = op < 0x34 ? sum(v, by) : difference(v, by);
                stack.push_back(t);
                break;
            }
            case 0x38:
                act_(op, a ? a : self, s, t);
                break;
            default:  // 0x39 to 0x3E, the only ones decode() lets through besides
                act_(op, a, s, t);
                break;
        }
    }
    return stack.empty() ? 0 : stack.back();
}

void ScriptMachine::tick(int ticks) {
    for (int& t : timers_)
        if (t > 0) {
            t -= ticks;
            if (t < 5) t = 0;
        }
    pointed_[0] += ticks;  // vermutet: the first pointed variable is the clock of the game
    // The third one counts down to the end of the mission.
    if (pointed_[2] > 0) pointed_[2] = std::max(0, pointed_[2] - ticks);
}

std::vector<std::string> ScriptMachine::take_errors() {
    std::vector<std::string> out;
    out.swap(errors_);
    return out;
}

}  // namespace fcop

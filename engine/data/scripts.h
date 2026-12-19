#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "data/mission_file.h"

// The mission logic as the files hold it: byte code for a stack machine (RPNS, the two inline scripts of an actor's
// SHDR and the code of Cfun), timed events (Cfun) and the table of radio messages (Ctos). docs/formate.md.
namespace fcop {

using Code = std::vector<std::uint8_t>;

// One instruction. value is the number a push brings, or the position a jump leads to.
struct Instruction {
    std::size_t at = 0;
    int op = 0;  // the byte; every byte with the top bit set counts as kPush
    std::int32_t value = 0;
};

constexpr int kPush = 0x80;

// The name of an operation as docs/formate.md lists it, nullptr for one the engine does not know.
const char* op_name(int op);

// The instruction at at and where the next one starts. false, with op the byte, when it is no instruction or cut off.
bool decode(const Code& code, std::size_t at, Instruction& out, std::size_t& next);

struct Listing {
    std::vector<Instruction> ops;  // the end byte last
    std::string error;             // the first byte that is no instruction, or the script that does not end
};
// The script from start up to the end byte that no jump leads past.
Listing disassemble(const Code& code, std::size_t start);

// When the three scripts of an actor run.
enum Slot { kOnHit = 0, kOnRemoved = 1, kOnUse = 2 };

struct ActorScripts {
    std::array<std::uint32_t, 3> slot{};  // offsets into code
    // Of a Cact: run at load, a zero leaves the actor out. Of a Csac: at every spawn. Empty when there is none.
    Code condition, action;
};

// A record of Cfun; times in ticks of 1/300 s.
struct ScriptTimer {
    int repeat = 0;  // how often it still runs, -1 for ever
    int interval = 0;
    bool full = false;                        // the first round is a whole interval, else a random part of one
    std::uint32_t condition = 0, action = 0;  // offsets into timer_code
};

struct MissionScripts {
    std::string error;
    Code code, timer_code;
    std::map<std::uint32_t, ActorScripts> actors;  // by actor number
    std::vector<ScriptTimer> timers;
    // Stream names without ".stream", by the number a script asks for.
    std::vector<std::string> radio;
};
MissionScripts load_scripts(const MissionFile& mission);

}  // namespace fcop

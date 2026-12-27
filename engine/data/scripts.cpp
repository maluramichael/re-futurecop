#include "data/scripts.h"

#include <algorithm>
#include <climits>
#include <cstdlib>

#include "data/chunks.h"

namespace fcop {
namespace {

// Where an actor's header names its scripts, counted from byte 20 of the SHDR chunk.
constexpr std::size_t kSlots = 16, kLengths = 28, kInline = 36;

Code bytes(const std::uint8_t* from, std::size_t size) {
    return {from, from + size};
}

ActorScripts actor_scripts(const Code& header) {
    ActorScripts out;
    if (header.size() < kLengths) return out;
    for (std::size_t i = 0; i < out.slot.size(); ++i) out.slot[i] = le32(header.data() + kSlots + 4 * i);
    if (header.size() < kInline) return out;
    const std::size_t first = le32(header.data() + kLengths), second = le32(header.data() + kLengths + 4);
    if (first > header.size() - kInline || second > header.size() - kInline - first) return out;
    const std::uint8_t* at = header.data() + kInline;
    if (first && at[0]) out.condition = bytes(at, first);
    if (second && at[first]) out.action = bytes(at + first, second);
    return out;
}

}  // namespace

const char* op_name(int op) {
    switch (op) {
        case 0x00:
            return "end";
        case 0x01:
            return "push negative";
        case 0x02:
            return "push byte";
        case 0x03:
            return "push word";
        case 0x04:
            return "push long";
        case 0x05:
            return "push argument";
        case 0x08:
            return "jump";
        case 0x09:
            return "not";
        case 0x0B:
            return "random";
        case 0x0C:
            return "radio";
        case 0x0D:
            return "radio first";
        case 0x0E:
            return "radio if idle";
        case 0x0F:
            return "radio now";
        case 0x10:
            return "variable";
        case 0x11:
            return "pointed variable";
        case 0x12:
            return "timer";
        case 0x13:
            return "flag";
        case 0x14:
            return "jump if zero";
        case 0x15:
            return "increment variable";
        case 0x16:
            return "increment pointed variable";
        case 0x17:
            return "increment timer";
        case 0x18:
            return "increment flag";
        case 0x19:
            return "decrement variable";
        case 0x1A:
            return "decrement pointed variable";
        case 0x1B:
            return "decrement timer";
        case 0x1C:
            return "decrement flag";
        case 0x1D:
            return "set variable";
        case 0x1E:
            return "set pointed variable";
        case 0x1F:
            return "set timer";
        case 0x20:
            return "set flag";
        case 0x21:
            return "equal";
        case 0x22:
            return "not equal";
        case 0x23:
            return "greater";
        case 0x24:
            return "greater or equal";
        case 0x25:
            return "less";
        case 0x26:
            return "less or equal";
        case 0x27:
            return "add";
        case 0x28:
            return "subtract";
        case 0x29:
            return "multiply";
        case 0x2A:
            return "divide";
        case 0x2B:
            return "modulo";
        case 0x2C:
            return "and";
        case 0x2D:
            return "or";
        case 0x2E:
            return "return unless";
        case 0x2F:
            return "property";
        case 0x30:
            return "add to variable";
        case 0x31:
            return "add to pointed variable";
        case 0x32:
            return "add to timer";
        case 0x33:
            return "add to flag";
        case 0x34:
            return "subtract from variable";
        case 0x35:
            return "subtract from pointed variable";
        case 0x36:
            return "subtract from timer";
        case 0x37:
            return "subtract from flag";
        case 0x38:
            return "message";
        case 0x39:
            return "message to group";
        case 0x3A:
            return "message to team";
        case 0x3B:
            return "path node";
        case 0x3C:
            return "spawner";
        case 0x3D:
            return "spawner group";
        case 0x3E:
            return "map mark";
        case kPush:
            return "push";
        default:
            return nullptr;
    }
}

bool decode(const Code& code, std::size_t at, Instruction& out, std::size_t& next) {
    out = {at, 0, 0};
    if (at >= code.size()) return false;
    out.op = code[at] & 0x80 ? kPush : code[at];
    if (out.op == kPush) out.value = code[at] & 0x7F;
    if (!op_name(out.op)) return false;
    const std::size_t extra = out.op == 0x01 || out.op == 0x02 || out.op == 0x08 || out.op == 0x14 ? 1
                              : out.op == 0x03                                                     ? 2
                              : out.op == 0x04                                                     ? 4
                                                                                                   : 0;
    next = at + 1 + extra;
    if (next > code.size()) return false;
    std::uint32_t number = 0;
    for (std::size_t i = at + 1; i < next; ++i) number = number << 8 | code[i];
    if (out.op == 0x01) out.value = -static_cast<std::int32_t>(number) - 1;
    if (out.op == 0x02) out.value = static_cast<std::int32_t>(number) + 128;
    if (out.op == 0x03 || out.op == 0x04) out.value = static_cast<std::int32_t>(number);
    // A jump counts from the byte that holds its length.
    if (out.op == 0x08 || out.op == 0x14) out.value = static_cast<std::int32_t>(at + 1 + number);
    return true;
}

Listing disassemble(const Code& code, std::size_t start) {
    Listing out;
    std::size_t far = start;  // the farthest a jump leads
    for (std::size_t at = start, next = 0; at < code.size(); at = next) {
        Instruction in;
        if (!decode(code, at, in, next)) {
            out.error = "unknown script opcode " + std::to_string(in.op) + " at " + std::to_string(at);
            return out;
        }
        if (in.op == 0x08 || in.op == 0x14) far = std::max(far, static_cast<std::size_t>(in.value));
        out.ops.push_back(in);
        if (in.op == 0 && at >= far) return out;
    }
    out.error = "script at " + std::to_string(start) + " does not end";
    return out;
}

MissionScripts load_scripts(const MissionFile& mission) {
    MissionScripts out;
    std::vector<std::uint32_t> offsets;  // of the radio table, from the first stream on
    for (const Resource& r : mission.resources) {
        if (r.type == "RPNS") {
            out.code = r.data;
        } else if (r.type == "Cact" || r.type == "Csac") {
            const std::vector<Chunk> chunks = read_chunks(r.data);
            const Chunk act = find_chunk(chunks, "tACT");
            if (act.size >= 4) out.actors.emplace(le32(act.data), actor_scripts(r.header));
        } else if (r.type == "Cfun") {
            const std::vector<Chunk> chunks = read_chunks(r.data);
            const Chunk fun = find_chunk(chunks, "tFUN"), text = find_chunk(chunks, "tEXT");
            if (fun.size < 4 || text.size < 4) {
                out.error = "Cfun is damaged";
                return out;
            }
            out.timer_code.assign(text.data + 4, text.data + text.size);
            for (std::size_t at = 4; at + 20 <= fun.size; at += 20) {
                ScriptTimer t;
                t.repeat = static_cast<std::int32_t>(le32(fun.data + at));
                const std::int32_t every = static_cast<std::int32_t>(le32(fun.data + at + 4));
                // The interval counts in fives of a tick; a negative one waits a whole round first.
                if (every > INT_MAX / 5 || every < -(INT_MAX / 5)) {
                    out.error = "Cfun has an impossible interval";
                    return out;
                }
                t.interval = std::abs(every) * 5;
                t.full = every < 0;
                t.condition = le32(fun.data + at + 12);
                t.action = le32(fun.data + at + 16);
                out.timers.push_back(t);
            }
        } else if (r.type == "Ctos") {
            const Chunk table = find_chunk(read_chunks(r.data), "tTOS");
            const std::size_t count = table.size < 8 ? 0 : le32(table.data + 4);
            for (std::size_t i = 0; i < count && 8 + 12 * (i + 1) <= table.size; ++i)
                offsets.push_back(le32(table.data + 8 + 12 * i));
        }
    }
    for (const std::uint32_t offset : offsets) {
        std::string name;
        for (const Stream& s : mission.streams)
            if (s.at - mission.streams.front().at == offset) name = s.name.substr(0, s.name.rfind(".stream"));
        out.radio.push_back(name);
    }
    return out;
}

}  // namespace fcop

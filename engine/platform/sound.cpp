#include "platform/sound.h"

#include <cstring>

#include "data/chunks.h"

namespace fcop {

bool parse_wave(const std::vector<std::uint8_t>& bytes, Wave& out) {
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
        return false;
    bool format = false;
    // The size in the RIFF header of some sounds is two bytes short, so the chunks count.
    for (std::size_t at = 12; at + 8 <= bytes.size();) {
        const std::uint8_t* c = bytes.data() + at;
        const std::size_t size = le32(c + 4);
        if (size > bytes.size() - at - 8) return false;
        if (!std::memcmp(c, "fmt ", 4) && size >= 16) {
            std::memcpy(&out.format, c + 8, 16);
            format = out.format.wFormatTag == WAVE_FORMAT_PCM;
        } else if (!std::memcmp(c, "data", 4)) {
            out.samples = c + 8;
            out.size = static_cast<std::uint32_t>(size);
            return format && size > 0;
        }
        at += 8 + size + (size & 1);
    }
    return false;
}

}  // namespace fcop

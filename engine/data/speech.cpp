#include "data/speech.h"

#include "data/chunks.h"

namespace fcop {
namespace {

constexpr std::size_t kColours = 256, kHead = 4 + kColours * 2;
constexpr std::size_t kPicture = static_cast<std::size_t>(kVideoWidth) * kVideoHeight;
// A picture lies in the file as it goes into the texture: 12 lines of 256 bytes, each holding the rows y, y + 12,
// y + 24 and y + 36 side by side.
constexpr int kLines = kVideoHeight / 4;

// A 15 bit colour, red on top, as 0xRRGGBB.
std::uint32_t colour_of(std::uint32_t v) {
    const auto wide = [](std::uint32_t five) { return (five << 3) | (five >> 2); };
    return (wide((v >> 10) & 31) << 16) | (wide((v >> 5) & 31) << 8) | wide(v & 31);
}

void put(std::vector<std::uint8_t>& out, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
}

}  // namespace

int decode_canm(const Resource& r, std::vector<std::uint32_t>& out) {
    const std::vector<std::uint8_t>& b = r.data;
    if (b.size() < kHead || (b.size() - kHead) % kPicture) return 0;
    const std::size_t count = (b.size() - kHead) / kPicture;
    if (!count || le32(b.data()) != count) return 0;
    out.reserve(out.size() + count * kPicture);
    for (std::size_t f = 0; f < count; ++f) {
        const std::uint8_t* picture = b.data() + kHead + f * kPicture;
        for (int y = 0; y < kVideoHeight; ++y) {
            const std::uint8_t* row = picture + (y % kLines * 4 + y / kLines) * kVideoWidth;
            for (int x = 0; x < kVideoWidth; ++x) {
                out.push_back(0xFF000000 | colour_of(le16(b.data() + 4 + row[x] * 2)));
            }
        }
    }
    return static_cast<int>(count);
}

bool decode_snds(const Resource& r, std::vector<std::uint8_t>& wav) {
    const std::vector<std::uint8_t>& b = r.data;
    if (b.size() <= 4 || le32(b.data()) != b.size() - 4) return false;
    const auto size = static_cast<std::uint32_t>(b.size() - 4);
    const auto tag = [&](const char* t) { wav.insert(wav.end(), t, t + 4); };
    wav.clear();
    wav.reserve(44 + size);
    tag("RIFF");
    put(wav, 36 + size, 4);
    tag("WAVE");
    tag("fmt ");
    put(wav, 16, 4);
    put(wav, 1, 2);  // PCM
    put(wav, 1, 2);  // mono
    put(wav, kVoiceRate, 4);
    put(wav, kVoiceRate, 4);  // bytes a second
    put(wav, 1, 2);
    put(wav, 8, 2);
    tag("data");
    put(wav, size, 4);
    wav.insert(wav.end(), b.begin() + 4, b.end());
    return true;
}

std::vector<SpeechClip> load_speech(const MissionFile& mission) {
    std::vector<SpeechClip> out;
    for (const Stream& stream : mission.streams) {
        SpeechClip clip;
        clip.name = stream.name.substr(0, stream.name.rfind(".stream"));
        for (const Resource& r : stream.resources) {
            if (r.type == "snds" && decode_snds(r, clip.voice))
                clip.voice_ticks = static_cast<int>((clip.voice.size() - 44) * 300 / kVoiceRate);
            if (r.type == "canm") clip.frames += decode_canm(r, clip.picture);
        }
        // The music of the mission is a stream too, without speech.
        if (!clip.voice.empty()) out.push_back(std::move(clip));
    }
    return out;
}

}  // namespace fcop

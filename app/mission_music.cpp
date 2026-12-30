#include "mission_music.h"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "core/background.h"
#include "data/music.h"
#include "data/wav.h"

namespace {

constexpr int kBlockBytes = static_cast<int>(fcop::kMusicBlock) * 2;
// After a pause the program goes on with the first block it had not read yet (0x4176e0, 0x417590). Its buffer holds 9
// (0x432660). assumption: the disc keeps it full, so the 8 blocks after the one that sounded are left out.
constexpr int kBuffered = 9;

}  // namespace

MissionMusic::MissionMusic(std::vector<std::uint8_t> wav)
    : wav_(std::move(wav)),
      voice_(fcop::background_mode()),
      blocks_(wav_.size() > fcop::kWavHeader ? static_cast<int>((wav_.size() - fcop::kWavHeader) / kBlockBytes) : 0) {}

bool MissionMusic::step(int ticks) {
    if (!blocks_) return false;
    const bool starts = !playing_;
    if (starts) voice_.loop(0, wav_);
    playing_ = true;
    ticks_ += ticks;
    return starts;
}

void MissionMusic::pause() {
    if (!playing_) return;
    const auto heard = static_cast<std::int64_t>(ticks_) * fcop::kMusicRate / 300 / fcop::kMusicBlock;
    cue(static_cast<int>((block_ + heard + kBuffered) % blocks_));
}

void MissionMusic::rewind() {
    if (blocks_) cue(0);
}

void MissionMusic::cue(int block) {
    voice_.stop(0);
    const auto first = wav_.begin() + static_cast<std::ptrdiff_t>(fcop::kWavHeader);
    std::rotate(first, first + static_cast<std::ptrdiff_t>((block - block_ + blocks_) % blocks_) * kBlockBytes,
                first + static_cast<std::ptrdiff_t>(blocks_) * kBlockBytes);
    block_ = block;
    ticks_ = 0;
    playing_ = false;
}

#include "sim/radio.h"

namespace fcop {

bool Radio::play(const std::string& name, bool first) {
    if (waiting_.size() >= kQueue) return false;
    for (const SpeechClip& clip : clips_)
        if (clip.name == name) {
            waiting_.insert(first ? waiting_.begin() : waiting_.end(), &clip);
            return true;
        }
    return false;
}

const SpeechClip* Radio::step(int ticks) {
    if (current_) {
        at_ += ticks;
        if (at_ >= current_->ticks()) current_ = nullptr;
    }
    if (current_ || waiting_.empty()) return nullptr;
    current_ = waiting_.front();
    waiting_.pop_front();
    at_ = 0;
    return current_;
}

int Radio::frame() const {
    if (!current_) return -1;
    const int f = at_ / kVideoTicks;
    return f < current_->frames ? f : -1;
}

}  // namespace fcop

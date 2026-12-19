#pragma once
#include <deque>
#include <string>
#include <vector>

#include "data/speech.h"

// The radio of a running mission: messages are asked for by the name of their stream and played one after another.
// No window, no sound: the caller plays the voice of what step() reports as begun.
namespace fcop {

class Radio {
public:
    static constexpr std::size_t kQueue = 8;  // as many as the program holds

    // The clips have to outlive the radio.
    explicit Radio(const std::vector<SpeechClip>& clips) : clips_(clips) {}

    // false when the mission has no such stream or the queue is full. first puts it ahead of those waiting.
    bool play(const std::string& name, bool first = false);
    // Nothing plays and nothing waits.
    bool idle() const { return !current_ && waiting_.empty(); }
    // Lets time pass, in 1/300 s. Returns the message that began with this call, else nullptr.
    const SpeechClip* step(int ticks);

    const SpeechClip* current() const { return current_; }
    // The number of the picture on show, -1 when there is none: between messages, for voices without picture and
    // after the last picture of a longer voice.
    int frame() const;

private:
    const std::vector<SpeechClip>& clips_;
    std::deque<const SpeechClip*> waiting_;
    const SpeechClip* current_ = nullptr;
    int at_ = 0;  // ticks into the current message
};

}  // namespace fcop

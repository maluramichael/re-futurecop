#pragma once
#include <memory>
#include <string>

#include "gfx/image.h"

namespace fcop {

// One film of the game (MPEG-1), decoded by DirectShow of Windows, elsewhere by the program ffmpeg and without sound
// (docs/macos.md). Video arrives as pictures, so the window draws
// films like everything else; sound goes straight to the default device, muted in background mode. No call here waits
// for ever: a film that does not open in time is refused, one that stops delivering counts as finished.
class Film {
public:
    // Starts playing, volume as in set_volume(). nullptr when the file is missing or cannot be decoded in time.
    static std::unique_ptr<Film> open(const std::wstring& path, bool with_sound, float volume = 1);
    ~Film();
    Film(const Film&) = delete;
    Film& operator=(const Film&) = delete;

    // The picture due now; false until the first one arrived.
    bool frame(Image& out);
    bool finished();
    // A factor on its sound, 1 as in the file. Background mode stays muted.
    void set_volume(float volume);

    // What the device got so far, before the volume: the length and the largest sample, 0 without sound.
    struct Sound {
        double seconds = 0;
        int peak = 0;
    };
    Sound sound() const;

private:
    struct Graph;
    explicit Film(std::unique_ptr<Graph> graph);
    std::unique_ptr<Graph> graph_;
};

}  // namespace fcop

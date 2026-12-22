#pragma once
#include <memory>
#include <string>

#include "gfx/image.h"

namespace fcop {

// One film of the game (MPEG-1), decoded by DirectShow of Windows, elsewhere by the program ffmpeg and without sound
// (docs/macos.md). Video arrives as pictures, so the window draws
// films like everything else; sound goes straight to the default device, muted in background mode. CoInitialize must
// have run.
class Film {
public:
    // Starts playing. nullptr when the file is missing or Windows cannot decode it.
    static std::unique_ptr<Film> open(const std::wstring& path, bool with_sound);
    ~Film();
    Film(const Film&) = delete;
    Film& operator=(const Film&) = delete;

    // The picture due now; false until the first one arrived.
    bool frame(Image& out);
    bool finished();

    // The sound handed to the device so far: its length and its largest sample, 0 without sound.
    struct Sound {
        double seconds = 0;
        int peak = 0;
    };
    Sound sound() const;

private:
    struct Graph;
    static void add_sound(Graph& graph);  // DirectShow only
    explicit Film(std::unique_ptr<Graph> graph);
    std::unique_ptr<Graph> graph_;
};

}  // namespace fcop

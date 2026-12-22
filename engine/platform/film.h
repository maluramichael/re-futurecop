#pragma once
#include <memory>
#include <string>

#include "gfx/image.h"

namespace fcop {

// One film of the game (MPEG-1), decoded by DirectShow of Windows, elsewhere by the program ffmpeg and without sound
// (docs/macos.md). Video arrives as pictures, so the window draws
// films like everything else; sound goes straight to the default device. CoInitialize must have run.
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

private:
    struct Graph;
    explicit Film(std::unique_ptr<Graph> graph);
    std::unique_ptr<Graph> graph_;
};

}  // namespace fcop

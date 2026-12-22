#include "system.h"

#include <SDL.h>

namespace {

constexpr char kTitle[] = "re-futurecop";

}  // namespace

void show_message(const fcop::Window* owner, const std::wstring& text, bool error) {
    SDL_ShowSimpleMessageBox(error ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION, kTitle,
                             fcop::utf8(text).c_str(), owner ? static_cast<SDL_Window*>(owner->handle()) : nullptr);
}

bool ask(const fcop::Window& owner, const std::wstring& question) {
    const std::string text = fcop::utf8(question);
    const SDL_MessageBoxButtonData buttons[] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "No"},
                                                {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Yes"}};
    const SDL_MessageBoxData box = {SDL_MESSAGEBOX_INFORMATION,
                                    static_cast<SDL_Window*>(owner.handle()),
                                    kTitle,
                                    text.c_str(),
                                    2,
                                    buttons,
                                    nullptr};
    int pressed = 0;
    return SDL_ShowMessageBox(&box, &pressed) == 0 && pressed == 1;
}

// ponytail: no dialog here, the file says what each line does.
bool edit_settings(const fcop::Window& owner, fcop::Settings& /*settings*/, const std::wstring& ini) {
    show_message(&owner, L"The settings are in " + ini + L". They count from the next start.", false);
    return false;
}

SIZE largest_window() {
    SDL_Rect room = {0, 0, 640, 480};
    int points = 0, pixels = 0;
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) == 0) {
        SDL_GetDisplayUsableBounds(0, &room);
        // How many pixels a point has shows only a window.
        if (SDL_Window* probe = SDL_CreateWindow("", 0, 0, 64, 64, SDL_WINDOW_HIDDEN | SDL_WINDOW_ALLOW_HIGHDPI)) {
            SDL_GetWindowSize(probe, &points, nullptr);
            SDL_GetWindowSizeInPixels(probe, &pixels, nullptr);
            SDL_DestroyWindow(probe);
        }
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
    constexpr int kTitleBar = 32;  // points
    const int scale = points > 0 && pixels > points ? pixels / points : 1;
    return {room.w * scale, (room.h - kTitleBar) * scale};
}

void set_dpi_aware() {}

bool start_media() {
    return true;
}

void stop_media() {}

int main(int argc, char** argv) {
    std::vector<std::wstring> args;
    for (int i = 1; i < argc; ++i) args.push_back(fcop::wide(argv[i]));
    return run_program(args);
}

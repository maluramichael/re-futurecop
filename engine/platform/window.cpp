// What the window does the same way everywhere; the rest is in window_win32.cpp and window_sdl.cpp.
#include "platform/window.h"

#include <algorithm>
#include <cmath>

namespace fcop {

// The picture averaged down to 32x24 at half brightness.
Image blurred(const Image& in) {
    Image out{kBlurW, kBlurH, std::vector<uint32_t>(static_cast<size_t>(kBlurW) * kBlurH)};
    for (int y = 0; y < kBlurH; ++y)
        for (int x = 0; x < kBlurW; ++x) {
            const int left = x * in.width / kBlurW, right = std::max(left + 1, (x + 1) * in.width / kBlurW);
            const int top = y * in.height / kBlurH, bottom = std::max(top + 1, (y + 1) * in.height / kBlurH);
            unsigned r = 0, g = 0, b = 0;
            for (int j = top; j < bottom; ++j)
                for (int i = left; i < right; ++i) {
                    const uint32_t p = in.pixels[static_cast<size_t>(j) * in.width + i];
                    r += (p >> 16) & 0xFF;
                    g += (p >> 8) & 0xFF;
                    b += p & 0xFF;
                }
            const unsigned n = static_cast<unsigned>(right - left) * (bottom - top) * 2;
            out.pixels[static_cast<size_t>(y) * kBlurW + x] = ((r / n) << 16) | ((g / n) << 8) | (b / n);
        }
    return out;
}

re::Fit Window::fit() const {
    const SIZE client = client_size();
    // Menus and films keep every pixel on screen.
    return re::fit(client.cx, client.cy, shown().width, shown().height, options_.integer_scale, 0, false);
}

// Both directions take the middle of a pixel: then a picture pixel comes back from its client pixel at every scale
// of 1 and more, also between 1 and 2.
POINT Window::to_client(int x, int y) const {
    const re::Fit f = fit();
    return {static_cast<LONG>(std::ceil(f.x + (x + 0.5f) * f.scale)) - 1,
            static_cast<LONG>(std::ceil(f.y + (y + 0.5f) * f.scale)) - 1};
}

std::vector<Input> Window::take_input() {
    std::vector<Input> out;
    out.swap(input_);
    return out;
}

void Window::add(Input::Type type, POINT client) {
    const re::Fit f = fit();
    input_.push_back({type, static_cast<int>(std::floor(f.to_virtual_x(client.x + 0.5f))),
                      static_cast<int>(std::floor(f.to_virtual_y(client.y + 0.5f)))});
}

void Window::key(int virtual_key, bool down, bool repeat) {
    held_[virtual_key & 0xFF] = down;
    if (down && repeat) return;
    // Ctrl+F11 is the display's, the game does not see that press.
    if (down && performance_.key(virtual_key, held_[VK_CONTROL])) {
        if (options_.performance_changed) options_.performance_changed(performance_.level());
        return;
    }
    Input::Type type = down ? Input::Key : Input::KeyUp;
    if (down && virtual_key == VK_ESCAPE) type = Input::Escape;
    if (down && (virtual_key == VK_RETURN || virtual_key == VK_SPACE)) type = Input::Confirm;
    input_.push_back({type, 0, 0, virtual_key});
}

}  // namespace fcop

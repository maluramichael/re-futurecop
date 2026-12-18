#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fcop {

// 32-bit XRGB, rows top to bottom.
struct Image {
    int width = 0, height = 0;
    std::vector<uint32_t> pixels;
};

// Any BMP that Windows can read (the game ships 16 and 24 bit). Returns false when the file cannot be loaded.
bool load_bmp(const std::wstring& path, Image& out);
bool save_bmp(const std::wstring& path, const Image& image);

}  // namespace fcop

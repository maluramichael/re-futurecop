#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace fcop {

// 32-bit XRGB, rows top to bottom.
struct Image {
    int width = 0, height = 0;
    std::vector<uint32_t> pixels;
};

// Uncompressed BMP with 16 (X1R5G5B5), 24 or 32 bits per pixel, which is all the game ships. false on anything else
// and on cut off data.
bool decode_bmp(const uint8_t* data, size_t size, Image& out);
bool load_bmp(const std::wstring& path, Image& out);
bool save_bmp(const std::wstring& path, const Image& image);

// Copies src to (x, y) of dst, clipped to dst.
void blit(Image& dst, const Image& src, int x, int y);

}  // namespace fcop

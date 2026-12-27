#include "gfx/image.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/os.h"

namespace fcop {
namespace {

BITMAPINFOHEADER top_down_header(int width, int height) {
    BITMAPINFOHEADER h = {};
    h.biSize = sizeof(h);
    h.biWidth = width;
    h.biHeight = -height;
    h.biPlanes = 1;
    h.biBitCount = 32;
    h.biCompression = BI_RGB;
    return h;
}

uint32_t five_to_eight(uint32_t v) {
    return (v << 3) | (v >> 2);
}

}  // namespace

bool decode_bmp(const uint8_t* data, size_t size, Image& out) {
    BITMAPFILEHEADER file;
    BITMAPINFOHEADER info;
    if (size < sizeof(file) + sizeof(info)) return false;
    std::memcpy(&file, data, sizeof(file));
    std::memcpy(&info, data + sizeof(file), sizeof(info));
    const int bits = info.biBitCount;
    if (file.bfType != 0x4D42 || info.biCompression != BI_RGB || (bits != 16 && bits != 24 && bits != 32)) return false;
    // The height is checked before std::abs: the smallest number has no positive one.
    if (info.biWidth <= 0 || info.biWidth > 4096 || info.biHeight == 0 || info.biHeight < -4096 || info.biHeight > 4096)
        return false;
    const int w = info.biWidth, h = std::abs(info.biHeight);
    const size_t row = (static_cast<size_t>(w) * bits + 31) / 32 * 4;
    if (file.bfOffBits > size || row * h > size - file.bfOffBits) return false;

    out.width = w;
    out.height = h;
    out.pixels.assign(static_cast<size_t>(w) * h, 0);
    for (int y = 0; y < h; ++y) {
        const uint8_t* src = data + file.bfOffBits + row * (info.biHeight > 0 ? h - 1 - y : y);
        uint32_t* dst = out.pixels.data() + static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            if (bits == 16) {
                const uint32_t v = src[2 * x] | (src[2 * x + 1] << 8);
                dst[x] =
                    (five_to_eight((v >> 10) & 31) << 16) | (five_to_eight((v >> 5) & 31) << 8) | five_to_eight(v & 31);
            } else {
                const uint8_t* p = src + static_cast<size_t>(x) * (bits / 8);
                dst[x] = p[0] | (p[1] << 8) | (static_cast<uint32_t>(p[2]) << 16);
            }
        }
    }
    return true;
}

bool load_bmp(const std::wstring& path, Image& out) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    std::vector<uint8_t> data;
    uint8_t buffer[65536];
    for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0 && data.size() < (64u << 20);)
        data.insert(data.end(), buffer, buffer + n);
    std::fclose(f);
    return decode_bmp(data.data(), data.size(), out);
}

bool save_bmp(const std::wstring& path, const Image& image) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    const BITMAPINFOHEADER info = top_down_header(image.width, image.height);
    const size_t bytes = image.pixels.size() * sizeof(uint32_t);
    BITMAPFILEHEADER file = {};
    file.bfType = 0x4D42;  // "BM"
    file.bfOffBits = sizeof(file) + sizeof(info);
    file.bfSize = static_cast<DWORD>(file.bfOffBits + bytes);
    const bool ok = std::fwrite(&file, sizeof(file), 1, f) == 1 && std::fwrite(&info, sizeof(info), 1, f) == 1 &&
                    std::fwrite(image.pixels.data(), 1, bytes, f) == bytes;
    return std::fclose(f) == 0 && ok;
}

void blit(Image& dst, const Image& src, int x, int y) {
    const int left = std::max(x, 0), right = std::min(x + src.width, dst.width);
    if (left >= right) return;
    for (int row = std::max(y, 0); row < std::min(y + src.height, dst.height); ++row)
        std::memcpy(dst.pixels.data() + static_cast<size_t>(row) * dst.width + left,
                    src.pixels.data() + static_cast<size_t>(row - y) * src.width + (left - x),
                    static_cast<size_t>(right - left) * sizeof(uint32_t));
}

}  // namespace fcop

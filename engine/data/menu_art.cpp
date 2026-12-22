#include "data/menu_art.h"

#include <cstdio>
#include <cstring>

#include "core/os.h"

namespace fcop {

// febmp.bin: u32 count, then count complete BMP files back to back.
bool parse_menu_art(const uint8_t* data, size_t size, MenuArt& out) {
    uint32_t count = 0;
    if (size < sizeof(count)) return false;
    std::memcpy(&count, data, sizeof(count));
    if (count > 1024) return false;
    out.clear();
    size_t at = sizeof(count);
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t length = 0;  // bfSize of the file header
        if (size - at < 6) return false;
        std::memcpy(&length, data + at + 2, sizeof(length));
        Image image;
        if (length > size - at || !decode_bmp(data + at, length, image)) return false;
        out.push_back(std::move(image));
        at += length;
    }
    return at == size;
}

bool load_menu_art(const std::wstring& path, MenuArt& out) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    std::vector<uint8_t> data;
    uint8_t buffer[65536];
    for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0 && data.size() < (64u << 20);)
        data.insert(data.end(), buffer, buffer + n);
    std::fclose(f);
    return parse_menu_art(data.data(), data.size(), out);
}

}  // namespace fcop

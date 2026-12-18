#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "gfx/image.h"

namespace fcop {

// The menu pictures of febmp.bin (docs/formate.md). Ids count from 1, id 0 means "no picture".
using MenuArt = std::vector<Image>;

// The picture of an id, nullptr for id 0 and ids past the end.
inline const Image* menu_picture(const MenuArt& art, int id) {
    return id > 0 && static_cast<size_t>(id) <= art.size() ? &art[id - 1] : nullptr;
}

// false when the data is cut off, has spare bytes or holds a picture decode_bmp cannot read.
bool parse_menu_art(const uint8_t* data, size_t size, MenuArt& out);
bool load_menu_art(const std::wstring& path, MenuArt& out);

}  // namespace fcop

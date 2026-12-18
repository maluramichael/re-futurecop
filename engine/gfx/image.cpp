#include "gfx/image.h"

#include <windows.h>

#include <cstdio>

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

}  // namespace

bool load_bmp(const std::wstring& path, Image& out) {
    const HANDLE bitmap = LoadImageW(nullptr, path.c_str(), IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
    if (!bitmap) return false;
    BITMAP info = {};
    GetObjectW(bitmap, sizeof(info), &info);
    out.width = info.bmWidth;
    out.height = info.bmHeight;
    out.pixels.assign(static_cast<size_t>(info.bmWidth) * info.bmHeight, 0);
    BITMAPINFO bi = {};
    bi.bmiHeader = top_down_header(out.width, out.height);
    const HDC dc = GetDC(nullptr);
    const int lines =
        GetDIBits(dc, static_cast<HBITMAP>(bitmap), 0, out.height, out.pixels.data(), &bi, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    DeleteObject(bitmap);
    return lines == out.height;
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

}  // namespace fcop

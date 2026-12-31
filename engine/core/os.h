#pragma once
// What the engine takes from the operating system. Windows: windows.h itself. Elsewhere (docs/macos.md): the few types
// and calls the shared code uses, with the same names and meaning. Paths may be spelled with \ there as well.
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <cstdint>
#include <cstdio>
#include <cwchar>

using BYTE = std::uint8_t;
using WORD = std::uint16_t;
using DWORD = std::uint32_t;
using LONG = std::int32_t;
using UINT = unsigned;
using BOOL = int;

struct POINT {
    LONG x, y;
};
struct SIZE {
    LONG cx, cy;
};
struct RECT {
    LONG left, top, right, bottom;
};

constexpr DWORD BI_RGB = 0;
#pragma pack(push, 1)
struct BITMAPFILEHEADER {
    WORD bfType;
    DWORD bfSize;
    WORD bfReserved1, bfReserved2;
    DWORD bfOffBits;
};
struct BITMAPINFOHEADER {
    DWORD biSize;
    LONG biWidth, biHeight;
    WORD biPlanes, biBitCount;
    DWORD biCompression, biSizeImage;
    LONG biXPelsPerMeter, biYPelsPerMeter;
    DWORD biClrUsed, biClrImportant;
};
struct WAVEFORMATEX {
    WORD wFormatTag, nChannels;
    DWORD nSamplesPerSec, nAvgBytesPerSec;
    WORD nBlockAlign, wBitsPerSample, cbSize;
};
#pragma pack(pop)
constexpr WORD WAVE_FORMAT_PCM = 1;

enum : int {
    VK_BACK = 0x08,
    VK_TAB = 0x09,
    VK_CLEAR = 0x0C,
    VK_RETURN = 0x0D,
    VK_SHIFT = 0x10,
    VK_CONTROL = 0x11,
    VK_MENU = 0x12,
    VK_ESCAPE = 0x1B,
    VK_SPACE = 0x20,
    VK_PRIOR = 0x21,
    VK_NEXT = 0x22,
    VK_HOME = 0x24,
    VK_LEFT = 0x25,
    VK_UP = 0x26,
    VK_RIGHT = 0x27,
    VK_DOWN = 0x28,
    VK_INSERT = 0x2D,
    VK_DELETE = 0x2E,
    VK_NUMPAD0 = 0x60,
    VK_NUMPAD2 = 0x62,
    VK_NUMPAD4 = 0x64,
    VK_NUMPAD5 = 0x65,
    VK_NUMPAD6 = 0x66,
    VK_NUMPAD7 = 0x67,
    VK_NUMPAD8 = 0x68,
    VK_NUMPAD9 = 0x69,
    VK_F10 = 0x79,
    VK_F11 = 0x7A,
};

constexpr DWORD INVALID_FILE_ATTRIBUTES = 0xFFFFFFFF, FILE_ATTRIBUTE_DIRECTORY = 0x10, FILE_ATTRIBUTE_NORMAL = 0x80;

FILE* _wfopen(const wchar_t* path, const wchar_t* mode);
int _wcsicmp(const wchar_t* a, const wchar_t* b);
int _putenv_s(const char* name, const char* value);
DWORD GetFileAttributesW(const wchar_t* path);
BOOL DeleteFileW(const wchar_t* path);
BOOL CreateDirectoryW(const wchar_t* path, void* security);
BOOL RemoveDirectoryW(const wchar_t* path);
// Milliseconds since the program started.
DWORD GetTickCount();
void Sleep(DWORD ms);
// Files like futurecop.ini, in UTF-8; a UTF-16 LE file with its mark is read too.
DWORD GetPrivateProfileStringW(const wchar_t* section, const wchar_t* key, const wchar_t* fallback, wchar_t* out,
                               DWORD size, const wchar_t* path);
UINT GetPrivateProfileIntW(const wchar_t* section, const wchar_t* key, int fallback, const wchar_t* path);
BOOL WritePrivateProfileStringW(const wchar_t* section, const wchar_t* key, const wchar_t* value, const wchar_t* path);

// Only for numbers, where they do the same as the ones with a size for every buffer.
#define swscanf_s std::swscanf
#endif

namespace fcop {

std::string utf8(const std::wstring& text);
std::wstring wide(const std::string& utf8_text);
// Without a separator at the end.
std::wstring exe_folder();
// Against the working directory.
std::wstring full_path(const std::wstring& path);
// System, its version and processor, for the log.
std::string system_name();

// From one GetTickCount() to a later one. The difference of the integers holds across the wrap after 49.7 days.
inline int passed_ms(DWORD now, DWORD since) {
    return static_cast<int>(now - since);
}
// A wait as a start and a length: an end time would break at that wrap.
struct Pause {
    DWORD since = 0, length = 0;
    bool running(DWORD now) const { return now - since < length; }
};

}  // namespace fcop

#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdlib>
#include <cwctype>
#include <filesystem>
#include <thread>
#include <vector>

#include "core/os.h"

namespace {

// A path as the system wants it.
std::string native(const std::wstring& path) {
    std::string out = fcop::utf8(path);
    std::replace(out.begin(), out.end(), '\\', '/');
    return out;
}

std::string trimmed(const std::string& text) {
    const std::size_t from = text.find_first_not_of(" \t"), to = text.find_last_not_of(" \t");
    return from == std::string::npos ? std::string() : text.substr(from, to - from + 1);
}

bool same_name(const std::string& a, const std::string& b) {
    return _wcsicmp(fcop::wide(a).c_str(), fcop::wide(b).c_str()) == 0;
}

struct Ini {
    std::vector<std::string> lines;  // without their ends
    std::string end = "\r\n";
    std::size_t section_end = 0;            // where a new key of the section goes
    std::size_t found = std::string::npos;  // the line of the key
    bool has_section = false;
};

// The text of a futurecop.ini that Windows wrote (UTF-16 LE with its mark) as UTF-8, which is what goes back to disk.
std::string from_utf16(const std::string& bytes) {
    std::wstring out;
    for (std::size_t i = 2; i + 1 < bytes.size(); i += 2) {
        const auto unit = static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i]) |
                                                     static_cast<unsigned char>(bytes[i + 1]) << 8);
        if (unit >= 0xDC00 && unit < 0xE000 && !out.empty() && out.back() >= 0xD800 && out.back() < 0xDC00)
            out.back() = static_cast<wchar_t>(0x10000 + ((out.back() - 0xD800) << 10) + (unit - 0xDC00));
        else
            out += static_cast<wchar_t>(unit);
    }
    return fcop::utf8(out);
}

bool read_ini(const std::string& path, const std::string& section, const std::string& key, Ini& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::string all;
    char buffer[4096];
    for (std::size_t n = sizeof(buffer); n == sizeof(buffer);) {
        n = std::fread(buffer, 1, sizeof(buffer), f);
        all.append(buffer, n);
    }
    std::fclose(f);
    if (all.compare(0, 2, "\xFF\xFE") == 0) all = from_utf16(all);
    if (!all.empty() && all.find('\r') == std::string::npos) out.end = "\n";
    bool inside = false;
    for (std::size_t at = 0; at < all.size();) {
        const std::size_t stop = std::min(all.find('\n', at), all.size());
        std::string line = all.substr(at, stop - at);
        at = stop + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.lines.push_back(line);
        const std::string text = trimmed(line);
        if (text.empty() || text[0] == ';') continue;
        if (text[0] == '[') {
            inside = !out.has_section && same_name(text.substr(1, text.find(']') - 1), section);
            out.has_section = out.has_section || inside;
        } else if (inside && out.found == std::string::npos &&
                   same_name(trimmed(text.substr(0, text.find('='))), key)) {
            out.found = out.lines.size() - 1;
        }
        if (inside) out.section_end = out.lines.size();
    }
    return true;
}

// false: no such key.
bool ini_value(const wchar_t* section, const wchar_t* key, const wchar_t* path, std::string& value) {
    Ini ini;
    if (!read_ini(native(path), fcop::utf8(section), fcop::utf8(key), ini) || ini.found == std::string::npos)
        return false;
    const std::string& line = ini.lines[ini.found];
    const std::size_t equals = line.find('=');
    value = equals == std::string::npos ? std::string() : trimmed(line.substr(equals + 1));
    // As Windows does: one pair of quotes around the value goes.
    if (value.size() >= 2 && (value[0] == '"' || value[0] == '\'') && value.back() == value[0])
        value = value.substr(1, value.size() - 2);
    return true;
}

}  // namespace

FILE* _wfopen(const wchar_t* path, const wchar_t* mode) {
    return std::fopen(native(path).c_str(), fcop::utf8(mode).c_str());
}

int _wcsicmp(const wchar_t* a, const wchar_t* b) {
    for (; *a && std::towlower(*a) == std::towlower(*b); ++a) ++b;
    return static_cast<int>(std::towlower(*a)) - static_cast<int>(std::towlower(*b));
}

int _putenv_s(const char* name, const char* value) {
    // As on Windows, an empty value removes the variable.
    return *value ? setenv(name, value, 1) : unsetenv(name);
}

DWORD GetFileAttributesW(const wchar_t* path) {
    struct stat st;
    if (stat(native(path).c_str(), &st) != 0) return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}

BOOL DeleteFileW(const wchar_t* path) {
    return unlink(native(path).c_str()) == 0;
}

BOOL CreateDirectoryW(const wchar_t* path, void* /*security*/) {
    return mkdir(native(path).c_str(), 0777) == 0;
}

BOOL RemoveDirectoryW(const wchar_t* path) {
    return rmdir(native(path).c_str()) == 0;
}

DWORD GetTickCount() {
    static const auto start = std::chrono::steady_clock::now();
    const auto passed = std::chrono::steady_clock::now() - start;
    return static_cast<DWORD>(std::chrono::duration_cast<std::chrono::milliseconds>(passed).count());
}

void Sleep(DWORD ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

DWORD GetPrivateProfileStringW(const wchar_t* section, const wchar_t* key, const wchar_t* fallback, wchar_t* out,
                               DWORD size, const wchar_t* path) {
    std::string value;
    std::wstring text = ini_value(section, key, path, value) ? fcop::wide(value) : fallback;
    if (!size) return 0;
    text.resize(std::min<std::size_t>(text.size(), size - 1));
    std::wmemcpy(out, text.c_str(), text.size() + 1);
    return static_cast<DWORD>(text.size());
}

UINT GetPrivateProfileIntW(const wchar_t* section, const wchar_t* key, int fallback, const wchar_t* path) {
    std::string value;
    if (!ini_value(section, key, path, value)) return static_cast<UINT>(fallback);
    return static_cast<UINT>(std::strtol(value.c_str(), nullptr, 10));
}

BOOL WritePrivateProfileStringW(const wchar_t* section, const wchar_t* key, const wchar_t* value, const wchar_t* path) {
    const std::string file = native(path), line = fcop::utf8(key) + "=" + fcop::utf8(value);
    Ini ini;
    read_ini(file, fcop::utf8(section), fcop::utf8(key), ini);  // a missing file is written new
    if (ini.found != std::string::npos) {
        ini.lines[ini.found] = line;
    } else {
        if (!ini.has_section) {
            ini.lines.push_back("[" + fcop::utf8(section) + "]");
            ini.section_end = ini.lines.size();
        }
        ini.lines.insert(ini.lines.begin() + static_cast<std::ptrdiff_t>(ini.section_end), line);
    }
    FILE* f = std::fopen(file.c_str(), "wb");
    if (!f) return 0;
    bool ok = true;
    for (const std::string& l : ini.lines) ok = std::fputs((l + ini.end).c_str(), f) >= 0 && ok;
    return std::fclose(f) == 0 && ok;
}

namespace fcop {

std::string utf8(const std::wstring& text) {
    std::string out;
    for (const wchar_t c : text) {
        // NOLINTNEXTLINE(bugprone-signed-char-misuse): wchar_t holds a whole code point here, no char.
        const auto v = static_cast<std::uint32_t>(c);
        const auto tail = [&](int shift) { out += static_cast<char>(0x80 | ((v >> shift) & 0x3F)); };
        if (v < 0x80) {
            out += static_cast<char>(v);
        } else if (v < 0x800) {
            out += static_cast<char>(0xC0 | (v >> 6));
            tail(0);
        } else if (v < 0x10000) {
            out += static_cast<char>(0xE0 | (v >> 12));
            tail(6);
            tail(0);
        } else {
            out += static_cast<char>(0xF0 | (v >> 18));
            tail(12);
            tail(6);
            tail(0);
        }
    }
    return out;
}

std::wstring wide(const std::string& utf8_text) {
    std::wstring out;
    for (std::size_t i = 0; i < utf8_text.size();) {
        const auto first = static_cast<unsigned char>(utf8_text[i++]);
        const int more = first < 0xC0 ? 0 : first < 0xE0 ? 1 : first < 0xF0 ? 2 : 3;
        std::uint32_t v = more ? first & (0x3Fu >> more) : first;
        for (int k = 0; k < more && i < utf8_text.size(); ++k)
            v = (v << 6) | (static_cast<unsigned char>(utf8_text[i++]) & 0x3Fu);
        out += static_cast<wchar_t>(v);
    }
    return out;
}

std::wstring exe_folder() {
    char path[PATH_MAX] = {};
#ifdef __APPLE__
    std::uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) != 0) return L".";
#else
    if (readlink("/proc/self/exe", path, sizeof(path) - 1) <= 0) return L".";
#endif
    return wide(std::filesystem::weakly_canonical(path).parent_path().string());
}

std::wstring full_path(const std::wstring& path) {
    return wide(std::filesystem::absolute(native(path)).lexically_normal().string());
}

std::string system_name() {
    utsname u = {};
    if (uname(&u) != 0) return "unknown system";
    return std::string(u.sysname) + " " + u.release + ", " + u.machine;
}

}  // namespace fcop

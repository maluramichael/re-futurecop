#pragma once
#include <windows.h>

#include <string>

namespace fcop::test {

// Next to the test exe (.local/bin or a check build), never in the system temp folder.
inline std::wstring exe_folder() {
    wchar_t path[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring full(path, n);
    return full.substr(0, full.find_last_of(L'\\'));
}

inline std::wstring wide(const std::string& text) {
    const int n = MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, nullptr, 0);
    std::wstring out(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, out.data(), n);
    return out;
}

inline std::string utf8(const std::wstring& text) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, out.data(), n, nullptr, nullptr);
    return out;
}

// Full path: LoadImageW and child processes need no particular working directory then.
inline std::wstring full_path(const std::wstring& path) {
    wchar_t out[MAX_PATH] = {};
    GetFullPathNameW(path.c_str(), MAX_PATH, out, nullptr);
    return out;
}

}  // namespace fcop::test

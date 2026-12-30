#include "core/os.h"

namespace fcop {

std::string utf8(const std::wstring& text) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring wide(const std::string& utf8_text) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8_text.c_str(), -1, nullptr, 0);
    std::wstring out(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, utf8_text.c_str(), -1, out.data(), n);
    return out;
}

std::wstring exe_folder() {
    wchar_t path[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring full(path, n);
    return full.substr(0, full.find_last_of(L'\\'));
}

std::wstring full_path(const std::wstring& path) {
    wchar_t out[MAX_PATH] = {};
    GetFullPathNameW(path.c_str(), MAX_PATH, out, nullptr);
    return out;
}

std::string system_name() {
    // GetVersionEx answers with an old version to a program without a manifest, the kernel does not.
    OSVERSIONINFOW v = {sizeof(v)};
    using Version = LONG(WINAPI*)(OSVERSIONINFOW*);
    const auto get = reinterpret_cast<Version>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
    if (get) get(&v);
    SYSTEM_INFO info = {};
    GetNativeSystemInfo(&info);
    const bool wide_processor = info.wProcessorArchitecture != PROCESSOR_ARCHITECTURE_INTEL;
    return "Windows " + std::to_string(v.dwMajorVersion) + "." + std::to_string(v.dwMinorVersion) + "." +
           std::to_string(v.dwBuildNumber) + (wide_processor ? ", 64 bit" : ", 32 bit");
}

}  // namespace fcop

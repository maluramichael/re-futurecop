#include "core/settings.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <string>

#include "core/os.h"

namespace fcop {
namespace {

constexpr wchar_t kSection[] = L"futurecop";

constexpr wchar_t kDefaults[] =
    L"; re-futurecop. Command line switches go before these values.\r\n"
    "[futurecop]\r\n"
    "; folder with the game data (the CD or an installation), empty: the folder of futurecop.exe\r\n"
    "data=\r\n"
    "; 1: straight to the menu, 0: legal notice, logo and intro film as in the original\r\n"
    "skip_intro=1\r\n"
    "; windowed or borderless (Alt+Enter toggles while running)\r\n"
    "window=windowed\r\n"
    "; window size, 0: the largest whole multiple of 640x480 that fits the screen\r\n"
    "width=0\r\n"
    "height=0\r\n"
    "; 1: scale by whole numbers only\r\n"
    "integer_scale=0\r\n"
    "; blur or black\r\n"
    "borders=blur\r\n"
    "; modern (W A S D) or original (number pad)\r\n"
    "controls=modern\r\n"
    "; your own keys, several with a comma (Space,K), empty: as the layout; not Escape, F1 to F6 and F10\r\n"
    "key_forward=\r\n"
    "key_back=\r\n"
    "key_right=\r\n"
    "key_left=\r\n"
    "key_jump=\r\n"
    "key_action=\r\n"
    "key_jink_right=\r\n"
    "key_jink_left=\r\n"
    "key_transform=\r\n"
    "key_view=\r\n"
    "key_gun=\r\n"
    "key_heavy=\r\n"
    "key_special=\r\n"
    "key_target=\r\n"
    "key_map=\r\n"
    "; your own button of the gamepad, empty: as the layout\r\n"
    "; A B X Y LB RB LT RT Back Start LS RS (press the stick) Up Down Left Right (the d-pad)\r\n"
    "pad_forward=\r\n"
    "pad_back=\r\n"
    "pad_right=\r\n"
    "pad_left=\r\n"
    "pad_jump=\r\n"
    "pad_action=\r\n"
    "pad_jink_right=\r\n"
    "pad_jink_left=\r\n"
    "pad_transform=\r\n"
    "pad_view=\r\n"
    "pad_gun=\r\n"
    "pad_heavy=\r\n"
    "pad_special=\r\n"
    "pad_target=\r\n"
    "pad_map=\r\n"
    "; the key of the menu in the game, F1 to F12\r\n"
    "menu_key=F10\r\n"
    "; 1: that menu has a teleporter into every level, for testers\r\n"
    "cheats=0\r\n"
    "; 1: the launcher closes when the game starts\r\n"
    "close_on_play=1\r\n"
    "; frames per second on the picture: off, small or detailed (Ctrl+F11 in the game)\r\n"
    "performance_display=off\r\n"
    "; top_left, top_right, bottom_left or bottom_right\r\n"
    "performance_corner=top_right\r\n"
    "; how loud, 0 to 100: everything but the clicks of the menu, effects, music, radio messages, films\r\n"
    "master_volume=100\r\n"
    "sfx_volume=50\r\n"
    "music_volume=50\r\n"
    "voice_volume=50\r\n"
    "movie_volume=50\r\n";

bool exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// The whole file: UTF-16 LE with its mark on Windows, where the profile functions keep Unicode only in such a file
// (else they write the ANSI code page and turn other letters into question marks), UTF-8 elsewhere. Written beside it
// and moved over, so a failure leaves the old file.
bool write_whole(const std::wstring& path, const std::wstring& content) {
    const std::wstring beside = path + L".tmp";
    FILE* f = _wfopen(beside.c_str(), L"wb");
    if (!f) return false;
#ifdef _WIN32
    const std::wstring marked = L'\xFEFF' + content;
    bool ok = std::fwrite(marked.data(), sizeof(wchar_t), marked.size(), f) == marked.size();
    ok = std::fclose(f) == 0 && ok;
    ok = ok && MoveFileExW(beside.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
#else
    bool ok = std::fputs(utf8(content).c_str(), f) >= 0;
    ok = std::fclose(f) == 0 && ok;
    std::string from = utf8(beside), to = utf8(path);
    for (std::string* const name : {&from, &to}) std::replace(name->begin(), name->end(), '\\', '/');  // as _wfopen
    ok = ok && std::rename(from.c_str(), to.c_str()) == 0;
#endif
    if (!ok) DeleteFileW(beside.c_str());
    return ok;
}

// An older ini in the ANSI code page (or in UTF-8 with a mark) becomes a Unicode one with the same content.
bool make_unicode(const std::wstring& path) {
#ifdef _WIN32
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    std::string bytes;
    char buffer[4096];
    for (std::size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0;) bytes.append(buffer, n);
    const bool complete = !std::ferror(f);
    std::fclose(f);
    if (!complete) return false;
    if (bytes.compare(0, 2, "\xFF\xFE") == 0) return true;
    if (bytes.compare(0, 3, "\xEF\xBB\xBF") == 0) return write_whole(path, wide(bytes.substr(3)));
    std::wstring content(bytes.size(), L'\0');  // never more units than bytes
    const int size = static_cast<int>(bytes.size());
    content.resize(size ? MultiByteToWideChar(CP_ACP, 0, bytes.data(), size, &content[0], size) : 0);
    return write_whole(path, content);
#else
    (void)path;
    return true;
#endif
}

std::wstring text(const std::wstring& path, const wchar_t* key) {
    wchar_t out[1024] = {};
    GetPrivateProfileStringW(kSection, key, L"", out, 1024, path.c_str());
    return out;
}

}  // namespace

int menu_key_number(const std::string& name) {
    if (name.size() < 2 || (name[0] != 'F' && name[0] != 'f')) return 0;
    const long f = std::strtol(name.c_str() + 1, nullptr, 10);
    return f >= 1 && f <= 12 ? static_cast<int>(f) : 0;
}

void rename_old_words(const std::wstring& path) {
    if (_wcsicmp(text(path, L"window").c_str(), L"window") == 0) save_value(path, L"window", L"windowed");
}

Settings load_settings(const std::wstring& path) {
    Settings s;
    if (!exists(path)) {
        write_whole(path, kDefaults);
        return s;
    }
    make_unicode(path);  // before the launcher writes into it
    const auto number = [&](const wchar_t* key, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(kSection, key, fallback, path.c_str()));
    };
    const auto on = [&](const wchar_t* key, bool fallback) {
        const std::string word = utf8(text(path, key));
        return word.empty() ? fallback : reads_on(word);
    };
    const auto word = [&](const wchar_t* key, const wchar_t* value) {
        return _wcsicmp(text(path, key).c_str(), value) == 0;
    };
    s.data = text(path, L"data");
    s.skip_intro = on(L"skip_intro", s.skip_intro);
    s.integer_scale = on(L"integer_scale", s.integer_scale);
    s.width = number(L"width", 0);
    s.height = number(L"height", 0);
    s.fullscreen = word(L"window", L"borderless");
    s.blur_borders = !word(L"borders", L"black");
    s.original_controls = word(L"controls", L"original");
    for (std::size_t i = 0; i < kActionCount; ++i) {
        s.keys[i] = utf8(text(path, wide(kActionSettings[i].key).c_str()));
        s.pad_buttons[i] = utf8(text(path, wide(kActionSettings[i].pad).c_str()));
    }
    s.cheats = on(L"cheats", s.cheats);
    s.performance = re::perf::level_from(utf8(text(path, L"performance_display")));
    s.performance_corner = re::perf::corner_from(utf8(text(path, L"performance_corner")));
    for (const VolumeSetting& v : kVolumeSettings)
        if (const std::wstring percent = text(path, wide(v.key).c_str()); !percent.empty())
            s.*v.value = static_cast<int>(std::clamp(std::wcstol(percent.c_str(), nullptr, 10), 0L, 100L));
    if (const int f = menu_key_number(utf8(text(path, L"menu_key")))) s.menu_key = f;
    return s;
}

bool save_settings(const std::wstring& path, const Settings& s) {
    if (exists(path) ? !make_unicode(path) : !write_whole(path, kDefaults)) return false;
    bool ok = true;
    const auto put = [&](const wchar_t* key, const std::wstring& value) {
        ok = WritePrivateProfileStringW(kSection, key, value.c_str(), path.c_str()) && ok;
    };
    put(L"data", s.data);
    put(L"skip_intro", s.skip_intro ? L"1" : L"0");
    put(L"window", s.fullscreen ? L"borderless" : L"windowed");
    put(L"width", std::to_wstring(s.width));
    put(L"height", std::to_wstring(s.height));
    put(L"integer_scale", s.integer_scale ? L"1" : L"0");
    put(L"borders", s.blur_borders ? L"blur" : L"black");
    put(L"controls", s.original_controls ? L"original" : L"modern");
    for (std::size_t i = 0; i < kActionCount; ++i) {
        put(wide(kActionSettings[i].key).c_str(), wide(s.keys[i]));
        put(wide(kActionSettings[i].pad).c_str(), wide(s.pad_buttons[i]));
    }
    put(L"menu_key", L"F" + std::to_wstring(s.menu_key));
    put(L"cheats", s.cheats ? L"1" : L"0");
    put(L"performance_display", wide(re::perf::kLevelNames[static_cast<int>(s.performance)]));
    put(L"performance_corner", wide(re::perf::kCornerNames[static_cast<int>(s.performance_corner)]));
    for (const VolumeSetting& v : kVolumeSettings) put(wide(v.key).c_str(), std::to_wstring(s.*v.value));
    return ok;
}

bool save_value(const std::wstring& path, const std::wstring& key, const std::wstring& value) {
    if (exists(path) ? !make_unicode(path) : !write_whole(path, kDefaults)) return false;
    return WritePrivateProfileStringW(kSection, key.c_str(), value.c_str(), path.c_str()) != 0;
}

std::wstring data_folder(const std::wstring& path) {
    return text(path, L"data");
}

}  // namespace fcop

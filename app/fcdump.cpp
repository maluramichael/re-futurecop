// fcdump.exe <mission file> [<output folder>]
// Lists what a mission file holds; with a folder it also writes every resource and stream there, as
// <type>_<number>.bin, <stream>\<type>_<number>.bin and <stream>\music.raw.
// The output is game data: keep it in .local\, never in the repository.
// Exit codes: 0 ok, 1 file not understood, 2 wrong call or output failed.
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/os.h"
#include "data/mission_file.h"

namespace {

// Names come from the file: keep letters, digits, '.', '_' and '-', never a path.
std::wstring safe(const std::string& name) {
    std::wstring out;
    for (const char c : name) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
                        c == '-' || (c == '.' && !out.empty());
        out += ok ? static_cast<wchar_t>(c) : L'_';
    }
    return out.empty() ? L"_" : out;
}

bool write(const std::wstring& path, const std::vector<std::uint8_t>& bytes) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    const bool ok = bytes.empty() || std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    return std::fclose(f) == 0 && ok;
}

bool extract(const std::wstring& folder, const std::vector<fcop::Resource>& resources) {
    CreateDirectoryW(folder.c_str(), nullptr);
    std::set<std::wstring> used;
    for (const fcop::Resource& r : resources) {
        const std::wstring stem = folder + L"\\" + safe(r.type) + L"_" + std::to_wstring(r.number);
        std::wstring path = stem + L".bin";
        for (int i = 2; !used.insert(path).second; ++i) path = stem + L"_" + std::to_wstring(i) + L".bin";
        if (!write(path, r.data)) return false;
    }
    return true;
}

int run(const std::vector<std::wstring>& args) {
    if (args.empty() || args.size() > 2) {
        std::fprintf(stderr, "usage: fcdump <mission file> [<output folder>]\n");
        return 2;
    }
    const fcop::MissionFile file = fcop::load_mission(args[0]);
    if (!file.error.empty()) {
        std::fprintf(stderr, "%s\n", file.error.c_str());
        return 1;
    }
    for (const auto& [name, count] : file.chunks) std::printf("chunk %s %zu\n", name.c_str(), count);
    std::map<std::string, std::size_t> types;
    for (const fcop::Resource& r : file.resources) {
        std::printf("resource %s %u: %zu bytes\n", r.type.c_str(), r.number, r.data.size());
        ++types[r.type];
    }
    for (const fcop::Stream& s : file.streams) {
        std::printf("stream %ls:", safe(s.name).c_str());
        for (const fcop::Resource& r : s.resources)
            std::printf(" %s %u (%zu bytes)", r.type.c_str(), r.number, r.data.size());
        if (!s.samples.empty()) std::printf(" music %zu bytes", s.samples.size());
        std::printf("\n");
    }
    for (const auto& [type, count] : types) std::printf("type %s %zu\n", type.c_str(), count);

    if (args.size() == 2) {
        const std::wstring& out = args[1];
        if (!extract(out, file.resources)) return std::fprintf(stderr, "cannot write the resources\n"), 2;
        for (const fcop::Stream& s : file.streams) {
            const std::wstring folder = out + L"\\" + safe(s.name);
            if (!extract(folder, s.resources) || (!s.samples.empty() && !write(folder + L"\\music.raw", s.samples)))
                return std::fprintf(stderr, "cannot write a stream\n"), 2;
        }
    }
    return 0;
}

}  // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    return run({argv + 1, argv + argc});
}
#else
int main(int argc, char** argv) {
    std::vector<std::wstring> args;
    for (int i = 1; i < argc; ++i) args.push_back(fcop::wide(argv[i]));
    return run(args);
}
#endif

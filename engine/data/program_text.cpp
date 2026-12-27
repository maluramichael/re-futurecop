#include "data/program_text.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#include "core/os.h"
#include "data/chunks.h"

namespace fcop {
namespace {

// The table of the result screen, read from the program (FCopLAPD.exe of the PC CD).
constexpr std::uint32_t kResultTable = 0x487160;

}  // namespace

bool load_result_texts(const std::wstring& exe, ResultTexts& out) {
    FILE* f = _wfopen(exe.c_str(), L"rb");
    if (!f) return false;
    // The program has under 1 MB.
    std::vector<std::uint8_t> file(4u << 20);
    file.resize(std::fread(file.data(), 1, file.size(), f));
    std::fclose(f);

    const auto word = [&](std::size_t at) {
        return at < file.size() && file.size() - at >= 4 ? le32(file.data() + at) : 0u;
    };
    const std::size_t pe = word(0x3C);
    if (pe >= file.size() || file.size() - pe < 24 || std::memcmp(file.data() + pe, "PE\0\0", 4) != 0) return false;
    const std::uint32_t sections = le16(file.data() + pe + 6), optional = le16(file.data() + pe + 20);
    const std::uint32_t base = word(pe + 24 + 28);
    // Where an address of the running program lies in the file, past its end for one that is not in it.
    const auto offset = [&](std::uint32_t address) -> std::size_t {
        for (std::uint32_t i = 0; i < sections; ++i) {
            const std::size_t at = pe + 24 + optional + 40 * i;
            const std::uint32_t start = base + word(at + 12), size = word(at + 16);
            if (address >= start && address - start < size) return word(at + 20) + (address - start);
        }
        return file.size();
    };
    ResultTexts texts;
    for (std::size_t i = 0; i < texts.size(); ++i) {
        const std::size_t at = offset(word(offset(kResultTable + 4 * static_cast<std::uint32_t>(i))));
        if (at >= file.size()) return false;
        const auto end = std::find(file.begin() + at, file.end(), 0);
        if (end == file.end() || end - (file.begin() + at) > 100) return false;
        texts[i].assign(file.begin() + at, end);
    }
    out = texts;
    return true;
}

}  // namespace fcop

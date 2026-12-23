#include "flow/save.h"

#include <cstdio>
#include <cstring>
#include <vector>

#include "core/os.h"

namespace fcop {
namespace {

constexpr char kHeader[] = "re-futurecop save 1";

// Every saved value with its largest allowed one (the smallest is always 0 except for players).
struct Field {
    int* value;
    int max;
};

std::vector<Field> fields(Choice& c, int& crime_war, int (&secret)[3]) {
    std::vector<Field> all = {{&crime_war, 1}, {&c.players, 2}, {&c.mission, 7}, {&c.arena, 5}, {&c.progress, 8}};
    for (int p = 0; p < 2; ++p) {
        all.push_back({&c.difficulty[p], 2});
        for (int& w : c.weapon[p]) all.push_back({&w, 4});
    }
    for (int& level : c.beaten) all.push_back({&level, 10});
    for (int& level : c.opponent) all.push_back({&level, 9});
    // Added later: a save that ends before them has found no secret weapon.
    for (int& found : secret) all.push_back({&found, 1});
    return all;
}

}  // namespace

bool save_game(const std::wstring& path, const Choice& choice) {
    Choice c = choice;
    int crime_war = c.crime_war;
    int secret[3] = {c.secret[0], c.secret[1], c.secret[2]};
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    bool ok = std::fprintf(f, "%s\n", kHeader) > 0;
    for (const Field& field : fields(c, crime_war, secret)) ok = std::fprintf(f, "%d\n", *field.value) > 0 && ok;
    return std::fclose(f) == 0 && ok;
}

bool load_game(const std::wstring& path, Choice& choice) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    char header[sizeof(kHeader) + 2] = {};
    bool ok =
        std::fgets(header, sizeof(header), f) != nullptr && std::strncmp(header, kHeader, sizeof(kHeader) - 1) == 0;
    Choice c;
    int crime_war = 1;
    int secret[3] = {};
    for (const Field& field : fields(c, crime_war, secret)) {
        const int read = ok ? std::fscanf(f, "%d", field.value) : 0;
        const bool later = field.value >= secret && field.value < secret + 3;
        if (read == EOF && later) break;
        ok = ok && read == 1 && *field.value >= 0 && *field.value <= field.max;
    }
    std::fclose(f);
    // What belongs together: a mission that is not reached and an opponent above the beaten one cannot be picked.
    ok = ok && c.players >= 1 && c.mission <= c.progress;
    for (int i = 0; ok && i < 6; ++i) ok = c.opponent[i] <= c.beaten[i];
    for (int i = 0; ok && i < 3; ++i) ok = secret[i] || (c.weapon[0][i] < 4 && c.weapon[1][i] < 4);
    if (!ok) return false;
    c.crime_war = crime_war != 0;
    for (int i = 0; i < 3; ++i) c.secret[i] = secret[i] != 0;
    choice = c;
    return true;
}

}  // namespace fcop

#pragma once
// The ways the path search found while a route was played, so that a later run can take them instead of searching
// again: the search is over 90 % of the time of a mission. A way is taken only where the walker stands exactly where it
// stood then and wants to the same place, each one once and in their order; anything else is searched as always.
#include <cstdio>
#include <deque>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "core/os.h"
#include "sim/autopilot.h"

namespace fcop::test {

class WayBook {
public:
    bool taking = false;  // else every way is searched, and only noted
    int taken = 0;

    // A file that is not there or is cut off leaves ways to search.
    void load(const std::wstring& path) {
        FILE* file = _wfopen(path.c_str(), L"rb");
        if (!file) return;
        std::string text;
        char part[4096];
        for (size_t n; (n = std::fread(part, 1, sizeof(part), file)) > 0;) text.append(part, n);
        std::fclose(file);
        std::istringstream in(text);
        for (std::string key, line; std::getline(in, key) && std::getline(in, line);) {
            std::istringstream moves(line);
            std::vector<Move> way;
            for (Move m; moves >> m.kind >> m.heading >> m.end.x >> m.end.y >> m.end.z;) way.push_back(m);
            known_[key].push_back(std::move(way));
        }
    }

    // The ways of this run, then those of the book it did not come to.
    bool save(const std::wstring& path) const {
        std::string text;
        const auto add = [&](const std::string& key, const std::vector<Move>& way) {
            text += key + '\n';
            char move[96];
            for (const Move& m : way) {
                std::snprintf(move, sizeof(move), "%d %d %.9g %.9g %.9g ", m.kind, m.heading, m.end.x, m.end.y,
                              m.end.z);
                text += move;
            }
            text += '\n';
        };
        for (const auto& [key, way] : ran_) add(key, way);
        for (const auto& [key, ways] : known_)
            for (const std::vector<Move>& way : ways) add(key, way);
        FILE* file = _wfopen(path.c_str(), L"wb");
        if (!file) return false;
        const bool whole = std::fwrite(text.data(), 1, text.size(), file) == text.size();
        return std::fclose(file) == 0 && whole;
    }

    std::vector<Move> way(const World& world, const Player& from, float x, float z, float reach) {
        char key[160];
        std::snprintf(key, sizeof(key), "%.9g %.9g %.9g %d %.9g %.9g %.9g", from.x, from.y, from.z, from.heading, x, z,
                      reach);
        std::vector<Move> found;
        const auto old = known_.find(key);
        const bool noted = old != known_.end() && !old->second.empty();
        if (noted && taking) {
            found = std::move(old->second.front());
            ++taken;
        } else {
            found = find_way(world, from, x, z, reach);
        }
        if (noted) old->second.pop_front();
        ran_.emplace_back(key, found);
        return found;
    }

private:
    std::map<std::string, std::deque<std::vector<Move>>> known_;
    std::vector<std::pair<std::string, std::vector<Move>>> ran_;
};

}  // namespace fcop::test

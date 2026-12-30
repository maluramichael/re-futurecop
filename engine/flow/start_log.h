#pragma once
#include <functional>
#include <string>
#include <vector>

#include "data/game_data.h"

namespace fcop {

// The first lines of futurecop.log. edition: see edition_of.
std::vector<std::string> log_head(const std::string& version, const std::string& system, const std::string& edition);

// Which release the data below root is, by the original program beside them. Only the English US CD has been tried.
std::string edition_of(const std::wstring& root);

// The first step of a start: find_game_data with the head of the log, the files left out and, when the data cannot
// be used, the message as the last lines.
GameData start_game_data(const std::wstring& dir, const std::string& version,
                         const std::function<void(const std::string&)>& say);

}  // namespace fcop

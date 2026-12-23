#pragma once
#include <array>
#include <string>

// Words the engine reads from the original program while it runs, none are written down here.
namespace fcop {

// The strings of the result screen of Precinct Assault in the order of the program's table: winner, loser, the
// level (its last two characters are the number), the labels, and the three lines that name the keys. Bytes 10 to
// 31 switch the colour.
using ResultTexts = std::array<std::string, 25>;
// false when the file is not the program the addresses belong to.
bool load_result_texts(const std::wstring& exe, ResultTexts& out);

}  // namespace fcop

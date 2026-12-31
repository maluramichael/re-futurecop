#pragma once
#include <optional>
#include <string>
#include <string_view>

#include "platform/bindings.h"

// controls.txt, where the original keeps the keys and buttons both players chose. It is only read, never written.
namespace fcop {

// What the file gives player 1 in place of the original layout. Throws std::runtime_error for a text the original does
// not take either: it wants 14 good lines for each of the two players, else it drops the whole file.
Bindings parse_controls(std::string_view text);

// Nothing when there is no such file. A broken one throws, naming the file.
std::optional<Bindings> load_controls(const std::wstring& path);

}  // namespace fcop

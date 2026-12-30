#pragma once
#include <string>

#include "core/os.h"
#include "re/background.h"
#include "re/log.h"

namespace fcop {

// Test runs and headless shots: window off all screens, no focus, no message boxes, no sound.
inline bool background_mode() {
    return re::background_mode("FUTURECOP_BACKGROUND");
}

// The log for bug reports beside the program, new with every start; unseen runs write none. A folder that cannot be
// written just leaves it out.
inline void open_log(const std::wstring& folder, bool background) {
    if (!background) re::log_open(utf8(full_path(folder + L"\\futurecop.log")));
}

}  // namespace fcop

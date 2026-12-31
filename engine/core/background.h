#pragma once
#include <string>

#include "core/os.h"
#include "re/background.h"
#include "re/log.h"
#include "re/user_dir.h"

namespace fcop {

// Test runs and headless shots: window off all screens, no focus, no message boxes, no sound.
inline bool background_mode() {
    return re::background_mode("FUTURECOP_BACKGROUND");
}

// The log for bug reports, new with every start; unseen runs write none. anvil chooses the program or user folder.
inline void open_log(const std::string& app_id, const std::wstring& folder, bool background) {
    if (!background) re::log_open(re::data_dir(app_id, utf8(full_path(folder))) + "/futurecop.log");
}

}  // namespace fcop

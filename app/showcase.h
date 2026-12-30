#pragma once
#include <string>
#include <vector>

#include "data/game_data.h"

// -showcase-record: the autopilot run as a video, 1920x1080 drawn by the engine, unseen and without a sound device.
struct Showcase {
    std::wstring video;               // the .mp4, its notes go beside it as .txt
    std::wstring level;               // only this map; empty: every stage (app/stages.h)
    std::vector<std::string> script;  // instead of the route of that map
    double speed = 1;
    bool music = true;
};

// 0 when every route came to its end; 1 when a map cannot be read, 2 for anything else. The video is finished in the
// latter case too, as far as the run got.
int run_showcase(const Showcase& options, const fcop::GameData& game, void (*say)(const std::string&));

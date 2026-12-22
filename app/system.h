#pragma once
// What the game asks the system outside its window: message boxes, the settings dialog, the start of the program.
// system_win32.cpp and system_sdl.cpp, which also hold the entry point.
#include <string>
#include <vector>

#include "core/os.h"
#include "core/settings.h"
#include "platform/window.h"

// main.cpp: the game with the arguments behind the program's name. Returns the exit code.
int run_program(const std::vector<std::wstring>& args);

// Modal; without a window when owner is nullptr.
void show_message(const fcop::Window* owner, const std::wstring& text, bool error);
bool ask(const fcop::Window& owner, const std::wstring& question);
// The Preferences button. false: nothing to save.
bool edit_settings(const fcop::Window& owner, fcop::Settings& settings, const std::wstring& ini);
// The largest client area of a window with a frame, in real pixels.
SIZE largest_window();
void set_dpi_aware();
// What films need, around everything that plays them.
bool start_media();
void stop_media();

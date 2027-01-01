#pragma once
// The autopilot run through the campaign: each map with its route (tests/playthrough), the weapons it takes, as the
// menu counts them, and the difficulty. The tests and the video (app/showcase.cpp) play the same.

namespace fcop {

struct Stage {
    int mission = 0;  // of the campaign; mission 7 has two maps
    const wchar_t* map = nullptr;
    const char* name = nullptr;
    const char* route = nullptr;
    int weapons[3] = {};
    int difficulty = 1;  // 0 hard, 1 normal, 2 easy
};

constexpr Stage kStages[] = {
    {1, L"M2C", "Griffith Park", "01_griffith_park.route", {0, 0, 0}},
    {2, L"M3A", "Zuma Beach", "02_zuma_beach.route", {0, 0, 0}},
    // With the Fusion Torpedo as the heavy weapon.
    {3, L"M3B", "La Brea Tar Pits", "03_la_brea_tar_pits.route", {0, 3, 0}},
    // With the Hypervelocity Rockets and the Plasma Flare.
    {4, L"OV", "Venice Beach", "04_venice_beach.route", {0, 2, 2}},
    // With the Gatling Laser, on easy: on normal the three gunships at the end take more than a full armour.
    {5, L"M1A1", "Hell's Gate Prison", "05_hells_gate_prison.route", {2, 0, 0}, 2},
    {6, L"Un", "Studio City", "06_studio_city.route", {0, 0, 0}},
    {7, L"LAX1", "LAX Spaceport, part 1", "07_lax_spaceport_1.route", {0, 0, 0}},
    {7, L"LAX2", "LAX Spaceport, part 2", "07_lax_spaceport_2.route", {0, 0, 0}},
    {8, L"M4A1", "Long Beach", "08_long_beach.route", {0, 0, 0}},
};
constexpr int kStageCount = static_cast<int>(sizeof(kStages) / sizeof(kStages[0]));

}  // namespace fcop

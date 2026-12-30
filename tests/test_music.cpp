// The music of a mission: from the MSIC blocks of its file (data/music.h) to what sounds (app/mission_music.h).
#include "data/music.h"

#include <cstdint>
#include <string>
#include <vector>

#include "loudest.h"
#include "mission.h"
#include "re/test.h"
#include "support.h"

using fcop::test::loudest;
using re::test::check;

namespace {

constexpr int kSecond = 300;  // ticks

int level_of_block(int block) {
    return (block + 1) * 4 * 256;
}

// Speech, then `blocks` blocks of music, each at a level of its own.
fcop::MissionFile made_mission(int blocks) {
    fcop::MissionFile mission;
    mission.streams.resize(2);
    for (int b = 0; b < blocks; ++b)
        mission.streams[1].samples.insert(mission.streams[1].samples.end(), std::size_t{fcop::kMusicBlock} * 2,
                                          static_cast<std::uint8_t>(128 + (b + 1) * 4));
    return mission;
}

}  // namespace

RE_TEST(mission_music_becomes_a_looping_wave) {
    constexpr int kBlocks = 12;
    std::vector<std::uint8_t> wav;
    check(!fcop::music_wav(made_mission(0), wav), "a mission without music has none");
    check(fcop::music_wav(made_mission(kBlocks), wav), "the music is found behind the speech");
    fcop::Wave wave;
    check(fcop::parse_wave(wav, wave), "it is a wave");
    check(wave.format.nChannels == 2 && wave.format.nSamplesPerSec == 14260 && wave.format.wBitsPerSample == 8 &&
              wave.format.nBlockAlign == 2 && wave.format.nAvgBytesPerSec == 28520,
          "8 bit stereo at the rate of the program");
    check(wave.size == kBlocks * fcop::kMusicBlock * 2, "every block of it");

    fcop::test::Listening ear(fcop::kMusicRate);  // a frame of music is one of the mixer
    MissionMusic music(wav);
    check(loudest(ear.mixer, 10) == 0, "silent before the first step");
    check(music.step(8) && !music.step(8), "starts once");
    check(loudest(ear.mixer, 10) == level_of_block(0), "with the first block");
    loudest(ear.mixer, (kBlocks - 1) * fcop::kMusicBlock);
    check(loudest(ear.mixer, 10) == level_of_block(kBlocks - 1), "to the last one");
    loudest(ear.mixer, fcop::kMusicBlock);
    check(loudest(ear.mixer, 10) == level_of_block(0), "and from the first again");

    music.rewind();
    music.step(kSecond);  // the second block sounds
    music.pause();
    check(loudest(ear.mixer, 10) == 0, "silent in a pause");
    music.pause();  // a menu over the map changes nothing
    check(music.step(8) && music.block() == 1 + 9, "goes on behind what the original had in its buffer");
    check(loudest(ear.mixer, 10) == level_of_block(10), "and that is what sounds");
    music.step(2 * kSecond);  // two blocks on, the last one is over
    music.pause();
    music.step(8);
    check(music.block() == (10 + 2 + 9) % kBlocks && loudest(ear.mixer, 10) == level_of_block(9), "around the end too");
    music.rewind();
    music.step(8);
    check(loudest(ear.mixer, 10) == level_of_block(0), "a mission that begins again begins its music again");

    MissionMusic none({});
    none.rewind();
    none.pause();
    check(!none.step(8), "without music nothing starts");
}

RE_TEST_DATA(every_mission_file_has_music) {
    const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
    for (const wchar_t* name : {L"ConFt", L"HK", L"JOKE", L"LAX1", L"LAX2", L"M1A1", L"M2C", L"M3A", L"M3B", L"M4A1",
                                L"Mp", L"OV", L"OVMP", L"Slim", L"Un"}) {
        const fcop::MissionFile mission = fcop::load_mission(missions + name);
        const std::string where = fcop::utf8(name);
        int streams = 0;
        for (const fcop::Stream& s : mission.streams) streams += !s.samples.empty();
        check(streams == 1, "one stream of music: " + where);
        std::vector<std::uint8_t> wav;
        fcop::Wave wave;
        if (!fcop::music_wav(mission, wav) || !fcop::parse_wave(wav, wave)) {
            check(false, "music: " + where);
            continue;
        }
        check(wave.size % (fcop::kMusicBlock * 2) == 0, "whole blocks, so it repeats without a gap: " + where);
        fcop::test::Listening ear(fcop::kMusicRate);
        MissionMusic music(wav);
        music.step(8);
        check(loudest(ear.mixer, wave.size / 2) > 4096, "it can be heard: " + where);
    }
}

// The speaker of the radio is a new one after every restart.
RE_TEST_DATA(mission_takes_the_volumes_and_keeps_them) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    Level level;
    if (!load_level(game, L"M2C", level).empty() || level.speech.empty()) return check(false, "mission 1 loads");
    const std::string message = level.speech.front().name;
    fcop::test::Listening ear(48000);
    Mission mission(window, std::move(level), false, [](const std::string&) {});
    const auto heard = [&] {
        check(mission.radio(message), "the message is there: " + message);
        mission.hold(fcop::kGun, 8);
        return loudest(ear.mixer, 48000);
    };
    check(heard() > 0, "music, radio and gun");
    mission.set_volumes({0, 0, 0, 0});
    check(heard() == 0, "none of them");
    mission.die();
    const int before = mission.ticks();
    mission.hold(0, 1000);
    check(mission.ticks() < before + 1000 * fcop::kStepTicks, "it began again: " + mission.where());
    check(heard() == 0, "nor after the restart");
    mission.set_volumes({0, 0, 1, 0});
    check(heard() > 0, "the radio alone");
}

RE_TEST_DATA(mission_music_sounds_and_can_be_left_out) {
    _putenv_s("FUTURECOP_BACKGROUND", "1");
    fcop::GameData game;
    game.root = fcop::test::full_path(fcop::test::wide(game_dir)) + L"\\FCopLAPD";
    const fcop::Image black{640, 480, std::vector<std::uint32_t>(640u * 480u, 0)};
    fcop::Window window(L"test", 640, 480, black);
    for (const bool with : {true, false}) {
        Level level;
        if (!load_level(game, L"M2C", level).empty()) return check(false, "mission 1 loads");
        level.effects.waves.clear();  // nothing else sounds
        level.speech.clear();
        if (!with) level.music.clear();  // what -showcase-nomusic does
        fcop::test::Listening ear(48000);
        Mission mission(window, std::move(level), false, [](const std::string&) {});
        mission.hold(0, 1);
        const auto heard = [&] { return loudest(ear.mixer, 5 * 48000) > 0; };
        check(heard() == with, with ? "the music is heard" : "silent without it");
        mission.hold(fcop::kMapKey, 1);
        check(!heard(), "silent while the map is open");
        mission.hold(0, 1);
        mission.hold(fcop::kMapKey, 1);
        mission.hold(0, 1);
        check(heard() == with, "and on again behind it");
        mission.pause();
        check(!heard(), "silent under a menu");
    }
}

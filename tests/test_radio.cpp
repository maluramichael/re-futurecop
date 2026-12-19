#include <cstdint>
#include <string>
#include <vector>

#include "data/mission_file.h"
#include "data/speech.h"
#include "platform/sound.h"
#include "re/test.h"
#include "sim/radio.h"
#include "support.h"

using re::test::check;

namespace {

fcop::Resource resource(const char* type, std::vector<std::uint8_t> data) {
    fcop::Resource r;
    r.type = type;
    r.data = std::move(data);
    return r;
}

fcop::SpeechClip clip(const char* name, int voice_ticks, int frames) {
    fcop::SpeechClip c;
    c.name = name;
    c.voice_ticks = voice_ticks;
    c.frames = frames;
    return c;
}

}  // namespace

// One picture whose stored bytes are all different between the four rows that share a line.
RE_TEST(radio_picture_rows_lie_four_to_a_line) {
    fcop::Resource canm = resource("canm", std::vector<std::uint8_t>(4 + 512 + 3072));
    std::vector<std::uint8_t>& bytes = canm.data;
    bytes[0] = 1;
    // Colour i: its index in the low bits (blue) and in the green ones.
    for (int i = 0; i < 256; ++i) bytes[4 + 2 * i] = static_cast<std::uint8_t>((i & 31) | ((i >> 5) << 5));
    for (int stored = 0; stored < 48; ++stored)
        for (int x = 0; x < 64; ++x) bytes[516 + stored * 64 + x] = static_cast<std::uint8_t>(stored + 1);
    std::vector<std::uint32_t> out;
    const int pictures = fcop::decode_canm(canm, out);
    check(pictures == 1 && out.size() == 3072, "one picture");
    if (out.size() != 3072) return;
    bool rows = true;
    for (int y = 0; y < 48; ++y) {
        const int stored = y % 12 * 4 + y / 12, index = stored + 1;
        const std::uint32_t blue = static_cast<std::uint32_t>((index & 31) * 8 + (index & 31) / 4);
        rows = rows && (out[y * 64 + 1] & 0xFF) == blue;
    }
    check(rows, "row y is stored row 4 * (y % 12) + y / 12");
    bytes.push_back(0);
    const int longer = fcop::decode_canm(canm, out);
    check(longer == 0, "a byte too many");
    bytes.pop_back();
    bytes[0] = 2;
    const int counted = fcop::decode_canm(canm, out);
    check(counted == 0, "count and size disagree");
}

RE_TEST(radio_voice_is_8_bit_mono_wave) {
    std::vector<std::uint8_t> wav;
    check(fcop::decode_snds(resource("snds", {3, 0, 0, 0, 128, 200, 60}), wav), "decodes");
    fcop::Wave wave;
    check(fcop::parse_wave(wav, wave), "a PCM WAV");
    check(wave.size == 3 && wave.format.nChannels == 1 && wave.format.wBitsPerSample == 8 &&
              wave.format.nSamplesPerSec == 22050 && wave.samples[1] == 200,
          "format and samples");
    check(!fcop::decode_snds(resource("snds", {4, 0, 0, 0, 128, 200, 60}), wav), "count and size disagree");
}

RE_TEST(radio_messages_play_one_after_another) {
    const std::vector<fcop::SpeechClip> clips = {clip("short", 45, 3), clip("long", 200, 3), clip("voice", 60, 0)};
    fcop::Radio radio(clips);
    check(!radio.play("none"), "unknown name");
    check(radio.play("short") && radio.play("long") && radio.play("voice"), "three asked for");
    check(radio.step(0) == &clips[0] && radio.frame() == 0, "the first begins at once");
    check(!radio.step(59) && radio.frame() == 1, "a picture every 30 ticks");
    check(!radio.step(30) && radio.frame() == 2, "the picture runs on after its voice");
    check(radio.step(1) == &clips[1], "then the next one");
    check(!radio.step(90) && radio.current() == &clips[1] && radio.frame() == -1, "a longer voice has no picture left");
    check(radio.step(110) == &clips[2] && radio.frame() == -1, "a voice without picture");
    check(!radio.step(60) && !radio.current(), "silence");
    int taken = 0;
    for (int i = 0; i < 12; ++i) taken += radio.play("short");
    check(taken == 8, "the queue holds eight");
}

// Every speech stream of the CD: voice and picture without bytes left over (a wrong size is not decoded at all).
RE_TEST_DATA(radio_of_every_mission_file) {
    const std::wstring missions = fcop::test::wide(game_dir) + L"\\FCopLAPD\\missions\\";
    std::size_t voices = 0, pictures = 0;
    for (const char* name : {"ConFt", "GlblData", "HK", "JOKE", "LAX1", "LAX2", "M1A1", "M2C", "M3A", "M3B", "M4A1",
                             "Mp", "OV", "OVMP", "Slim", "Un"}) {
        const fcop::MissionFile file = fcop::load_mission(missions + fcop::test::wide(name));
        check(file.error.empty(), std::string(name) + " reads");
        std::size_t wanted_voices = 0, wanted_pictures = 0;
        for (const fcop::Stream& s : file.streams)
            for (const fcop::Resource& r : s.resources) {
                wanted_voices += r.type == "snds";
                wanted_pictures += r.type == "canm";
            }
        std::size_t got_pictures = 0;
        const std::vector<fcop::SpeechClip> clips = fcop::load_speech(file);
        for (const fcop::SpeechClip& c : clips) {
            got_pictures += c.frames > 0;
            check(c.picture.size() == static_cast<std::size_t>(c.frames) * 64 * 48, "whole pictures");
        }
        check(clips.size() == wanted_voices && got_pictures == wanted_pictures,
              std::string(name) + ": every snds and canm decodes");
        voices += clips.size();
        pictures += got_pictures;
        if (std::string(name) == "M2C")
            check(clips.size() > 3 && clips[3].name == "1_01_04" && clips[3].frames == 30,
                  "the message the original asks for as mission 1 begins");
    }
    check(voices == 1098 && pictures == 83,
          "voices " + std::to_string(voices) + " pictures " + std::to_string(pictures));
}

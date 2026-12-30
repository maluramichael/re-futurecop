// The video of the autopilot run (app/showcase.cpp): the software mixer, the routes in the exe and a short recording.
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "loudest.h"
#include "platform/mixer.h"
#include "platform/volume.h"
#include "re/test.h"
#include "stages.h"
#include "support.h"

using fcop::test::loudest;
using re::test::check;

namespace {

// A PCM WAV, 8 bit mono at 24000 Hz, every sample at `level`.
std::vector<std::uint8_t> wave_of(std::size_t samples, std::uint8_t level) {
    std::vector<std::uint8_t> out = {'R',  'I',  'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V',  'E',  'f', 'm',
                                     't',  ' ',  16,  0,   0, 0, 1, 0, 1,   0,   0xC0, 0x5D, 0,   0,
                                     0xC0, 0x5D, 0,   0,   1, 0, 8, 0, 'd', 'a', 't',  'a'};
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(samples >> (8 * i)));
    out.insert(out.end(), samples, level);
    return out;
}

}  // namespace

RE_TEST(showcase_mixes_effects_without_a_device) {
    const std::vector<std::uint8_t> bytes = wave_of(1200, 192);  // 50 ms at a quarter of full scale
    fcop::Wave wave;
    check(fcop::parse_wave(bytes, wave), "the wave is read");
    fcop::Mixer mixer(48000, 0.5);
    const int owner = 0;
    check(loudest(mixer, 100) == 0, "silent without a sound");
    mixer.play(&owner, wave, 1, 1);
    mixer.play(&owner, wave, 1, 1);  // one of its key at most
    check(loudest(mixer, 100) == 8192, "one voice at half volume");
    loudest(mixer, 2400);
    check(loudest(mixer, 100) == 0, "it has ended");
    mixer.play(&owner, wave, 2, 8, 7);
    loudest(mixer, 9600);
    check(loudest(mixer, 100) == 8192, "a loop goes on");
    mixer.stop(&owner, 7);
    check(loudest(mixer, 100) == 0, "until it is stopped");
}

RE_TEST(showcase_voices_play_into_a_recording) {
    const std::vector<std::uint8_t> bytes = wave_of(1200, 192);
    fcop::Mixer mixer(48000);
    fcop::Mixer::recording = &mixer;
    {
        fcop::Voices voices(true);  // as in background mode
        voices.play(bytes, 1, 1);
        check(loudest(mixer, 100) == 16384, "heard although the voices are silent");
    }
    check(loudest(mixer, 100) == 0, "voices that are gone take their sounds along");
    fcop::Mixer::recording = nullptr;
}

RE_TEST(voices_of_two_owners_sound_together) {
    const std::vector<std::uint8_t> loud = wave_of(1200, 192), quiet = wave_of(2400, 144);  // 50 ms, 100 ms
    fcop::Mixer mixer(48000);
    fcop::Mixer::recording = &mixer;
    {
        fcop::Voices effects(true), speaker(true);
        effects.play(loud, 1, 1);
        speaker.play(quiet, 1, 1);  // the same key, which counts per owner
        check(loudest(mixer, 100) == 16384 + 4096, "both at once");
        loudest(mixer, 2400);
        check(loudest(mixer, 100) == 4096, "the longer one goes on alone");
    }
    fcop::Mixer::recording = nullptr;
}

RE_TEST(volume_scales_the_sounds) {
    const auto near_to = [](float value, float wanted) { return std::abs(value - wanted) < 0.001F; };
    check(fcop::volume_factor(100) == 1 && fcop::volume_factor(0) == 0, "full as in the file, zero silent");
    check(near_to(fcop::volume_factor(50), 0.3802F), "the level 63 of a new installation: -8.4 dB");
    check(fcop::hundredth_decibels(1) == 0 && fcop::hundredth_decibels(fcop::volume_factor(50)) == -840 &&
              fcop::hundredth_decibels(0) == -10000,
          "the same for a film");
    fcop::Settings settings;
    fcop::Volumes all = fcop::volumes_of(settings);
    check(near_to(all.effects, 0.3802F) && all.music == all.effects && all.films == all.effects &&
              near_to(all.voice, 0.6074F),
          "the radio is louder than the rest: " + std::to_string(all.voice));
    settings.master_volume = 50;
    check(near_to(fcop::volumes_of(settings).effects, 0.1901F), "half of everything");
    settings.master_volume = 0;
    all = fcop::volumes_of(settings);
    check(all.effects + all.music + all.voice + all.films == 0, "nothing at all");

    const std::vector<std::uint8_t> bytes = wave_of(2400, 192), quiet = wave_of(2400, 144);  // 100 ms
    fcop::test::Listening ear(48000);
    fcop::Voices effects(true), speaker(true);
    effects.set_volume(0.5F);
    effects.play(bytes, 1, 1);
    check(loudest(ear.mixer, 100) == 8192, "half, set before the sound");
    effects.set_volume(1);
    check(loudest(ear.mixer, 100) == 16384, "full, while it plays");
    effects.set_volume(0);
    effects.loop(3, bytes);
    check(loudest(ear.mixer, 100) == 0, "zero, for a loop too");
    speaker.play(quiet, 1, 1);
    check(loudest(ear.mixer, 100) == 4096, "others stay as they are");
    speaker.set_volume(0.5F);
    speaker.say(bytes);
    loudest(ear.mixer, 4800);
    check(loudest(ear.mixer, 100) == 8192, "a spoken line that had to wait");
}

// A run played faster than its sound: no spoken line is lost, and the steps of one picture do not pile up an effect.
RE_TEST(showcase_says_every_line_and_starts_an_effect_once_a_picture) {
    const std::vector<std::uint8_t> bytes = wave_of(1200, 192);  // 50 ms
    fcop::Mixer mixer(48000);
    fcop::Mixer::recording = &mixer;
    {
        fcop::Voices speaker(true);
        speaker.say(bytes);
        speaker.say(bytes);
        check(loudest(mixer, 2400) == 16384, "the first line, alone");
        check(mixer.talking(), "the second waits");
        check(loudest(mixer, 2400) == 16384, "and is said after it");
        check(loudest(mixer, 100) == 0 && !mixer.talking(), "both have ended");

        fcop::Voices effects(true);
        effects.play(bytes, 1, 8);
        effects.play(bytes, 1, 8);
        check(loudest(mixer, 100) == 16384, "once in a picture");
        effects.play(bytes, 1, 8);
        check(loudest(mixer, 100) == 32767, "and again in the next");
    }
    fcop::Mixer::recording = nullptr;
}

// The exe takes the routes in the order of app/stages.h (app/CMakeLists.txt numbers them).
RE_TEST(showcase_embeds_the_routes_in_the_order_of_the_stages) {
    std::ifstream in(FUTURECOP_ROUTES "/../../app/CMakeLists.txt", std::ios::binary);
    const std::string cmake((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::size_t at = 0;
    for (const fcop::Stage& stage : fcop::kStages) {
        const std::string name = stage.route;
        at = cmake.find(name.substr(0, name.rfind('.')), at);
        check(at != std::string::npos, "embedded in its place: " + name);
        if (at == std::string::npos) return;
    }
}

#ifdef _WIN32
// A short recording and the same lines without one. Needs ffmpeg in PATH, as the recording itself does.
RE_TEST_DATA(showcase_records_the_run_and_changes_nothing_of_it) {
    const std::wstring folder = fcop::test::exe_folder();
    const std::wstring game = folder + L"\\futurecop.exe";
    const std::wstring script = folder + L"\\test-showcase.route", video = folder + L"\\test-showcase.mp4";
    std::string text;
    if (fcop::test::run_program(L"ffmpeg.exe", L"-version", text) != 0) {
        std::printf("     no ffmpeg: the recording is not tested\n");
        return;
    }
    {
        std::ofstream out(script.c_str(), std::ios::binary);
        out << "# a step and a burst\nhold forward 30\nhold gun 40\nwhere\n";
    }
    const std::wstring common = L"-data \"" + fcop::test::full_path(fcop::test::wide(game_dir)) +
                                L"\" -level M2C -play -script \"" + script + L"\"";
    check(fcop::test::run_program(game, common, text) == 0, "plain run: " + text);
    const std::size_t from = text.find("\nat ") + 1;
    const std::string where = text.substr(from, text.find_first_of("\r\n", from) - from);
    check(from != 0 && !where.empty(), "the plain run says where it ended: " + text);

    const int code =
        fcop::test::run_program(game, common + L" -showcase-record \"" + video + L"\" -showcase-nomusic", text);
    check(code == 0, "recording: " + text);
    check(text.find("showcase end: Griffith Park " + where) != std::string::npos,
          "the recorded run ends like the plain one: " + where + "\n" + text);
    check(text.find("background music: left out") != std::string::npos && text.find("music from block") == text.npos,
          "without music: " + text);

    check(fcop::test::run_program(L"ffprobe.exe",
                                  L"-v error -show_entries stream=width,height,r_frame_rate,color_space,"
                                  L"color_primaries,color_transfer -of default=nw=1 \"" +
                                      video + L"\"",
                                  text) == 0,
          "ffprobe");
    for (const char* fact : {"width=1920", "height=1080", "r_frame_rate=30/1", "color_space=bt709",
                             "color_primaries=bt709", "color_transfer=bt709"})
        check(text.find(fact) != std::string::npos, std::string(fact) + " in: " + text);
    fcop::test::run_program(L"ffmpeg.exe",
                            L"-hide_banner -nostats -i \"" + video + L"\" -vn -af volumedetect -f null -", text);
    const std::size_t peak = text.find("max_volume: ");
    check(peak != std::string::npos && std::atof(text.c_str() + peak + 12) > -30, "the effects are heard: " + text);

    check(fcop::test::run_program(game, common + L" -showcase-record \"" + video + L"\" -showcase-speed 0", text) == 2,
          "no speed below 1");
    for (const wchar_t* name : {L"\\test-showcase.route", L"\\test-showcase.mp4", L"\\test-showcase.txt"})
        DeleteFileW((folder + name).c_str());
}
#endif

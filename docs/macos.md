# Native macOS build

The engine, the game and the tests build natively on macOS (Apple Silicon) with clang, SDL2 and OpenGL, without Wine. It is a build for working on the engine. What players get is still the Windows build, and only `tools/build.py` and `tools/check.py` on Windows say whether that one is right (Windows XP, format, lint, AddressSanitizer, leaks).

## Build, test, run

```
brew install cmake sdl2 ffmpeg
sh tools/build-mac.sh                     # engine and launcher, into .local/bin-mac
sh tools/build-mac.sh -t                  # and run all tests
sh tools/build-mac.sh -t autopilot        # only tests with that in their name
.local/bin-mac/futurecop -data <game folder>
.local/bin-mac/re-futurecop-launcher     # settings and Play, as on Linux (linux.md)
```

- **Game data:** the folder with `FCopLAPD/` and `Video/`. The tests look for `FUTURECOP_GAME_DIR`, then `.local/game` of the work tree and of the main one, then `~/Games/futurecop`. Without it the cases that need it are skipped, and the output says so.
- **anvil** comes from GitHub at the tag in `CMakeLists.txt`; `ANVIL_DIR=<checkout>` takes a local one. `FUTURECOP_JOBS` is the number of compilers at once (4).
- **Unattended runs** need `FUTURECOP_BACKGROUND=1`, as on Windows: the window stays hidden, there is no Dock icon, no focus and no sound. The tests set it themselves.

The autopilot through the first mission:

```
FUTURECOP_BACKGROUND=1 .local/bin-mac/futurecop -data ~/Games/futurecop -level M2C -play -script tests/playthrough/01_griffith_park.route
```

`.githooks/pre-push` runs `tools/check.sh` on a Mac in place of `tools/check.py` (clang-format, clang-tidy over the changed `.cpp`, tests with AddressSanitizer without game data; `--fix` formats), then `tools/build-mac.sh -t --changed` (only the cases the changes can break, `tools/testmap.py`). clang-tidy is 19.1.0.1 here and 19.1.5 in the CI, and a few checks that misfire on macOS are off (`TIDY_OFF` in the script). A tree that passed is not checked twice.

## Frame time of the OpenGL shim

Measured on 2026-12-30 at commit 84c63fc on an Apple M5 Max (macOS 26.6, Release build), first mission (M2C) at 1920x1080: the whole route `tests/playthrough/01_griffith_park.route`, hidden, with temporary code that built the moving meshes, drew the frame and called `glFinish` after every step of the mission (28,323 steps, as many frames). Time per frame: median 2.4 ms, 95th percentile 3.2 ms, 99th percentile 4.5 ms; about half is the CPU building the meshes (`animate`), half drawing until `glFinish` returns. 33 frames took over 8 ms, the longest 16 ms. Copying the frame into a visible window and the buffer swap are not in these numbers, and the machine was busy with other work (load 13 to 20). Verdict against the threshold of 8 ms: below 8 ms: the shim stays. A slower Mac has not been measured.

## One implementation per system

CMake picks the files. Only a few headers, tests and entry points carry an `#ifdef _WIN32`.

| Part | Windows | macOS |
|---|---|---|
| Files, time, ini, paths | `core/os_win32.cpp` | `core/os_posix.cpp`; `core/os.h` declares the few Win32 types and calls that shared code uses |
| Drawing | Direct3D 9 | `gfx_gl/`: the part of Direct3D 9 the engine uses, over OpenGL 4.1. `platform/terrain_view.cpp` is the same file for both |
| Window, mouse, keys | `platform/window_win32.cpp` | `platform/window_sdl.cpp` |
| Gamepad | `Window::gamepad` in `platform/window_win32.cpp` (`re::win32::read_gamepad`, XInput) | the same in `platform/window_sdl.cpp` (`re::sdl::Gamepads`) |
| Sound | `platform/sound_win32.cpp` (`re::win32::AudioOutput`, DirectSound 8) | `platform/sound_sdl.cpp` (`re::sdl::AudioOutput`); both play what the one mixer of `platform/sound.cpp` renders, which also reads the menu sounds out of the exe of the CD |
| Films | `platform/film_dshow.cpp` | `platform/film_ffmpeg.cpp`: pictures and sound from two processes of the program `ffmpeg`; `platform/film_sound_ffmpeg.cpp` plays the sound on a device of its own (`re::sdl::AudioOutput`), and the pictures follow the samples it took |
| Entry point, message boxes | `app/system_win32.cpp` | `app/system_sdl.cpp` |

A Direct3D state that `gfx_gl` does not know returns an error instead of drawing something else: whoever needs a new one adds it to `gfx_gl/d3d9.h` and `gl_device.cpp`.

`-ffp-contract=off` keeps clang from joining multiplications and additions, so floating point comes out as in the Windows build.

## Compared with Windows

Proven on 2026-12-22 with the same commit and the same script on both systems (first mission, `M2C`, with `where` after every command):

- The autopilot wins on both. The logs are **byte for byte the same**: 7346 lines with every sound, every spawned and destroyed actor and 29 positions with camera, ammunition and health.
- Seven pictures (640x480) along the way: 5 to 17 % of the pixels differ, nearly all by at most 8 of 255 steps. At most 0.03 % differ by more. Assumption: the graphics card rounds colours differently and decides differently at single edges.
- All tests pass with the game data. On 2026-12-30 the Mac build had 441 cases, none skipped; five more exist only on Windows (settings dialog, two of the setup, video recording, a film that hangs).

The mixer was checked by writing its output into a file: a test tone comes out with its pitch and volume, the menu sounds are there.

## Known gaps

- Without `ffmpeg` in the `PATH` films are skipped. Their sound was checked in the samples handed out (hidden run on 2026-12-30: logo 5.5 s, intro 55.8 s, the length of the films), nobody has listened yet whether it is in step with the pictures.
- The Preferences button only names `futurecop.ini`, there is no dialog.
- No setup, no app bundle. Settings and the saved game are next to the program.
- The launcher was only built and tested without a window (GitHub, macOS 15), not used on a real Mac.
- Not tried yet: the visible window with full screen and a high-DPI screen, sound through speakers, a real gamepad. Hidden runs cannot check them: the window keeps the size it was asked for (640x480, also with `-fullscreen`) and the gamepad is not read.
- A hidden run of the first mission logs one warning of the OpenGL driver, `GLD_TEXTURE_INDEX_2D is unloadable ... using zero texture`. Whether it shows in the picture is not known.
- The comparison with the original program (`tools/slice.py`, `tools/oracle/`) and the pictures of the README (`tools/shots.py`) need Windows.
- Results of the tests on the Mac do not count for `progress/results.json`, that file takes the full run on Windows.

## To try by hand

Nobody has done this yet. Build with `sh tools/build-mac.sh`, start with `.local/bin-mac/futurecop -data <game folder> -windowed` in a terminal, and report each point with "works" or what you saw instead, together with the Mac, the macOS version and the screen.

| Point | Steps | Works when |
|---|---|---|
| Window size and sharpness | Start and look at the menu on the built-in screen. Drag a corner of the window. | The window has a sensible size, not tiny and not larger than the screen. Text and edges are as sharp as the pictures allow, not smeared by a second scaling. The picture follows the new size with its proportions kept. |
| Full screen | Press Cmd+Enter, then Cmd+Enter again. Repeat it inside a mission. | The picture fills the whole screen, then the window is back at its old size. No black or frozen picture. |
| Mouse in the menu | Move over the menu buttons and click them, in the window and in full screen. | The button under the pointer is the one that reacts, up to the edges of every button. |
| Switching programs | In a mission hold W and Space, press Cmd+Tab, let go, come back. | The walker stands still until a key is pressed again. |
| Sound through speakers | Click in the menu, play the first mission, fire, wait for a radio message. | Clicks, effects, radio and music are heard, without crackling or gaps. |
| Intro film | Set `skip_intro=0` in `futurecop.ini` next to the program, start, watch the whole intro. | Picture and sound stay in step to the end. Esc or a click skips the film. |
| Gamepad | Connect the pad, then start a mission. Left stick or d-pad to move and turn, A to jump, right and left trigger to fire, Start for the map. | Every input does what it says, and nothing moves on its own when the pad is at rest. |

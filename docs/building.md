# Building

## Windows

Visual Studio 2022 with the v141_xp toolset, CMake 3.20 or newer and [uv](https://docs.astral.sh/uv/).

    pwsh -File tools/build.ps1

The executables end up in `.local/bin`, among them `re-futurecop-setup.exe`. The script also checks that they load on Windows XP and runs the tests. `-NoTest` skips the tests, `-Filter <part of a test name>` runs some of them.

Tests that need game data look for it in `.local/game` of the main work tree (the folder with `FCopLAPD` and `Video`) and are skipped without it.

Both scripts run the tests with `tools/test.py`: one case per process, half of the logical cores at a time (`--jobs`), the longest cases of the last run first. Of the long ones (the autopilot missions) only three run at once (`--missions`). It prints the time of every case and the slowest at the end. `futurecop_test.exe` on its own still runs everything in one process.

`tools/build.ps1 -Changed` runs only the cases the files changed against `origin/master` can break, chosen by the map in `tools/testmap.py`. Such a run writes no `test-results.json`, so the progress chart takes only full runs.

`pwsh -File tools/check.ps1` checks format and lint and runs the tests with AddressSanitizer, `-Full` adds the leak check and the game data. `pwsh -File tools/slice.ps1` (needs the game data) checks the whole way unattended: setup into an empty folder, Play in the launcher, Start in the main menu, the autopilot wins mission 1, uninstall.

## macOS and Linux

For work on the engine it also builds natively on macOS (Apple Silicon, `brew install cmake sdl2 ffmpeg`), without launcher and setup, see [macos.md](macos.md):

    sh tools/build-mac.sh -t

GitHub builds Linux on every push (`.github/workflows/platforms.yml`). A second job builds it with AddressSanitizer and UndefinedBehaviorSanitizer of clang and runs the tests without game data. `tests/test_broken_files.cpp` damages files with a fixed seed: a new file reader gets a case there, and `FUTURECOP_TEST_BROKEN_ROUNDS=<n>` runs each case longer.

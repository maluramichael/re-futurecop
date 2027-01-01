# Building

How to build re-futurecop, an unofficial fan-made engine for Future Cop: L.A.P.D., from source.

## Windows

Visual Studio 2022 with the v141_xp toolset, CMake 3.20 or newer and [uv](https://docs.astral.sh/uv/).

    uv run --no-project python -I tools/build.py

The executables end up in `.local/bin`, among them `re-futurecop-setup.exe`. The script also checks that they load on Windows XP and runs the tests. `uv run --no-project python -I tools/build_setup.py` builds the setup and runs the tests without game data, as CI does ([installer.md](installer.md)). `--no-test` skips the tests, `--filter <part of a test name>` runs some of them.

Tests that need game data look for it in `.local/game` of the main work tree (the folder with `FCopLAPD` and `Video`), also from other work trees, and are skipped without it.

Unseen runs need an awake screen: while the screen saver runs there is no Direct3D 9 device, and window tests and `-shot` fail.

`tools/build.py` and `tools/check.py` run the tests with `tools/test.py`: one case per process, half of the logical cores at a time (`--jobs`), the longest cases of the last run first. Of the long ones (the autopilot missions) only three run at once (`--missions`), and on Windows also only three over all test runs on the machine: the others wait. A case may take an hour (`FUTURECOP_TEST_TIMEOUT_S`). It prints the time of every case and the slowest at the end. `futurecop_test.exe` on its own still runs everything in one process.

`tools/build.py --changed` runs only the cases the files changed against `origin/master` can break, chosen by the map in `tools/testmap.py`. Such a run writes no `test-results.json`, so the progress chart takes only full runs.

### Testing a part of a mission

Over 90 % of the time of an autopilot mission is the path search. Every run of a mission case notes the ways it found next to the program (`<route>.ways`). `FUTURECOP_PART=<start of a route's name>:<from>[-<to>]`, in lines of the route file in `tests/playthrough`, takes those ways up to line `from` without searching, searches as always from there on and stops after line `to`:

    $env:FUTURECOP_PART = "08:105-118"
    .local/bin/futurecop_test.exe .local/game the_autopilot_wins_mission_8

The first run has nothing noted and searches everything, so make one full run of the case before. Mission 8 takes about 20 s from its notes instead of 270 s, and ends in the same state tick for tick. The walker takes a noted way only where it stands exactly as it did then; after a change that moves it, it searches. The checks after the run are made only when the route ran to its end, and `tools/test.py` ignores the variable: a part is never the result of the case.

Every mission run ends with a line `end: <ticks>, state <hash>, <lines> said <hash>`. It is the same in every run of the same build, so two runs can be compared by it.

`uv run --no-project python -I tools/check.py` checks format and lint and runs the tests with AddressSanitizer, Lint covers the changed files; `--full` adds the leak check and the game data. `uv run --no-project python -I tools/slice.py` (needs the game data) checks the whole way unattended: setup into an empty folder, Play in the launcher, Start in the main menu, the autopilot wins mission 1, uninstall.

## Records and pictures

| Command | Effect |
|---|---|
| `uv run --no-project python -I tools/progress.py --record` | takes the last full test run into chart, table and README |
| `uv run --no-project python -I tools/oracle/run.py <script>` | the original, unattended, for comparison ([oracle.md](oracle.md)) |
| `uv run --no-project --with pillow python -I tools/shots.py` | takes the gallery of the README again (`docs/images/shots.txt`, needs game data and a build; `--check` only checks) |

## macOS and Linux

Engine and launcher also build natively on Linux ([linux.md](linux.md)) and on macOS (Apple Silicon, `brew install cmake sdl2 ffmpeg`, [macos.md](macos.md)), without the setup:

    sh tools/build-linux.sh -t
    sh tools/build-mac.sh -t

GitHub builds Linux on pushes to `master` and `ci/**` and on pull requests, not on a push that changes only documents (`.github/workflows/platforms.yml`). A second job builds it with AddressSanitizer and UndefinedBehaviorSanitizer of clang and runs the tests without game data. `tests/test_broken_files.cpp` damages files with a fixed seed: a new file reader gets a case there, and `FUTURECOP_TEST_BROKEN_ROUNDS=<n>` runs each case longer.

`tests/test_reports.cpp` holds the faults players reported in our other fan engines, so that they do not show up here: each case is named `report_<kind>`, and the family check looks for these names.

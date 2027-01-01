# For coding agents

re-futurecop is an unofficial fan-made engine for Future Cop: L.A.P.D. (PC, 1998), written from scratch in C++. It reads the data files of the player's own copy and has to behave like the original game. People read [CONTRIBUTING.md](CONTRIBUTING.md); this file is the short version for you, plus what you would otherwise search for.

## Hard limits

- Never add game files, disc images, original programs, decompiler output (also not renamed or translated line by line), Ghidra projects or archives, and no rebuilt original functions, not even as a reference. The engine takes no code from the original EXE. The only art of the game in the repository is what the engine shows in its own screenshots (`docs/images`, `tools/shots.py`) and the banner and launcher pictures composed from it (`docs/images/banner.jpg`, `launcher/art/`).
- Your user may decompile their own copy and you may read the result to understand the behaviour. Then write down in words what it does, and write new code from that, in the structure of this engine. Name program and address as the source, for example `FCopLAPD.exe 0x44d960`.
- Never download the game or ask for a download. Without game data, work with the tests that need none.
- Do not copy texts of the game into the repository. The engine reads them at run time.
- Do not invent how the original behaves. Look in `docs/`, measure, or ask your user. Keep apart what is proven (checked on real files, held by a test) and what is guessed, in the code comment, the docs and the pull request.
- Do not claim a test, a mission or a screenshot you did not run. Say what is untested.
- Everything checked in is public: no credentials, machine names, user paths or internal addresses. No names of other people or projects, apart from contributors who agreed, `LICENSE`, `NOTICE` and the git author. That is also why no code of others is taken over, and what others know about the game is checked on the game data.
- Do not open issues or pull requests without your user having read them.

## Git

Base branch `master`, straight history, no merge commits. The one exception is a contributor's pull request: its commits keep their SHAs, and if `master` moved on, `master` is merged into the pull request's branch. Commit only your own files, by path. Switch the hooks on in every clone, with the absolute path of the main work tree: `git config core.hooksPath "<main tree>/.githooks"`.

## Build and test

| System | Command |
|---|---|
| Windows | `uv run --no-project python -I tools/build.py` builds, checks Windows XP and tests; `--changed`, `--filter <part of a test name>`, `--no-test` |
| macOS | `sh tools/build-mac.sh -t [part of a test name]`, does not replace the Windows check ([docs/macos.md](docs/macos.md)) |
| Linux | `sh tools/build-linux.sh -t [part of a test name]`, the same for Linux ([docs/linux.md](docs/linux.md)) |
| Before a pull request | Windows: `uv run --no-project python -I tools/check.py` (format, lint, AddressSanitizer), with `--full` also leaks and the tests with game data. macOS and Linux: `sh tools/check.sh` (`check.py` takes only `--fix` and `--all` there). Everywhere: `uv run --no-project python -I tools/check_files.py` |

While you work, test with `--changed` (macOS: `sh tools/build-mac.sh -t --changed`): it runs only the cases the files changed against `origin/master` can break. The map is `tools/testmap.py`: effects, drawing, HUD and menus play no autopilot mission, movement, fire, enemies and scripts play all of them, a route plays its mission, a file the map does not name runs everything, a C++ file with only `//` comment lines and blank lines changed runs nothing. The pre-push hook uses it on macOS; on Windows it runs `uv run --no-project python -I tools/affected.py --pre-push`, which chooses from a record of what each case ran: `tools/affected.py` lists the cases your change can break, each with its reason, `--run` builds and runs them (`--explain <case>`, `--full`, `--record`; how it chooses: the head of [tools/affected.py](tools/affected.py)). CI, which also builds a release, takes every case but has no game data, so the cases that need it are skipped there. A new test file needs its group in the map (`tools/test_test.py` fails otherwise).

Requirements: [docs/building.md](docs/building.md). The game data belong in `.local/game` of the main work tree. Tests that need them skip themselves without it, so "passed" with many skipped cases says little about the game: report the number of skipped cases. The full run with data plays whole missions and takes long; only it records progress (`tools/progress.py --record`).

Working on one place of a mission route: `FUTURECOP_PART=08:105-118` with the mission's case runs only that part, with the ways of the run before (see [docs/building.md](docs/building.md#testing-a-part-of-a-mission)).

A long search, build or parallel run gets a time limit, and on Windows a hard memory limit too (`guard.limit()` from `tools/guard.py`, which works only there).

Shared code (launcher widgets, menu, test framework and more) is [anvil](https://github.com/maluramichael/anvil), fetched by CMake on the fixed tag in `CMakeLists.txt`. Never copy it into this repository, changes to it belong there. Raise the tag with `uv run --no-project python -I tools/anvil_bump.py --to latest --cmd "uv run --no-project python -I tools/build.py"` (macOS: `--cmd "sh tools/build-mac.sh -t"`).

See a change without opening a window (needs game data):

```
futurecop -data <game folder> -level M2C -play -script <file>
futurecop -data <game folder> -level M2C -camera x,y,z,yaw,pitch -shot picture.bmp
```

A script holds one command per line, for example `hold forward 30`, `goto 80 -120`, `shot picture.bmp`; all commands are in [docs/switches.md](docs/switches.md). The second line shows the map with a free camera. Look at the picture before you say it is right.

## Where things are

| Folder | |
|---|---|
| `engine/data/` | readers for the game files |
| `engine/sim/` | walker and hover, weapons, enemies, mission scripts, autopilot |
| `engine/flow/`, `engine/menu/`, `engine/hud/` | screens and saves, main menu, HUD, radar and map |
| `engine/platform/`, `engine/gfx/`, `engine/gfx_gl/`, `engine/core/` | window, sound and films, pictures, the Direct3D subset over OpenGL, settings and files |
| `app/`, `launcher/`, `setup/` | `futurecop.exe` and `fcdump.exe`, launcher, installer |
| `tests/` | `RE_TEST(name)`, with game data `RE_TEST_DATA(name)`; autopilot routes in `tests/playthrough/` |

The index of all documents is [docs/README.md](docs/README.md). The older ones are German, new ones are written in English. German text keeps real umlauts and no em dashes. README, NOTICE and everything the player reads are English. What works and what is missing: [docs/progress.md](docs/progress.md).

Tools, in Python with `uv run --no-project python -I <tool>`:

| Tool | For |
|---|---|
| `tools/test.py <test exe> <game folder> [name]` | the test cases in several processes, what build.py and check.py run |
| `tools/oracle/run.py <script>` | the running original for comparison, Windows ([docs/oracle.md](docs/oracle.md)) |
| `tools/shots.py` | takes the gallery again, list in `docs/images/shots.txt`; needs `uv run --no-project --with pillow` |
| `tools/testmap.py` | prints the test cases the current changes pick |
| `tools/sauber.py` | long files, duplicates, wrong layers and more; the pre-push hook runs it with `--gate` against `.sauber-basis.json`, CI does not. Its messages are German |
| `tools/anvil_bump.py` | shows or raises the anvil tag, see [Build and test](#build-and-test) |
| `tools/doc_check.py` | docs rule: at most 300 lines per file, every file in the index, no dead links or `docs/` paths |
| `tools/progress.py --record` | takes a full test run over into `progress/`, chart and README |
| `tools/xp_check.py <setup.exe>` | finds imports Windows XP does not have |

## Code quality

Write simple, direct code that reads from top to bottom, and leave every place you work in a little cleaner than you found it. Read these two before larger work, they hold for all our game engines: [50 C++ mistakes and how to avoid them](https://github.com/maluramichael/anvil/blob/master/docs/cpp-rules.md) and [clean code](https://github.com/maluramichael/anvil/blob/master/docs/clean-code.md) (structure, managers, ECS, call chains, comments). What this file says about this project goes first.

- Search before you write: use or extend the helper that exists. The same logic or value in two places becomes one, when both change for the same reason.
- Do not let huge files and functions grow. Put new code into a file of its own and move out the part you work on, by topic.
- Every resource has one owner that frees it. No `new`, `delete` or `malloc`, a raw pointer never owns, every member has a value where it is declared.
- Game files, saves and network data are untrusted: check sizes, counts, offsets and nesting before you allocate, index or loop. Broken data throws an exception that names the file, it never crashes.
- No chains like `a->b()->c()->d()`: pass in what is needed. Name a class after what it does, not `Manager`, `Helper` or `Util`.
- A variable earns its line when it names something new, is used more than once or is expensive. No leftovers in the diff.
- A comment says only what the code cannot: a trap, a reason, the source of a fact, an oddity of the original. Never what the next line does. Comments get old, so read the code itself, and change or delete the comment together with the code.
- A clean-up changes no behaviour and gets its own commit. Anything larger or elsewhere: tell your user and suggest a pull request of its own.
- Changed a lot? Run the tests of the modules you changed and of those that use them, and compare with the state before. A test that passed before and fails now is yours to fix, not to adapt or skip.
- Everything others see is in English: code, names, comments, commits, branches, issues, pull requests, reviews, messages to other developers and their agents. What you talk about with your own user is up to you.

## Conventions the compiler does not tell you

- The original behaviour is the default or stays selectable. An improvement is an option.
- A new setting gets its control in `launcher/futurecop_launcher.cpp` in the same commit, a new developer switch its line in `kCommandLineOnly` of `tests/test_launcher.cpp` and its row in [docs/switches.md](docs/switches.md) (a test holds the control or the line).
- Windows XP has to keep working: 32 bit, toolset v141_xp, no newer imports.
- Code that has to build on macOS and Linux takes the Win32 types and calls from `engine/core/os.h`.
- Tests and script runs are unseen and silent (`FUTURECOP_BACKGROUND=1`). A test never opens a visible window.
- Only `tools/oracle/` touches the running original. The engine has no hooks and loads no original DLL.
- After a change to movement or fire run all autopilot tests (`autopilot`), the routes may then miss.
- Code, comments and commit messages in English. `docs/progress*` and the status block in the README are generated, do not edit them.
- One topic per pull request. Clean-up of the code you touch belongs to it as its own commit, other clean-up does not ([Code quality](#code-quality)). Fill in the template, with screenshots when something can be seen.

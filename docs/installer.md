# Setup, saved game and releases

The launcher is described in [launcher.md](launcher.md).

## What a player gets

`re-futurecop-setup.exe` (`setup/setup.cpp`) carries `futurecop.exe`, `re-futurecop-launcher.exe`, `LICENSE`, `NOTICE` and `OFL.txt` (the fonts of the launcher), no game files. It installs for the current user, without admin rights, to `%LOCALAPPDATA%\Programs\re-futurecop`:

- the programs, the three licence files and a copy of itself to uninstall with,
- `futurecop.ini` with the folder of the CD or installation as `data=`, the game folder itself is not changed,
- a shortcut to the launcher in the Start menu, and on the desktop if wanted (checked in the window),
- an entry under Apps (`HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\re-futurecop`).

The window starts with the folder of an earlier install, else with a drive that holds the CD. Installing over an old version keeps all settings.

Uninstalling removes the programs, licence files, shortcuts and the Apps entry. `futurecop.ini` and `futurecop.sav` stay, and then the folder stays too.

The programs are not signed, so Windows SmartScreen warns before the first start.

## Switches

| Call | Effect |
|---|---|
| no switch | the window: choose the folder, Install, Uninstall |
| `/S /game <folder> [/desktop]` | install without a window |
| `/S /uninstall` | uninstall without a window |
| `/uninstall` | ask, then uninstall (what Windows Apps calls) |
| `/testroot <folder>` | for tests: program, Start menu and desktop below this folder, the Apps entry under `HKCU\Software\re-futurecop-test` |
| `-background`, `-shot <file.bmp>`, `-quit` | for tests: the window unseen, with a picture of it |

Exit codes: 0 ok, 1 failed or unknown switch, 3 no game data in the folder (with `/S`). The log is `%TEMP%\re-futurecop-setup.log`.

## The whole way in one run

`uv run --no-project python -I tools/slice.py` goes the way of a player without a player: builds the setup from this tree, installs it into the empty folder `.local/slice` (`/testroot`), presses Play in the installed launcher (`-play` waits unseen for the game and returns its exit code), clicks Start in the main menu, lets the autopilot win the first mission and uninstalls. Unseen, without sound, under the memory limit of `tools/guard.py`, log in `.local/slice/slice.log`. It needs Windows and the game data and takes about two minutes.

**Proven** by this run on 22 Dec 2026. Not covered: the windows of setup and launcher with the mouse, the films before the main menu (`-skipintro`), sound and the SmartScreen warning.

## Saved game

"Save game" writes `futurecop.sav` beside the program, "Load game" reads it. As in the original there is one, saved between missions: mode, number of players, difficulty, weapons, chosen and reached zone, beaten levels of Precinct Assault. It is a text format of its own (`engine/flow/save.cpp`), saved games of the original are not read. An incomplete file or a value out of range is rejected and the game in memory stays as it was.

## Release

1. Write the release version and notes in `tools/release-notes.md`, then commit and push.
2. `uv run --no-project python -I tools/build_setup.py --version x.y.z` builds the setup on Windows and runs the tests without game data (`--full`: with game data too). `--portable` also packs `re-futurecop-<version>-portable.zip` with game, launcher and licences, which CI attaches to the release beside the setup.
3. When the build of the push is green: `uv run --no-project python -I tools/release.py --version x.y.z` (`--dry-run` first if wanted). The tool requires a clean checkout of `origin/master`, a new tag, valid release notes and a green build with the setup, portable ZIP and Linux archive. It then pushes the tag `v<version>`.
4. `.github/workflows/build.yml` builds from that tag and creates the GitHub release with the setup, portable ZIP, Linux archive, `LICENSE`, `NOTICE` and the notes.

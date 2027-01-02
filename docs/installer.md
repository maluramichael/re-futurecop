# Setup, saved game and releases

The launcher is described in [launcher.md](launcher.md).

## What a player gets

`re-futurecop-setup.exe` uses anvil's setup window and install logic. The installer bundles `futurecop.exe`, `re-futurecop-launcher.exe`, `LICENSE.txt`, `NOTICE.txt` and `OFL.txt` (the licence for the launcher fonts). The list in setup/CMakeLists.txt includes no game files. It installs for the current user, without admin rights, by default to `%LOCALAPPDATA%\Programs\re-futurecop`:

- the programs, the three licence files and a copy of itself to uninstall with,
- `futurecop.ini` with the folder of the CD or installation as `data=`, the game folder itself is not changed,
- a shortcut to the launcher in the Start menu, and on the desktop if wanted (checked in the window),
- an entry under Apps (`HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\re-futurecop`).

The window looks for game data in the folder saved in the previous installation, then on drives from C: onward. You can choose a different installation folder. Installing over an old version keeps all settings.

Uninstalling removes the programs, licence files, shortcuts and the Apps entry. `futurecop.ini`, `futurecop.sav` and any logs remain in the installation folder.

The programs are not signed, so Windows SmartScreen warns before the first start.

## Switches

| Call | Effect |
|---|---|
| no switch | choose the game data and installation folder, install, update or uninstall |
| `/S /game <folder> [/desktop]` | install silently, optionally with a desktop shortcut |
| `/dir <folder>` | set the installation folder, which otherwise defaults to the last installation or the per-user path above |
| `/force` | allow an unknown game version in silent mode. Missing or damaged files still fail the check |
| `/S /uninstall` | uninstall without a window |
| `/uninstall` | ask, then uninstall (what Windows Apps calls) |
| `/testroot <folder>` | keep the programs and links below this folder and the Apps entry under `HKCU\Software\anvil-setup-test` |
| `-background` | keep the window off screen and suppress prompts |
| `-shot <file.png> -quit` | capture the window as a PNG and exit. Without `-quit` the window stays open off screen |

Unknown switches are logged and ignored. The log is `%TEMP%\re-futurecop-setup.log`.

Exit codes are 0 for success, 1 for failure or cancellation, 2 for an unknown game version without `/force` and 3 for missing or unusable game data in silent mode. The current check uses the same mission files as the launcher. It accepts all readable versions, so it does not currently return 2.

## The whole way in one run

`uv run --no-project python -I tools/slice.py` goes the way of a player without a player: builds the setup from this tree, installs it into the empty folder `.local/slice` (`/testroot`), presses Play in the installed launcher (`-play` waits unseen for the game and returns its exit code), clicks Start in the main menu, lets the autopilot win the first mission and uninstalls. Unseen, without sound, under the memory limit of `tools/guard.py`, log in `.local/slice/slice.log`. It needs Windows and the game data and takes about two minutes.

**Proven** by this run on 22 Dec 2026. Not covered: the windows of setup and launcher with the mouse, the films before the main menu (`-skipintro`), sound and the SmartScreen warning.

## Saved game

"Save game" writes `futurecop.sav` beside the program, "Load game" reads it. As in the original there is one, saved between missions: mode, number of players, difficulty, weapons, chosen and reached zone, beaten levels of Precinct Assault. It is a text format of its own (`engine/flow/save.cpp`), saved games of the original are not read. An incomplete file or a value out of range is rejected and the game in memory stays as it was.

## Release

1. Write the text of the release in `tools/release-notes.md`, commit and push.
2. `uv run --no-project python -I tools/build_setup.py --version x.y.z` builds the setup on Windows and runs the tests without game data (`--full`: with game data too). `--portable` also packs `re-futurecop-<version>-portable.zip` with game, launcher and licences, which CI attaches to the release beside the setup.
3. When the build of the push is green: `uv run --no-project python -I tools/release.py --version x.y.z` (`--dry-run` first if wanted). It refuses a dirty work tree, a commit that is not `origin/master` and an existing tag, then pushes the tag `v<version>`.
4. `.github/workflows/build.yml` builds from that tag and creates the GitHub release with the setup, `LICENSE`, `NOTICE` and the notes.

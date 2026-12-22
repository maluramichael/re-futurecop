# re-futurecop

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-futurecop)
[![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-futurecop)
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
<!-- links:end -->

A from-scratch C++ engine for Future Cop: L.A.P.D. (PC, 1998). It reads the data files of your own copy of the game.
The repository contains no original code from disc, no game files and no disc images. The screenshots are taken with this
engine and show art of the original game, which belongs to its owners.

<!-- status:start -->
**Features: 31 of 53 (58 %).** Data 2/2, Graphics 4/7, Flow 4/6, Vehicle 5/5, Combat 6/7, Interface 2/3, Missions 2/10, Precinct Assault 0/3, Audio 1/2, Game 2/5, Extras 3/3. As of 2026-12-22 21:58, details in [docs/progress.md](docs/progress.md).

![Progress](docs/progress.svg)
<!-- status:end -->

## Screenshots

<!-- gallery:start -->
| | |
|---|---|
| ![Griffith Park: the walker next to a turret](docs/images/start.jpg)<br>Griffith Park: the walker next to a turret | ![The generator that keeps the way north closed](docs/images/generator.jpg)<br>The generator that keeps the way north closed |
| ![Fire fight above the toxic basins](docs/images/combat.jpg)<br>Fire fight above the toxic basins | ![Arriving at the observatory, where the last boss waits](docs/images/observatory.jpg)<br>Arriving at the observatory, where the last boss waits |
<!-- gallery:end -->

## Status

Early work: the first mission can be won. The game starts like the original (logo and intro films, main screen with
mode, players, zone, difficulty and weapons, briefing films, loading picture) and drops you into the chosen map. The
X1-Alpha walks, jumps, ducks, transforms into the hover and collides with the ground and with objects. Its three start
weapons lock on, fire and destroy, enemies move, shoot and spawn, with explosions and weapon sounds from the game
data. Armour, ammunition, radar, map screen, supply stations and the radio messages work; at zero armour the mission
starts again. The mission scripts run: stepping into places and timed events bring radio messages and switch enemy
spawners on, its two bosses appear and destroying the cannon of the observatory wins it. An autopilot plays it from
the start to the victory with player inputs only and no help, though it takes a shortcut past the switches of the
original's way ([docs/durchspielen.md](docs/durchspielen.md), German). Saving, loading and the preferences work.

Not there yet: the other seven missions, Precinct Assault, music, the heavy and special weapons beyond the first of
each and network games. Every map can already be looked at with a free camera, with its buildings, turrets, vehicles
and figures standing on the ground: `futurecop.exe -level M2C` (the first mission; W A S D, E and Q, arrows or drag).
The plan is in [docs/plan.md](docs/plan.md), all documents are listed in [docs/README.md](docs/README.md) (German).

## Install and run

You need your own CD of the game, or an installation that contains `FCopLAPD\missions` and `FCopLAPD.exe` (the `Video`
folder of the CD brings the films). re-futurecop runs on Windows XP SP3 and later with Direct3D 9.

1. Download `re-futurecop-setup.exe` from the
   [latest release](https://github.com/maluramichael/re-futurecop/releases/latest), or build it yourself (below).
2. Run it and choose the folder of your CD or installation. It installs for your user only, without admin rights, and
   changes nothing in the game folder. The exe files are not signed, so Windows SmartScreen warns before the first
   start ("More info", "Run anyway").
3. Start "re-futurecop" from the Start menu. The launcher has the settings and the Play button.

Without the setup, `futurecop.exe` takes the game data from `-data <folder>`, from `data=` in `futurecop.ini` or from
its own folder. Uninstalling (Windows settings, Apps) keeps your settings and your saved game.

The legal notice, logo and intro are skipped by default; the launcher or `skip_intro=0` in `futurecop.ini` (next to
the program) shows them. Alt+Enter toggles borderless full screen, Esc or a click skips a film. The game is saved in
`futurecop.sav` next to the program.

## Controls

Modern keys by default. The launcher, the preferences, `controls=original` in `futurecop.ini` or `-controls original` give
the keys the game shipped with. A gamepad works too.

| Action | Modern | Original |
|---|---|---|
| Forward, back | W, S | Numpad 8, 5 |
| Turn | A, D or drag with the left button | Numpad 4, 6 or drag |
| Side step | Q, E | Numpad 7, 9 |
| Jump, brake | Space | Z |
| Action (walk slowly, duck with jump) | Shift | Numpad 2 |
| Transform | F | Numpad 2 and Numpad 0 |
| Camera | V | Tab |
| Gun | Ctrl or J | Space |
| Heavy weapon | Alt or K | Alt |
| Special weapon | C or L | Ctrl |
| Change target | R | Numpad 0 |
| Map (pauses the game) | M | M |
| Back to the menu | Escape | Escape |

## Build

Visual Studio 2022 with the v141_xp toolset, CMake 3.20 or newer and [uv](https://docs.astral.sh/uv/).

    pwsh -File tools/build.ps1

The executables end up in `.local/bin`, among them `re-futurecop-setup.exe`.

For work on the engine it also builds natively on macOS (Apple Silicon, `brew install cmake sdl2 ffmpeg`), without
launcher and setup, see [docs/macos.md](docs/macos.md):

    sh tools/build-mac.sh -t

`pwsh -File tools/slice.ps1` (needs the game data in `.local/game`) checks the whole way unattended: setup into an
empty folder, Play in the launcher, Start in the main menu, the autopilot wins mission 1, uninstall.

## License

Apache License 2.0 for the work of this project, see [LICENSE](LICENSE) and [NOTICE](NOTICE). The game, its data
and its trademarks belong to their owners. This project is not affiliated with or endorsed by Electronic Arts or its
successors.

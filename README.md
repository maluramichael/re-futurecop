# re-futurecop

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-futurecop)
[![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-futurecop)
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
<!-- links:end -->

A from-scratch C++ engine for Future Cop: L.A.P.D. (PC, 1998). It reads the data files of your own copy of the game.
The repository contains no original code from disc, no game files and no disc images. The screenshots are taken with this
engine and show art of the original game, which belongs to its owners.

## Screenshots

<!-- gallery:start -->
| | |
|---|---|
| ![Griffith Park: the walker next to a turret](docs/images/start.jpg)<br>Griffith Park: the walker next to a turret | ![The generator that keeps the way north closed](docs/images/generator.jpg)<br>The generator that keeps the way north closed |
| ![Fire fight above the toxic basins](docs/images/combat.jpg)<br>Fire fight above the toxic basins | ![Arriving at the observatory, where the last boss waits](docs/images/observatory.jpg)<br>Arriving at the observatory, where the last boss waits |
<!-- gallery:end -->

## Status

Early work: the first mission can be won. `futurecop.exe` runs the start of the game: logo
and intro films, the main screen with mode, players, zone, difficulty and weapons, briefing films and the loading
picture, then drops you into the chosen map. The X1-Alpha walks, jumps, ducks, transforms into the hover and collides
with the ground and with objects. Its three start weapons lock on, fire and destroy, enemies move, shoot and spawn,
with explosions and weapon sounds from the game data. Armour, ammunition, radar, map screen, supply stations and the
radio messages work; at zero armour the mission starts again. The mission scripts run: stepping into places and timed
events bring radio messages and switch enemy spawners on, its two bosses appear and destroying the cannon of the
observatory wins it. An autopilot plays it from the start to the victory with player inputs only and no help, though
it takes a shortcut past the switches of the original's way ([docs/durchspielen.md](docs/durchspielen.md), German).
The weapon choice has no effect yet. Loading, saving, network games and preferences
do nothing yet. Every map can be looked at with a free camera, with its buildings, turrets, vehicles and figures
standing on the ground: `futurecop.exe -level M2C` (the first mission; W A S D, E and Q, arrows or drag). The plan is
in [docs/plan.md](docs/plan.md), all documents are listed in [docs/README.md](docs/README.md) (German).

## Run

`futurecop.exe` expects the game data in its own folder or in the folder given with `-data <folder>`: your CD, or an
installation that contains `FCopLAPD\missions` and `FCopLAPD.exe`, with the `Video` folder of the CD for the films. It runs on Windows XP
SP3 and later with Direct3D 9.

The legal notice, logo and intro are skipped by default; set `skip_intro=0` in `futurecop.ini` (created next to the
program on first start) to see them. Alt+Enter toggles borderless full screen, Esc or a click skips a film.

## Controls

Modern keys by default. `controls=original` in `futurecop.ini` (or `-controls original`) gives the keys the game shipped
with. A gamepad works too.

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

The executables end up in `.local/bin`.

## License

Apache License 2.0 for the work of this project, see [LICENSE](LICENSE) and [NOTICE](NOTICE). The game, its data
and its trademarks belong to their owners. This project is not affiliated with or endorsed by Electronic Arts or its
successors.

# re-futurecop

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-futurecop)
[![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-futurecop)
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
<!-- links:end -->

A from-scratch C++ engine for Future Cop: L.A.P.D. (PC, 1998). It reads the data files of your own copy of the game.
The repository contains no original code from disc, no game assets and no disc images.

## Status

Early work: there is no playable mission yet. `futurecop.exe` runs the start of the game: logo and intro films, the
main screen with mode, players, zone, difficulty and weapons, briefing films and the loading picture of the chosen
map. Loading, saving, network games and preferences do nothing yet. Every map can be looked at with a free camera,
with its buildings, turrets, vehicles and figures standing on the ground: `futurecop.exe -level M2C` (the first mission;
W A S D, E and Q, arrows or drag). Nothing moves or fights yet, apart from idle animations. The plan is in [docs/plan.md](docs/plan.md), all
documents are listed in [docs/README.md](docs/README.md) (German).

## Run

`futurecop.exe` expects the game data in its own folder or in the folder given with `-data <folder>`: your CD, or an
installation that contains `FCopLAPD\missions` and `FCopLAPD.exe`, with the `Video` folder of the CD for the films. It runs on Windows XP
SP3 and later with Direct3D 9.

The legal notice, logo and intro are skipped by default; set `skip_intro=0` in `futurecop.ini` (created next to the
program on first start) to see them. Alt+Enter toggles borderless full screen, Esc or a click skips a film.

## Build

Visual Studio 2022 with the v141_xp toolset, CMake 3.20 or newer and [uv](https://docs.astral.sh/uv/).

    pwsh -File tools/build.ps1

The executables end up in `.local/bin`.

## License

Apache License 2.0 for the work of this project, see [LICENSE](LICENSE) and [NOTICE](NOTICE). The game, its data
and its trademarks belong to their owners. This project is not affiliated with or endorsed by Electronic Arts or its
successors.

# re-futurecop

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-futurecop)
[![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-futurecop)
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
<!-- links:end -->

A from-scratch C++ engine for Future Cop: L.A.P.D. (PC, 1998). Point it at your own copy of the game and play all
eight Crime War missions from start to finish. The repository contains no original code from disc, no game files and no
disc images. The screenshots are taken with this engine and show art of the original game, which belongs to its owners.

<!-- status:start -->
**Features: 46 of 55 (84 %).** Data 2/2, Graphics 4/7, Flow 5/7, Vehicle 5/5, Combat 7/7, Interface 2/3, Missions 10/10, Precinct Assault 4/4, Audio 1/2, Game 3/5, Extras 3/3. As of 2026-12-25 16:22, details in [docs/progress.md](docs/progress.md).

![Progress](docs/progress.svg)
<!-- status:end -->

## Screenshots

<!-- gallery:start -->
| | |
|---|---|
| ![Fire fight at a supply station, with the radio calling for a reload](docs/images/combat.jpg)<br>Fire fight at a supply station, with the radio calling for a reload | ![The Concussion Beam, one of the five heavy weapons](docs/images/beam.jpg)<br>The Concussion Beam, one of the five heavy weapons |
| ![Transformed into the hover next to a toxic basin](docs/images/hover.jpg)<br>Transformed into the hover next to a toxic basin | ![Mission 1 won: the cannon of the observatory is destroyed](docs/images/observatory.jpg)<br>Mission 1 won: the cannon of the observatory is destroyed |
| ![Arrival in Griffith Park](docs/images/start.jpg)<br>Arrival in Griffith Park | ![Main screen: city map, difficulty and weapon choice](docs/images/menu.jpg)<br>Main screen: city map, difficulty and weapon choice |
| ![Zuma Beach, the second mission: a magnet pulls everything into the arena](docs/images/magnet.jpg)<br>Zuma Beach, the second mission: a magnet pulls everything into the arena | ![The giant tank of Zuma Beach](docs/images/tank.jpg)<br>The giant tank of Zuma Beach |
| ![A watchtower and the wall of the factory](docs/images/beach.jpg)<br>A watchtower and the wall of the factory | ![Under the tower with the glass cockpit](docs/images/tower.jpg)<br>Under the tower with the glass cockpit |
| ![La Brea Tar Pits, the third mission: along the aqueduct](docs/images/aqueduct.jpg)<br>La Brea Tar Pits, the third mission: along the aqueduct | ![One of the temple switches of La Brea](docs/images/temple.jpg)<br>One of the temple switches of La Brea |
| ![The idol of La Brea in its rings of light](docs/images/idol.jpg)<br>The idol of La Brea in its rings of light | ![The boss of La Brea: a pool of blood full of tentacles](docs/images/kettle.jpg)<br>The boss of La Brea: a pool of blood full of tentacles |
| ![Venice Beach, the fourth mission: the canal gate is open](docs/images/canal.jpg)<br>Venice Beach, the fourth mission: the canal gate is open | ![Electric fences around the casino of Venice Beach](docs/images/fence.jpg)<br>Electric fences around the casino of Venice Beach |
| ![The dice tunnel to the casino](docs/images/casino.jpg)<br>The dice tunnel to the casino | ![The boss of Venice Beach is a submarine that dives](docs/images/submarine.jpg)<br>The boss of Venice Beach is a submarine that dives |
| ![Hell's Gate Prison, the fifth mission: the fight in the sports yard](docs/images/prison.jpg)<br>Hell's Gate Prison, the fifth mission: the fight in the sports yard | ![The boss of the prison: a gunship over the roofs](docs/images/gunship.jpg)<br>The boss of the prison: a gunship over the roofs |
| ![Studio City, the sixth mission: across the radiation sea on giant mushrooms](docs/images/mushrooms.jpg)<br>Studio City, the sixth mission: across the radiation sea on giant mushrooms | ![The boss of Studio City: a giant wades through the radiation sea](docs/images/giant.jpg)<br>The boss of Studio City: a giant wades through the radiation sea |
| ![LAX Spaceport, the seventh mission: the four generators behind the wall](docs/images/generators.jpg)<br>LAX Spaceport, the seventh mission: the four generators behind the wall | ![The boss of LAX Spaceport: the flying tower restaurant](docs/images/restaurant.jpg)<br>The boss of LAX Spaceport: the flying tower restaurant |
| ![Long Beach, the eighth mission: toxic barrels in the pit](docs/images/lockdown.jpg)<br>Long Beach, the eighth mission: toxic barrels in the pit | ![The boss of Long Beach: the computer and its wall consoles](docs/images/computer.jpg)<br>The boss of Long Beach: the computer and its wall consoles |
<!-- gallery:end -->

## Launcher

![The launcher: the box the game came in, with Play on the front and the settings beside it](docs/images/launcher.png)

With your game folder the front of the box shows a picture from your own copy. The one above is our own drawing.

## What works

- **All eight Crime War missions can be won**, from Griffith Park to Long Beach, with its credits. Mission scripts
  bring radio messages, switch enemy spawners on, open the way and call in the bosses. An autopilot plays
  them from the start to the victory with player inputs only.
- **The start as in the original:** intro films, main screen with city map, difficulty and weapon choice, briefing
  films and loading picture.
- **The X1-Alpha** walks, jumps, ducks, transforms into the hover and collides with ground and objects. Camera modes,
  falling and water behave like the original.
- **Precinct Assault** against Sky Captain on the five open maps, from the menu to the result screen, at ten levels
  per map. Beaten levels are saved.
- **Weapons:** five gun, five heavy and five special weapons, unlocked as in the original, the three secret ones
  included. Target lock, ammunition, supply stations and power-ups.
  (`futurecop.exe -level M2C -play -weapons 0 0 3` starts with any of them, here the shockwave).
- **Secrets:** the hidden weapons of the missions, the secret map of Precinct Assault and the cheats of the PC version
  (F10 with F1 to F5).
- **Enemies** drive, walk, shoot, spawn and fall over, with the explosions and weapon sounds from the game data.
- **Around the game:** HUD, radar and map screen, saving and loading, preferences, modern or original keys, any window
  size, borderless full screen, a launcher and a per-user setup.

## Not there yet

Music, footstep and engine sounds, two players
and network games. Some shots and effects are still drawn as plain shapes. Every map can already be
looked at with a free camera: `futurecop.exe -level M2C` (W A S D, E and Q, arrows or drag). The plan is in
[docs/plan.md](docs/plan.md), all documents are listed in [docs/README.md](docs/README.md) (German).

## Install and run

You need your own CD of the game, or an installation that contains `FCopLAPD\missions` and `FCopLAPD.exe` (the `Video`
folder of the CD brings the films). re-futurecop runs on Windows XP SP3 and later with Direct3D 9.

1. Download `re-futurecop-setup.exe` from the
   [latest release](https://github.com/maluramichael/re-futurecop/releases/latest), or build it yourself (below).
2. Run it and choose the folder of your CD or installation. It installs for your user only, without admin rights, and
   changes nothing in the game folder. The exe files are not signed, so Windows SmartScreen warns before the first
   start ("More info", "Run anyway").
3. Start "re-futurecop" from the Start menu. The launcher finds out whether your game data is complete, holds every
   setting and developer switch and starts the game. Mouse, keyboard and gamepad work.

Without the setup, `futurecop.exe` takes the game data from `-data <folder>`, from `data=` in `futurecop.ini` or from
its own folder. Uninstalling (Windows settings, Apps) keeps your settings and your saved game.

The legal notice, logo and intro are skipped by default; the launcher or `skip_intro=0` in `futurecop.ini` (next to
the program) shows them. Alt+Enter toggles borderless full screen, Esc or a click skips a film. The game is saved in
`futurecop.sav` next to the program.

## Controls

Modern keys by default. The launcher, the preferences, `controls=original` in `futurecop.ini` or `-controls original` give
the keys the game shipped with. A gamepad is read too, but has not been tried much.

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

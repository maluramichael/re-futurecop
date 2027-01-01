<div align="center">

<img src="docs/images/banner.jpg" alt="re-futurecop, unofficial fan-made engine for Future Cop: L.A.P.D. (1998)" width="100%">

# re-futurecop

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-futurecop) [![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-futurecop) [![Join the Discord](https://malura.de/assets/badge/discord.svg)](https://malura.de/go/discord?ref=re-futurecop)
<!-- links:end -->
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

**An unofficial fan-made engine for Future Cop: L.A.P.D. (1998), open source and written from scratch in C++.**

Built by fans of the game, with no connection to the original developers or publishers.

Los Angeles has gone to the gangs, and you drive the one machine that can take it back.<br>
Bring your own copy of the game, the engine does the rest.

**[Download](https://github.com/maluramichael/re-futurecop/releases/latest)** · [Manual](docs/manual.md) · [Help test](docs/testing.md) · [Build it](docs/building.md) · [Progress](docs/progress.md) · [Roadmap](https://github.com/maluramichael/re-games) · [All our games](https://games.devnetik.de)

</div>

> [!NOTE]
> **This is an unofficial fan project.** It is not affiliated with or endorsed by the original developers or publishers. All game names and trademarks belong to their owners.
>
> The engine is new C++ code, written from scratch. This repository contains no game files: the engine reads your own copy of the game.

> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably all eight Crime War missions, plus Precinct Assault against Sky Captain. Our autopilot wins all eight, in missions 5 to 8 only with combat damage off. There is no two-player mode yet.
>
> **Testers and helpers wanted.** Do you remember how Future Cop felt? Play a mission next to the original and tell us what is off: the weight of the walker, the glide of the hover, speeds, armour and damage, enemies, or speech and texts of your copy. You need your copy of the game, no code. [How to help with testing](docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-futurecop).

## What you get

- **All eight Crime War missions from start to end**, with radio messages, bosses and credits.
- **The original feel**: walking, jumping, transforming and the camera are measured against the original or read from your copy.
- **Music in every mission and arena**, played from your copy.
- **All fifteen weapons**, the three hidden ones included, with target lock, supply stations and power-ups.
- **Precinct Assault** against Sky Captain on all maps, at ten levels each.
- **Modern screens and controls**: any window size, borderless full screen, modern or original keys, your own keys and gamepad buttons, a frame rate display on Ctrl+F11.
- **A launcher** with a control for every setting. No admin rights needed.
- **Windows XP SP3 to 11 and Linux** as downloads; on [macOS](docs/macos.md) (Apple Silicon) you build it from source.

## Status

<!-- status:start -->
**56 of 57 known features tested.** As of 31 Dec 2026, details in [docs/progress.md](docs/progress.md).

<p align="center">
<picture>
<source media="(prefers-color-scheme: dark)" srcset="docs/progress-dark.svg">
<img src="docs/progress.svg" alt="56 of 57 known features tested" width="100%">
</picture>
</p>
<!-- status:end -->

Take these numbers with a grain of salt. "Known" is our own list of what the game can do, and we have surely missed things. "Tested" means an automated test passes, not that it feels like the original. Found something that is not on the list? Tell us.

Still missing: two players and network games. Some shots and effects are still drawn as plain shapes.

## Your ideas wanted

This is our own engine, so we can build whatever we want. Tell us what you would love to see, on [Discord](https://malura.de/go/discord?ref=re-futurecop) or as an [issue](https://github.com/maluramichael/re-futurecop/issues/new/choose). No idea is too weird.

The goal: as close to the original as we can get, with cool extras you can switch on if you like, and everything open to extend. What we are aiming for:

- **Mods**: change and extend the game without touching the engine.
- **Modern systems**: today's screens, controls and hardware.
- **Quality of life**: the small things you always missed back then.
- **Runs everywhere**: from Windows XP up to current Windows, plus Linux and macOS.

## Screenshots

<!-- gallery:start -->
<table>
<tr>
<td width="50%"><img src="docs/images/combat.jpg" alt="Fire fight at a supply station, with the radio calling for a reload"><br>Fire fight at a supply station, with the radio calling for a reload</td>
<td width="50%"><img src="docs/images/beam.jpg" alt="The Concussion Beam, one of the five heavy weapons"><br>The Concussion Beam, one of the five heavy weapons</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/hover.jpg" alt="Transformed into the hover next to a toxic basin"><br>Transformed into the hover next to a toxic basin</td>
<td width="50%"><img src="docs/images/observatory.jpg" alt="Mission 1 won: the cannon of the observatory is destroyed"><br>Mission 1 won: the cannon of the observatory is destroyed</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/start.jpg" alt="Arrival in Griffith Park"><br>Arrival in Griffith Park</td>
<td width="50%"><img src="docs/images/menu.jpg" alt="Main screen: city map, difficulty and weapon choice"><br>Main screen: city map, difficulty and weapon choice</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/magnet.jpg" alt="Zuma Beach, the second mission: a magnet pulls everything into the arena"><br>Zuma Beach, the second mission: a magnet pulls everything into the arena</td>
<td width="50%"><img src="docs/images/tank.jpg" alt="The giant tank of Zuma Beach"><br>The giant tank of Zuma Beach</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/beach.jpg" alt="A watchtower and the wall of the factory"><br>A watchtower and the wall of the factory</td>
<td width="50%"><img src="docs/images/tower.jpg" alt="Under the tower with the glass cockpit"><br>Under the tower with the glass cockpit</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/aqueduct.jpg" alt="La Brea Tar Pits, the third mission: along the aqueduct"><br>La Brea Tar Pits, the third mission: along the aqueduct</td>
<td width="50%"><img src="docs/images/temple.jpg" alt="One of the temple switches of La Brea"><br>One of the temple switches of La Brea</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/idol.jpg" alt="The idol of La Brea in its rings of light"><br>The idol of La Brea in its rings of light</td>
<td width="50%"><img src="docs/images/kettle.jpg" alt="The boss of La Brea: a pool of blood full of tentacles"><br>The boss of La Brea: a pool of blood full of tentacles</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/canal.jpg" alt="Venice Beach, the fourth mission: the canal gate is open"><br>Venice Beach, the fourth mission: the canal gate is open</td>
<td width="50%"><img src="docs/images/fence.jpg" alt="Electric fences around the casino of Venice Beach"><br>Electric fences around the casino of Venice Beach</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/casino.jpg" alt="The dice tunnel to the casino"><br>The dice tunnel to the casino</td>
<td width="50%"><img src="docs/images/submarine.jpg" alt="The boss of Venice Beach is a submarine that dives"><br>The boss of Venice Beach is a submarine that dives</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/prison.jpg" alt="Hell&#x27;s Gate Prison, the fifth mission: the fight in the sports yard"><br>Hell&#x27;s Gate Prison, the fifth mission: the fight in the sports yard</td>
<td width="50%"><img src="docs/images/gunship.jpg" alt="The boss of the prison: a gunship over the roofs"><br>The boss of the prison: a gunship over the roofs</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/mushrooms.jpg" alt="Studio City, the sixth mission: across the radiation sea on giant mushrooms"><br>Studio City, the sixth mission: across the radiation sea on giant mushrooms</td>
<td width="50%"><img src="docs/images/giant.jpg" alt="The boss of Studio City: a giant wades through the radiation sea"><br>The boss of Studio City: a giant wades through the radiation sea</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/generators.jpg" alt="LAX Spaceport, the seventh mission: the four generators behind the wall"><br>LAX Spaceport, the seventh mission: the four generators behind the wall</td>
<td width="50%"><img src="docs/images/restaurant.jpg" alt="The boss of LAX Spaceport: the flying tower restaurant"><br>The boss of LAX Spaceport: the flying tower restaurant</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/lockdown.jpg" alt="Long Beach, the eighth mission: toxic barrels in the pit"><br>Long Beach, the eighth mission: toxic barrels in the pit</td>
<td width="50%"><img src="docs/images/computer.jpg" alt="The boss of Long Beach: the computer and its wall consoles"><br>The boss of Long Beach: the computer and its wall consoles</td>
</tr>
</table>
<!-- gallery:end -->

The pictures are from the engine itself and show data of the original game.

## Get started

1. Download `re-futurecop-setup.exe` from the [latest release](https://github.com/maluramichael/re-futurecop/releases/latest). Without an installer: `re-futurecop-<version>-portable.zip` from the same page, unpack it anywhere you can write to and start `re-futurecop-launcher.exe`.
2. Point it to your game: the CD or an installed copy.
3. Start re-futurecop and press Play.

It is made for Windows XP SP3 and later with Direct3D 9 and works on 64 bit Windows 10 and 11. An XP machine has not been tried yet. Windows SmartScreen may warn about the unsigned file: "More info", then "Run anyway". Everything else is in the [manual](docs/manual.md).

**Editions.** Only the English US CD has been tried. Other languages, the budget release and patched or unpatched copies are not tried. Without films or loading pictures the game starts and leaves them out.

**Linux and macOS.** A Linux archive is attached to releases from the next version onward; check the [release page](https://github.com/maluramichael/re-futurecop/releases/latest) for downloads. See [Linux setup and build](docs/linux.md). On [macOS](docs/macos.md) (Apple Silicon), build the game and launcher from source for working on the engine.

**When something goes wrong.** The game writes `futurecop.log` next to `futurecop.exe`, new with every start. It names the version, your system, your edition and how far the start came. Attach it to a [bug report](https://github.com/maluramichael/re-futurecop/issues/new?template=3-bug.yml) or show it on [Discord](https://malura.de/go/discord?ref=re-futurecop).

## Documentation

| Document | What is in it |
|---|---|
| [Manual](docs/manual.md) | setup, launcher, keys, saves |
| [Launcher](docs/launcher.md) | pages, controls, ini keys and switches |
| [Testing](docs/testing.md) | what to play, compare and report |
| [Building](docs/building.md) | tools, build, tests |
| [Architecture](docs/architecture.md) | how the engine is built |
| [Switches](docs/switches.md) | command line switches, script commands, settings |
| [Installer](docs/installer.md), [Linux](docs/linux.md), [macOS](docs/macos.md) | setup and release, native builds |
| [Formats](docs/formate.md), [Gameplay](docs/spielablauf.md), [Plan](docs/plan.md) | file formats, how the original plays (German) |
| [All documents](docs/README.md) | the index |

## Contributors

Playing a mission and writing down what is off counts as much as code. Everyone who helps gets a place here.

AI tools are welcome, for code, texts and research. The same rules hold as without them: you have run it, you can explain it, and the code is written for this engine, not pasted from a decompiler.

<!-- contributors: one <td> per person, GitHub login and what they did (code, testing, translation, research). Ask first. -->
<table>
<tr>
<td align="center"><a href="https://github.com/maluramichael"><img src="https://github.com/maluramichael.png?size=96" width="72" height="72" alt="maluramichael"><br><sub><b>maluramichael</b></sub></a><br><sub>code</sub></td>
<td align="center"><a href="docs/testing.md"><b>You?</b></a><br><sub>testing, code,<br>translation</sub></td>
</tr>
</table>

## More games

Future Cop: L.A.P.D. is one of the classics we write fan engines for. You can find all of them on [games.devnetik.de](https://games.devnetik.de). The [roadmap](https://github.com/maluramichael/re-games) shows what works in which game and what is planned.

## Legal

This repository contains no code from the original programs, no game files and no disc images; the banner, the launcher pictures and the screenshots show artwork of the original game. Future Cop and its trademarks belong to their respective rights holders. This project is not affiliated with or endorsed by them.

Licensed under Apache-2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). If you use it, please credit Michael Malura. Built on [anvil](https://github.com/maluramichael/anvil).

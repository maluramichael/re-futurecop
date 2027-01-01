# Architecture

All documents: [README.md](README.md). Switches, script commands and settings: [switches.md](switches.md). Build and tests: [building.md](building.md).

A fan-made engine in C++17 with Direct3D 9 (on macOS and Linux the part it uses, over OpenGL), running from Windows XP on. It reads the files of the player's own copy. It takes no code from the original executable, has no hooks and loads no original DLL.

## Layers

Dependencies point downwards only. `tools/sauber.py` checks the order in `LAYERS`: `core`, `gfx`, `gfx_gl`, `data`, then `sim`, `hud` and `menu`, then `flow` and `platform`.

| Folder | Job | Depends on |
|---|---|---|
| `engine/core` | background mode, `futurecop.ini`, the Win32 names for all systems (`os.h`) | anvil |
| `engine/gfx` | picture in memory (XRGB, 32 bit), read and write BMP, free camera | `core` |
| `engine/gfx_gl` | the Direct3D 9 subset over OpenGL, not used on Windows | `core` |
| `engine/data` | find and check the game data; read mission files, terrain, models, actors, scripts, effects, speech; set up the scene | `gfx`, `core` |
| `engine/sim` | player, collision, chase camera, weapons, enemies, mission scripts, autopilot, in fixed steps | `data`, `gfx`, `core` |
| `engine/hud` | displays, radar and map as layers over the picture | `data`, `gfx` |
| `engine/menu` | main menu: state, hits, drawing | `data`, `core` |
| `engine/flow` | order of the screens (notice, films, menu, loading), saved game, head of the log | `menu`, `data`, `gfx`, `core` |
| `engine/platform` | window, input and key binding, drawing terrain and models, films, sound; `*_win32.cpp` and `*_dshow.cpp` on Windows, `*_sdl.cpp` and `*_ffmpeg.cpp` elsewhere ([macos.md](macos.md)) | `data`, `gfx`, `core`, key names of `sim` |
| `app` | `futurecop.exe`: command line, main loop, scripts, playing a mission (`mission.cpp`), video. `fcdump.exe`: list and unpack a mission file | `engine` |
| `launcher` | what the game adds to the launcher of anvil: controls, ini, game folder, art ([launcher.md](launcher.md)) | `engine`, anvil |
| `setup` | the installer ([installer.md](installer.md)) | `engine`, dialog helpers of `app` |
| `tests` | one program; cases with game data skip themselves without it | everything |

Code shared by all our fan engines comes as anvil at a fixed tag (`CMakeLists.txt`): log, background mode, scaling, performance display, test frame with memory limit and leak check.

## From the game files to the picture

1. `find_game_data` looks for `FCopLAPD\missions` (CD) or `missions` (installation) under the folder of the EXE or of `-data`, and checks the 16 mission files and their head `LRTC`.
2. `load_menu_art` reads `febmp.bin`. `Flow` decides which screen runs and puts its picture into an `Image` (640x480, films in their size). `Window` fits it into the window with `re::fit` and gives mouse and keys back in picture coordinates ([menue.md](menue.md)).
3. `load_mission` reads a mission file into resources by (type, number) and streams. An unknown chunk or a wrong size is an error with its offset, nothing is skipped ([formate.md](formate.md)). `fcdump.exe <file> [<folder>]` shows and unpacks it; the output is game data and belongs in `.local/`.
4. `build_terrain` turns `Cptc`, `Ctil` and `Cbmp` into triangle lists per texture page, opaque and half transparent. The unit is the cell: x east, y up, z north.
5. `parse_model` reads a `Cobj`, `load_actors` the `Cact` and `Csac`. `build_scene` places the actors on the ground, and `scene_mesh` makes triangle lists on the CPU: standing models once, moving ones, decals and effect faces every picture.
6. `TerrainView` draws both with the fixed function pipeline and a depth buffer, vertex colour with `MODULATE2X` as the original (0x80 is neutral).

Traps and oddities:

- The first mission has about 600000 terrain vertices. They have to go through the hardware vertex pipeline (on the CPU it cost 200 ms per picture), and `TerrainView` draws only the chunks of the map (`Terrain::chunks`) whose box is in view.
- Water, running and animated textures: `animate_terrain` rewrites only the texture coordinates and colours of the corners that move.
- Texture coordinates of models are texel edges (`floor(u)`), those of the terrain texel centres. The projection moves the picture by half a pixel, because Direct3D 9 puts the middle of pixel i at i and the original at i + 0.5: else the bright edge row of a texture shows above a seam.

## One simulation step

A mission runs in steps of 8/300 s and is drawn as often as possible. The loading picture stays at least 1.5 s. `Mission::step` (`app/mission.cpp`) goes in this order; an open map or a result screen holds everything.

1. Music (`mission_music.cpp` beside it, goes on behind a result screen) and radio messages (`sim/radio.cpp`).
2. Movers: lifts and gates (`sim/movers.cpp`).
3. Force fields (`sim/force_field.cpp`).
4. Player (`sim/player.cpp`).
5. Supply stations and pickups (`sim/supplies.cpp`).
6. Enemies move and shoot (`sim/enemies*.cpp`).
7. Combat: lock, weapons, shots, hits (`sim/combat.cpp`, rules in [kampf.md](kampf.md)).
8. Effects and sounds: `Combat` reports events, `Effects` (`sim/effects.cpp`, `sim/arcs.cpp`, `sim/showers.cpp`) makes particles, beams and sound starts; destroyed actors leave a wreck.
9. Scripts: `Triggers` (`sim/triggers.cpp`) with the stack machine `ScriptMachine` (`sim/script.cpp`). Loading conditions, trigger boxes, timers, damage, destruction and supply start scripts, which call radio messages and spawners and send messages to actors (`sim/messages.cpp`).
10. Camera (`sim/chase_camera.cpp`), then won, lost or restart.

What happens is printed (`trigger box ...`, `spawned actor ...`, `unhandled ...`).

## Rules

- Only `platform`, the drawing code of `gfx_gl` and the programs open a window. `sim`, `hud` and `menu` work without one.
- Code that has to build on macOS and Linux takes the Win32 types and calls from `engine/core/os.h`.
- Tests and script runs are unseen and silent (`FUTURECOP_BACKGROUND=1`). A test never opens a visible window.
- The behaviour of the original is the default or stays selectable.

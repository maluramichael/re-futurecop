# Switches, scripts and settings

All documents: [README.md](README.md). How the engine is built: [architecture.md](architecture.md).

Started without any switch, `futurecop.exe` opens the main menu and takes the game data from `data=` in `futurecop.ini`, else from its own folder. The command line goes before the ini file. An unknown switch or a bad value ends the program with code 2.

## Command line switches

| Switch | Effect |
|---|---|
| `-data <folder>` | folder with the game data |
| `-skipintro` | no legal notice, logo or intro film |
| `-controls modern\|original` | key layout |
| `-res <W>x<H>` | size of the window |
| `-fullscreen`, `-windowed` | borderless on the current monitor (Alt+Enter toggles), or in a window |
| `-integer` | scale by whole numbers only |
| `-borders blur\|black` | what fills the borders around the picture |
| `-cheats` | the menu behind F10 (`app/internal_menu.h`) gets a teleporter into every level |
| `-menukey <F1-F12>` | the key of that menu |
| `-background` | window off all screens, no focus, no sound, no message boxes |
| `-script <file>` | play the inputs in the file and end (implies `-background`), see [Script commands](#script-commands) |
| `-shot <file.bmp>` | write the first picture to a BMP and end (implies `-background`) |
| `-quit` | end after the first picture |
| `-level <file>` | developer: ground and actors of one mission file (M2C is the first) with a free camera |
| `-play` | developer, with `-level`: play that mission without the menu |
| `-weapons <gun> <heavy> <special>` | developer: the weapons of the player, each 0 to 4 in the order of the menu, goes before the choice in the menu |
| `-difficulty <0-2>` | developer: 0 hard, 1 normal, 2 easy, goes before the choice in the menu; without the menu the default is 1 ([kampf.md](kampf.md)) |
| `-opponent <0-9>` | developer, with `-play`: level of Sky Captain in Precinct Assault ([precinct-assault.md](precinct-assault.md)) |
| `-model <number>` | developer, with `-level`: only this model (`Cobj`) of the mission, Enter or space shows the next one |
| `-time <seconds>` | developer, with `-level`: the animations start this far in, for `-shot` and `-script` |
| `-camera <x,y,z,yaw,pitch[,fov]>` | where the free camera starts (cells, degrees); default above the middle of the map, vertical field of view 60 |
| `-showcase-record <file.mp4>` | the autopilot run as a video, see [Video of the autopilot](#video-of-the-autopilot) |
| `-showcase-speed <n>` | the video runs that much faster, 1 to 1000 |
| `-showcase-nomusic` | no background music in the video |

Free camera of `-level`: W A S D move, E and Q go up and down, arrows or a drag with the left button look around, Shift is faster, Escape ends. The output names the number of models and actors and counts the actors per class, unknown ones as `unknown`.

The launcher has no control for the tools of developers (`-level`, `-play`, `-difficulty`, `-opponent`, `-camera`, `-model`, `-time`, `-script`, `-shot`, `-quit`, `-showcase-*`). `re-futurecop-launcher.exe -set -<switch>=<value> -play` hands one to the game, `-set -<switch>` a switch without a value. The value goes as one argument, so `-weapons` with its three works only on `futurecop.exe`.

Unseen, the menu behind F10 stays shut, as nobody could close it. A test opens it with `FUTURECOP_MENU_TEST=1`.

## Script commands

One command per line. Empty lines and lines that begin with `#` are skipped. A script reads neither keyboard nor gamepad. Clicks and keys reach the program on Windows as the same window messages as those of a player. An unknown line or a command that fails ends the run with code 2.

Everywhere:

| Command | Effect |
|---|---|
| `wait <ms>` | wait |
| `heard <film> <seconds>` | at the start: wait until that film has played this much sound, or for the menu |
| `click <x> <y>` | click, in picture coordinates |
| `key <name>` | press and release; names: `escape`, `enter`, `space`, `tab`, `up`, `down`, `left`, `right`, `pageup`, `pagedown`, `f1` to `f12` |
| `keydown <name>`, `keyrepeat <name>`, `keyup <name>` | press, held, release |
| `shot <file.bmp>` | save a picture |
| `litshot <file.bmp>` | as `shot`, but wait for a picture that is not black |
| `mission` | through the menu: wait until the chosen mission runs |
| `won` | fail unless the mission is won |
| `quit` | end |
| `camera <x> <y> <z> <yaw> <pitch>` | with `-level`: move the free camera |

In a mission. `hold`, `drive`, `goto`, `kill`, `blast` and `clear` compute their steps at once, not in real time.

| Command | Effect |
|---|---|
| `hold <buttons> <steps>` | hold buttons for so many steps: `forward`, `back`, `left`, `right`, `jump`, `action`, `jinkleft`, `jinkright`, `transform`, `view`, `map`, `gun`, `heavy`, `special`, `target`, `none`, joined with `+` |
| `goto <x> <z>` | the autopilot walks and jumps there |
| `drive <x> <z>` | as a hover, straight on |
| `kill <actor>` | turn, lock on and fire until it is gone |
| `blast <actor>` | the same with the heavy weapon too |
| `clear <steps>` | fight until nobody is in sight for so long |
| `thrift` | from here on fire only with a clear line to the target |
| `save` | from here on keep the heavy weapon for `blast` |
| `cheat <digits>` | the cheat code of the original made of the digits 1 to 4, entered through F6, F1 to F4 and F5 |
| `tough` | a help: from here on no combat damage and no actor in the way |
| `boost` | power up all three weapons |
| `die` | armour to zero |
| `place <x> <z> [heading]` | put the player there, also where no way leads; heading 4096 per turn, 0 east, 1024 south |
| `radio <stream>` | ask for that radio message |
| `film <steps> <folder>` | from here on a picture every so many steps into the folder |
| `where` | print place, form, ammunition, camera, health, weapons and their power-up, shield, open map, radio message and target |

## Video of the autopilot

`-showcase-record` (`app/showcase.cpp`, needs `ffmpeg` in PATH) records the autopilot run: every mission with its route, weapons and difficulty (`app/stages.h`, the routes are inside the EXE), with `-level` only that map, with `-level` and `-script` the lines of that file. The engine draws 1920x1080 unseen at 30 pictures a second, a software mixer (`engine/platform/mixer.h`) delivers the sound without a sound device. The current step stands at the top right, a title card before every mission. Pictures are taken after the logic steps, so the run is the same as without recording. The sound is that of the missions, with `-showcase-nomusic` without their music. The video shows no films yet. Beside the video, `<name>.txt` holds length, speed, ending, the number of helps (`tough`) and the time marks of the missions.

## futurecop.ini

Outside background mode the program reads `futurecop.ini` beside the EXE and creates it with the defaults at the first start. In background mode only the command line counts, also for `-skipintro`; only `data` is read from the file, and it is not created.

| Key | Values (default first) |
|---|---|
| `data` | folder with the game data, empty: the folder of the EXE |
| `skip_intro` | 1, 0: legal notice, logo and intro film as in the original. Every switch also reads `yes`, `on`, `true` and `no`, `off`, `false` |
| `window` | `windowed`, `borderless` (an older `window` reads as `windowed`) |
| `width`, `height` | 0: the largest whole multiple of 640x480 that fits the screen |
| `integer_scale` | 0, 1 |
| `borders` | `blur`, `black` |
| `controls` | `modern`, `original`: with the keys of the original's `controls.txt`, if it lies beside `FCopLAPD.exe` |
| `key_forward` ... `key_map` | empty: as the layout, else [your own keys](#own-keys-and-gamepad-buttons) |
| `pad_forward` ... `pad_map` | empty: as the layout, else your own gamepad button |
| `menu_key` | `F10`, `F1` to `F12` |
| `cheats` | 0, 1: teleporter in that menu |
| `close_on_play` | 1, 0: the launcher closes when the game starts |
| `performance_display` | `off`, `small`, `detailed` |
| `performance_corner` | `top_right`, `top_left`, `bottom_left`, `bottom_right` |
| `master_volume` | 100, 0 to 100: everything but the clicks of the menu |
| `sfx_volume`, `music_volume`, `voice_volume`, `movie_volume` | 50, 0 to 100: effects, music, radio messages, films; 50 is the level the original starts with ([kampf.md](kampf.md#lautstärke)) |

### Own keys and gamepad buttons

The actions after `key_` and `pad_`: `forward`, `back`, `right`, `left`, `jump`, `action`, `jink_right`, `jink_left` (side step), `transform`, `view` (camera), `gun`, `heavy`, `special`, `target`, `map`.

- Keys: the names of the launcher, several with a comma, for example `key_jump=Space,K`. Letters, digits, `Shift`, `Ctrl`, `Alt`, `Enter`, `Tab`, `Up`, `PageDown`, `Num5`, `F7`, `Comma`; a key without a name by its Windows code, `0xE2`. Not Escape, F10 and F1 to F6.
- Gamepad, one button each: `A`, `B`, `X`, `Y`, `LB`, `RB`, `LT`, `RT`, `Back`, `Start`, `LS`, `RS` (press the stick), `Up`, `Down`, `Left`, `Right` (the d-pad). The left stick always moves.
- An action with a key of its own no longer reacts to the keys of the layout, and a key with an action of its own does nothing else.

On Windows the file is UTF-16 LE with a BOM: otherwise the profile functions write the ANSI code page and turn letters outside of it into question marks. An older ANSI file is rewritten with the same content when read (`engine/core/settings.cpp`).

The performance display (anvil `re/perf.h`, `engine/platform/window_performance.cpp`) is set in the ini, the launcher or the F10 menu, Ctrl+F11 goes on a level and the game does not see that press. It is drawn over the finished picture, is left out of captured pictures and is shut in background mode.

## Exit codes and environment

| Code | Meaning |
|---|---|
| 0 | fine |
| 1 | game data unusable |
| 2 | bad command line, or window, renderer, output or script failed |

`FUTURECOP_BACKGROUND=1` works like `-background`; messages then go to stderr and to the debugger output.

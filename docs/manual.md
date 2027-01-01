# Manual

re-futurecop is an unofficial fan-made engine for Future Cop: L.A.P.D. It brings no game files, you play with your own copy of the game.

## Setup

You need your own CD of the game, or an installation that contains `FCopLAPD\missions` and `FCopLAPD.exe` (the `Video` folder of the CD brings the films). re-futurecop runs on Windows XP SP3 and later with Direct3D 9. It is made with the English US CD, other releases are not tested.

1. Download `re-futurecop-setup.exe` from the [latest release](https://github.com/maluramichael/re-futurecop/releases/latest), or build it yourself ([building](building.md)).
2. Run it and choose the folder of your CD or installation. It installs for your user only, without admin rights, and changes nothing in the game folder. The exe files are not signed, so Windows SmartScreen warns before the first start ("More info", "Run anyway").
3. Start "re-futurecop" from the Start menu.

Uninstalling (Windows settings, Apps) keeps your settings and your saved game.

## Without installing

The [release](https://github.com/maluramichael/re-futurecop/releases/latest) also has `re-futurecop-<version>-portable.zip`. Unpack it anywhere you can write to, start `re-futurecop-launcher.exe` and choose the folder of your CD or installation. Settings, saved game and log stay in that folder, nothing is written to the registry and no admin rights are needed. To remove it, delete the folder. `futurecop.exe` also starts without the launcher, with `-data <folder>`; lying directly in the game folder it finds the data by itself.

## Installing without questions

On Windows the setup also runs without a window:

```
re-futurecop-setup.exe /S /game <game folder> [/desktop]
re-futurecop-setup.exe /S /uninstall
```

`/desktop` adds the desktop shortcut. The setup returns 0 when it worked, 3 if the folder has no game data and 1 otherwise; its log is `%TEMP%\re-futurecop-setup.log`. All switches: [installer.md](installer.md).

## macOS and Linux

There is no download and no installer for them: you build game and launcher from the source code. On macOS (Apple Silicon):

```
brew install cmake sdl2 ffmpeg
sh tools/build-mac.sh
.local/bin-mac/re-futurecop-launcher
```

On Linux, install the packages listed in [linux.md](linux.md), then:

```
sh tools/build-linux.sh
cp .local/bin-linux/futurecop .local/bin-linux/re-futurecop-launcher <game folder>/
<game folder>/re-futurecop-launcher
```

In the launcher choose the folder of your game data if it did not find it, then press Play. Without `ffmpeg` films are skipped. The Preferences button of the game only names `futurecop.ini`, there is no dialog. What was tried and what is open: [macos.md](macos.md), [linux.md](linux.md).

## Launcher

![The launcher](images/launcher.png)

The launcher finds out whether your game data is complete, holds every setting and starts the game. Mouse, keyboard and gamepad work.

Without the setup, `futurecop.exe` takes the game data from `-data <folder>`, from `data=` in `futurecop.ini` or from its own folder. All switches are listed in [switches.md](switches.md).

## In the game

The legal notice, logo and intro are skipped by default; the launcher or `skip_intro=0` in `futurecop.ini` shows them. Alt+Enter toggles borderless full screen, Esc or a click skips a film. The game is saved in `futurecop.sav` next to the program. Ctrl+F11 shows the frames per second, small, then detailed with frame times, then off again; the launcher and the F10 menu set the same and the corner. It is off by default and never part of screenshots or videos. In the main menu the button "map" switches between Crime War and Precinct Assault.

The weapons you have not unlocked yet can be tried with `futurecop.exe -level M2C -play -weapons 0 0 3` (here the shockwave). The hidden weapons of the missions, the secret map of Precinct Assault and the cheats of the PC version (F10 with F1 to F5) work as in the original.

**F10** opens a menu over the main menu or a level: the settings of the launcher, which count at once, and the game stands still meanwhile. F10 or Esc closes it. The key can be changed there or in the launcher (F1 to F12). The menu opens when the key comes up, so F10 held with F1 to F5 still types the cheats.

## The teleporter

Tick "Cheats" in the launcher (or set `cheats=1` in `futurecop.ini`, or start with `-cheats`), then press F10: the tab "Cheats" jumps into every level, with the weapons you carry, those of a new game or the hidden ones. A jump does not change your saved game.

## Controls

Modern keys by default. The launcher, the preferences, `controls=original` in `futurecop.ini` or `-controls original` give the keys the game shipped with, or your own from the original: its `controls.txt` is read from the game folder and never changed. A gamepad is read too, but has not been tried much. Every key and gamepad button can be changed: in the launcher under Controls, or while you play in the F10 menu on the page Controls. There Enter waits for the new key and Delete goes back to the layout.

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
| Settings and teleporter | F10 | F10 |

## When something goes wrong

`futurecop.ini` and `futurecop.log` go next to the program when that folder is writable. If it is read-only, they go in your user settings folder (`%APPDATA%\re-futurecop` on Windows, `~/Library/Application Support/re-futurecop` on macOS, or `$XDG_CONFIG_HOME/re-futurecop` / `~/.config/re-futurecop` on Linux). An existing `futurecop.ini` beside the program is still read; a settings file already in the user folder takes priority. The launcher names the log when the game exits with an error just after Play. The log starts anew each time, so copy it before you start again. It begins with the version, your system and the edition of your copy, names the pictures and films your copy does not have, and its last line says how far a failed start came. Attach it to a [bug report](https://github.com/maluramichael/re-futurecop/issues/new?template=3-bug.yml).

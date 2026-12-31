# Linux build (native, SDL2)

The engine, the launcher and the tests build natively on Linux with clang or gcc, SDL2 and OpenGL, without Wine. Linux uses the same POSIX and SDL2 parts as macOS ([macos.md](macos.md)). A Linux archive is attached to releases from the next version onward.

## Download and start

Download `re-futurecop-linux-x86_64.tar.gz` from the [latest release](https://github.com/maluramichael/re-futurecop/releases/latest) and unpack it to a folder you can write to. Copy the `FCopLAPD` and `Video` folders from your own game installation beside the programs, then start `./re-futurecop-launcher` and choose the game folder. You can also start the game directly with `./futurecop -data <game folder>`.

The archive needs a 64-bit system with glibc 2.28 or newer, X11 or Wayland, and a graphics driver with OpenGL 4.1. SDL2 is built into the programs. Keep the folder writable: `futurecop.ini`, `futurecop.sav` and `futurecop.log` are stored beside the programs. The Linux job builds the archive and starts it in a Debian 12 container without a game copy; it checks that the launcher and game start and that the game writes a picture using synthetic test data. Steam Deck has not been tested.

## Build and start

You need cmake 3.20 or newer, clang and the headers of SDL2 and OpenGL. The list of the CI for Ubuntu 24.04, with ffmpeg:

```
sudo apt-get install -y cmake clang libsdl2-dev libgl1-mesa-dev libfreetype-dev libfontconfig1-dev libpng-dev ffmpeg
```

`ffmpeg` in the `PATH` shows the films, without it they are skipped, and the test cases that play films fail.

```
sh tools/build-linux.sh                     # into .local/bin-linux
sh tools/build-linux.sh -t                  # and run all tests
sh tools/build-linux.sh -t launcher_        # only tests with that in their name
CC=gcc CXX=g++ sh tools/build-linux.sh      # with gcc; clang is the default
cp .local/bin-linux/futurecop .local/bin-linux/re-futurecop-launcher <game folder>/
<game folder>/re-futurecop-launcher         # the launcher, Play starts the game
```

The first configure loads anvil (shared code, fixed tag in `CMakeLists.txt`) from GitHub; `ANVIL_DIR=<checkout>` takes a local one.

**Game data:** the folder with `FCopLAPD/` and `Video/`, from your CD or installation. Keep the names spelled as they are on Windows (`FCopLAPD/missions/GlblData`): Linux tells upper from lower case. The tests look for `FUTURECOP_GAME_DIR`, then `.local/game` of the work tree and of the main one, then `~/Games/futurecop`.

## Launcher

`re-futurecop-launcher` is the launcher of Windows with the same pages and the same `futurecop.ini`. Without a chosen folder it takes the game data beside itself and starts the `futurecop` next to it. Browse opens the folder dialog of `zenity` or `kdialog`; without either, type the folder.

## What was tried

On Ubuntu 24.04 in WSL (x86_64, software OpenGL, no visible window): the launcher finds the data beside it, its Play starts the game with the chosen settings, and with the game data and `ffmpeg` all tests pass, the eight missions of the autopilot among them. Those missions and the matches of Precinct Assault run as on Windows, to the last bit of every position (compared every 25 steps). gcc 13 builds everything and passes the launcher tests.

Not tried: a real desktop with a graphics card, Wayland or X11 with a visible window, sound through speakers, a gamepad, the folder dialog, films on a real screen, Arch and other distributions (their gcc is newer and may find more).

## Open

- No setup or entry in the menu of the desktop.
- The Preferences button of the game only names `futurecop.ini`, there is no dialog.

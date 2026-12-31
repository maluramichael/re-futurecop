> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably all eight Crime War missions, plus Precinct Assault against Sky Captain. Our autopilot wins all eight, in missions 5 to 8 only with combat damage off. There is no two-player mode yet.
>
> **Testers and helpers wanted.** Do you remember how Future Cop felt? Play a mission next to the original and tell us what is off: the weight of the walker, the glide of the hover, speeds, armour and damage, enemies, or speech and texts of your copy. You need your copy of the game, no code. [How to help with testing](https://github.com/maluramichael/re-futurecop/blob/master/docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-futurecop).

re-futurecop 0.6.0 is a new engine for Future Cop: L.A.P.D. (1998) that uses the files from your own copy.

## New since 0.5.0

- Launcher and F10 menu: "Window mode" with window or borderless instead of the check for borderless full screen. Your
  settings are kept; an older `window=window` in `futurecop.ini` is now written as `window=windowed`.
- The launcher has a check "Close the launcher when the game starts", and the menu key is set by pressing it.
- Every mission and arena plays its music.
- Volume for effects, music, radio messages and films, in the launcher and in the F10 menu. They start at the level of
  the original, so the game is quieter than before.
- Gamepads are read through XInput on Windows. A and B skip the legal notice and the films, and the F10 menu works with
  the d-pad, A, B, LB and RB. An old gamepad or joystick without XInput is no longer read.
- Your own keys and gamepad buttons for every action, in the launcher and in the F10 menu. A change counts at once.
- The launcher has one check "Cheats" on page Game for the teleporter. The page with the developer switches is gone,
  and `launcher_args` in `futurecop.ini` is no longer read.
- With the original key layout the game takes over the keys you chose in the original (`controls.txt` in the game folder).
- The F10 menu has the tabs Game, Picture, Sound, Controls and Cheats. Keys and gamepad buttons are in Controls, the
  menu key is set by pressing it.

### Changes already in 0.5.0

Enemies drive and aim as in the original.

- Vehicles and soldiers on paths choose their way at every junction as the original does, so many now come after you.
- The walker leans its cockpit and arm guns toward the locked target. Vehicles, turrets and enemy shots aim at the
  same points as in the original.
- Shots hit what the original hits: the shapes of turrets, vehicles, soldiers, props, the walker and the hover. They
  stop right at a wall, pass under raised floors and can hit more than one thing at once.
- Shiny faces mirror their surroundings, so the dome of the giant tank and the walker's canopy are no longer see-through.
- Closer to the original: the flash of the mini-gun, the kick of the arm on heavy shots, glows, flames and the
  concussion beam. The pilot is seen only when the walker dies and throws him out.
- Ctrl+F11 shows the frames per second.
- `futurecop.log` next to `futurecop.exe` names version, system, edition and how far a start came. Attach it to a
  [bug report](https://github.com/maluramichael/re-futurecop/issues/new?template=3-bug.yml).
- A copy without films or loading pictures now starts, the game leaves them out.
- The launcher now also builds on Linux and macOS. There you still build the game from the source, there is no
  download yet.

### Crime War and Precinct Assault

- All eight Crime War missions can be played from start to end, with radio messages, bosses, briefing films and
  credits.
- Precinct Assault is in the main menu: the "map" button switches to it. Sky Captain flies, shoots and buys units at
  his ten levels, a match runs to the result screen, and Bug Hunt opens once the other five maps are beaten.
- F10 opens a menu in the main menu or in a level, with the settings of the launcher. With "Cheats" ticked
  in the launcher it also jumps into every level.
## Not there yet

Two players and network games. Some shots and effects are still drawn as plain shapes.
Gamepad support has had little testing.

## What you need

- Your own CD or installation of Future Cop: L.A.P.D. No game files are included.
- Needs Windows XP SP3 or later with Direct3D 9 and works on 64 bit Windows 10 and 11. A real XP machine is not tested.
- Only the English US CD has been tried. Other languages, the budget release and patched or unpatched copies are not
  tried.
## Install

- `re-futurecop-setup.exe` installs for your user without admin rights. It asks where your copy of the game is and leaves it as it is.
- The exe files are not signed, so Windows SmartScreen warns before the first start ("More info", "Run anyway").

## Portable

- `re-futurecop-<version>-portable.zip` is the same game without the installer: unpack it anywhere you can write to and start `re-futurecop-launcher.exe`. Settings and saved game stay in that folder, nothing goes into the registry.

All the games we are rebuilding are listed at [games.devnetik.de](https://games.devnetik.de).

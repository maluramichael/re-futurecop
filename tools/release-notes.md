> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably all eight Crime War missions, plus Precinct Assault against Sky Captain. Our autopilot wins all eight, in missions 5 to 8 only with combat damage off. There is no music yet, and no two-player mode.
>
> **Testers and helpers wanted.** Do you remember how Future Cop felt? Play a mission next to the original and tell us what is off: the weight of the walker, the glide of the hover, speeds, armour and damage, enemies, or speech and texts of your copy. You need your copy of the game, no code. [How to help with testing](https://github.com/maluramichael/re-futurecop/blob/master/docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-futurecop).

All the games we are rebuilding: [games.devnetik.de](https://games.devnetik.de)

The whole Crime War, and Precinct Assault from the main menu.

- All eight Crime War missions can be played from start to end, with radio messages, bosses, briefing films and
  credits. 0.3.0 stopped after mission 4.
- Precinct Assault is in the main menu: the "map" button switches to it. Sky Captain flies, shoots and buys units at
  his ten levels, a match runs to the result screen, and Bug Hunt opens once the other five maps are beaten.
- F10 opens a menu in the main menu or in a level, with the settings of the launcher. They count at once. With
  "Teleporter for testers" ticked in the launcher it also jumps into every level.
- The three hidden weapons (Riot Shield, K-9 Drone, Grenade Launcher) can be found, and the cheats of the PC version
  work (F10 with F1 to F5).
- The difficulty of the menu now changes the missions: scripts, ammunition, armour, falls and water.
- Enemies fire more like the original: their guns only fire into their sector, shots start at the muzzle, and a
  blocked shot waits before the next try.
- Enemies and vehicles are solid: you no longer walk through them, and drivers push you aside.
- Aircraft of the campaign fly.
- More of the original's effects: debris made of the pieces of what broke, muzzle rings, smoke trails, flames, ground
  shadows, discs and rings of light.
- Not there yet: music, two players and network games. Some shots and effects are still drawn as plain shapes. A
  gamepad is read but has hardly been tried.
- `re-futurecop-setup.exe` installs for your user, without admin rights. It asks for your own CD or installation of
  Future Cop: L.A.P.D. and changes nothing there. No game files are included.
- Needs Windows XP SP3 or later with Direct3D 9 and works on 64 bit Windows 10 and 11. A real XP machine is not tested.
- Only the English US CD has been tried. Other languages, the budget release and patched or unpatched copies are not
  tried. A copy without films or loading pictures starts, the game leaves them out.
- `futurecop.log` next to `futurecop.exe` names version, system, edition and how far a start came. Attach it to a
  [bug report](https://github.com/maluramichael/re-futurecop/issues/new?template=3-bug.yml).
- On Linux and macOS you build the game yourself from the source, there is no download yet.
- The exe files are not signed, so Windows SmartScreen warns before the first start ("More info", "Run anyway").

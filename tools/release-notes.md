Mission music now plays from your own copy in every Crime War mission and Precinct Assault arena. You can set the volume and remap your controls in the launcher or in the F10 menu while you play.

> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably all eight Crime War missions, plus Precinct Assault against Sky Captain. Our autopilot wins all eight, in missions 5 to 8 only with combat damage off. There is no two-player mode yet.
>
> **Testers and helpers wanted.** Do you remember how Future Cop felt? Play a mission next to the original and tell us what is off: the weight of the walker, the glide of the hover, speeds, armour and damage, enemies, or speech and texts of your copy. You need your copy of the game, no code. [How to help with testing](https://github.com/maluramichael/re-futurecop/blob/master/docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-futurecop).

All the games we write fan engines for: [games.devnetik.de](https://games.devnetik.de)

## Sound and controls

- Each stage's music runs at the original rate and loops where the original does. In the Sound tab, you can set the
  overall volume and adjust effects, music, radio and films separately. The four channels start at the original level.
  Windows now mixes all sound through one device with a 50 ms buffer.
- Gamepads use XInput on Windows and SDL on Linux and macOS. A and B skip the legal notice and films. Use the d-pad,
  A, B, LB and RB in the F10 menu. Windows controllers need XInput.
- Bind keys and a gamepad button for each action under Controls or in `futurecop.ini`. Changes in the F10 menu apply
  immediately. Select the Original layout to import your keys and buttons from `controls.txt` in your game folder.
  To change the F10 menu key, select its field and press the new key.

## What changed on screen

- A win in Crime War shows its final radio picture. If the walker dies, the mission restarts after about three seconds.
- The radar, map markers and map overview match more closely in the first two missions. The radar's north tick
  disappears when you face along an axis, as in the PC software renderer.
- Picture settings include Window and Borderless modes. Whole-number scaling now draws even pixels on NVIDIA cards.
- In the launcher, **Close the launcher when the game starts** controls what happens after Play. Enable **Cheats** on
  the Game tab to use the F10 teleporter. The launcher no longer reads `launcher_args`.
- If the program folder is read-only, settings and the startup log go into a writable user folder. If Play fails
  right away, the launcher shows the path to the log.

**The game**

- All eight Crime War missions can be played from start to end, with radio messages, bosses, briefing films and
  credits.
- Precinct Assault is in the main menu: the "map" button switches to it. Sky Captain flies, shoots and buys units at
  his ten levels, a match runs to the result screen, and Bug Hunt opens once the other five maps are beaten.
- F10 opens a menu in the main menu or in a level, with the settings of the launcher. With "Cheats" ticked
  in the launcher it also jumps into every level.
- Not there yet: two players and network games. Some shots and effects are still drawn as plain shapes. A
  gamepad is read but has hardly been tried.

**Install**

- `re-futurecop-setup.exe` installs for your user, without admin rights. It asks for your own CD or installation of
  Future Cop: L.A.P.D. and changes nothing there. No game files are included.
- Needs Windows XP SP3 or later with Direct3D 9 and works on 64 bit Windows 10 and 11. A real XP machine is not tested.
- Only the English US CD has been tried. Other languages, the budget release and patched or unpatched copies are not
  tried.
- The exe files are not signed, so Windows SmartScreen warns before the first start ("More info", "Run anyway").

## Other downloads

- **Windows portable**. Unpack `re-futurecop-0.6.0-portable.zip` to a folder you can write to, start
  `re-futurecop-launcher.exe` and select your game folder. Settings and saved games stay with the program in a writable folder.
- **Linux x86-64**. Unpack `re-futurecop-linux-x86_64.tar.gz` and start `./re-futurecop-launcher`. The archive
  starts on Debian 12. See the [Linux setup guide](https://github.com/maluramichael/re-futurecop/blob/master/docs/linux.md).

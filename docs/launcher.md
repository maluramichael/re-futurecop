# Launcher

`re-futurecop-launcher.exe` (without `.exe` on macOS and Linux) is the launcher of [anvil](https://github.com/maluramichael/anvil) with the controls of Future Cop. Only what this game adds is in this repository: `launcher/`. It shows what `futurecop.ini` beside the program says, writes back only what was changed (comments and unknown keys stay) and starts `futurecop` beside it with **Play**. The keys of the file are described in [switches.md](switches.md).

## Game folder

The field at the frame of the window (`game_dir`, ini `data`, switch `-data`) takes the CD or an installation. The launcher keeps the stored folder if it passes the check, else it tries its own folder. If that is the folder of the program, `data=` is written empty, so the program can be moved.

The check is the one of the engine (`engine/data/game_data.cpp`): `FCopLAPD\missions` in the folder, or `missions` directly, with all 16 mission files, none missing, damaged or from the big-endian `MISSIONS` folder of the CD. **Play** works only when it passes, else the reason stands at the field.

## Pages

A dash means there is none. A switch in the table is the one of `futurecop.exe`.

### Game

| Control | Id | ini key | Switch | Notes |
|---|---|---|---|---|
| Skip the intro | `skip_intro` | `skip_intro` | `-skipintro` | On. The legal notice, logo and intro |
| Cheats | `cheats` | `cheats` | `-cheats` | Off. Adds the Cheats tab, with the teleporter, to the F10 menu |
| Close the launcher when the game starts | `close_on_play` | `close_on_play` | - | On. Only the launcher reads it |

### Picture

| Control | Id | ini key | Switch | Notes |
|---|---|---|---|---|
| Window size | `window_size` | `width`, `height` | `-res` | Automatic (0x0): the largest whole multiple of 640x480 that fits the screen. Listed up to 1920 x 1440, another size can be typed |
| Window mode | `window` | `window` | `-windowed`, `-fullscreen` | Window or Borderless. Alt+Enter switches it in the game |
| Sharp pixels | `integer_scale` | `integer_scale` | `-integer` | Off. Scales by whole numbers only |
| Borders | `borders` | `borders` | `-borders` | Blurred or Black, what fills the screen beside the picture |
| Performance display | `performance_display` | `performance_display` | - | Off, Small or Detailed. Ctrl+F11 in the game |
| Corner of the display | `performance_corner` | `performance_corner` | - | Greyed out while the display is off |

### Sound

Sliders from 0 to 100 in steps of 5. None has a switch.

| Control | Id and ini key | Default |
|---|---|---|
| Volume (everything, the clicks of the menu stay as they are) | `master_volume` | 100 |
| Effects (50 is the level the original starts with, for music, radio and films too) | `sfx_volume` | 50 |
| Music | `music_volume` | 50 |
| Voices (radio) | `voice_volume` | 50 |
| Films | `movie_volume` | 50 |

### Controls

| Control | Id | ini key | Switch | Notes |
|---|---|---|---|---|
| Key layout | `controls` | `controls` | `-controls` | Modern (W A S D) or Original (number pad) |
| Menu key | `menu_key` | `menu_key` | `-menukey` | The F10 menu, F1 to F12. F10 held with F1 to F5 types the cheats of the original |

Below them are two groups with one row per action. An empty row means: as the layout. The id of each row is its ini key, none has a switch.

- **Your own keys:** several per action. Escape, F1 to F6 and F10 cannot be used.
- **Your own gamepad buttons:** A, B, X, Y, LB, RB, LT, RT, Back, Start, LS, RS or the d-pad.

| Action | Key | Gamepad button |
|---|---|---|
| Forward | `key_forward` | `pad_forward` |
| Back | `key_back` | `pad_back` |
| Turn right | `key_right` | `pad_right` |
| Turn left | `key_left` | `pad_left` |
| Jump, brake | `key_jump` | `pad_jump` |
| Action | `key_action` | `pad_action` |
| Side step right | `key_jink_right` | `pad_jink_right` |
| Side step left | `key_jink_left` | `pad_jink_left` |
| Transform | `key_transform` | `pad_transform` |
| Camera | `key_view` | `pad_view` |
| Gun | `key_gun` | `pad_gun` |
| Heavy weapon | `key_heavy` | `pad_heavy` |
| Special weapon | `key_special` | `pad_special` |
| Change target | `key_target` | `pad_target` |
| Map | `key_map` | `pad_map` |

## Pictures

The pictures in `launcher/art/` are composed from the art of the game, nothing is drawn or generated: `title.png` fills the start page, `lettering.png` lies on it, `spine.png` is the DVD spine beside the settings pages, `icon.png` is the icon. They are built into the program and need no game data.

## Without a mouse

`-data <folder>`, `-ini <file>`, `-set <id>=<value>`, `-save`, `-play`, `-tab <page or number>`, `-shot <png>`, `-quit`, `-background`, `-size WxH`, `-scale N`. `-set -<switch>=<value>` hands a developer switch on to the engine.

The engine reads `futurecop.ini` itself, so that the Preferences of the running game keep counting. An unseen run of the engine takes only `data` from the file, so an unseen launcher (`-background`) hands the settings on as switches. Without `-ini` it reads and writes no settings.

Every switch of the engine and every key of the ini has a control, apart from the developer tools and `-background`. The tests `launcher_every_switch_has_a_control` and `launcher_every_key_of_the_ini_has_a_control` hold this.

## Preferences in the game

"Preferences" in the main menu is a small Windows dialog of the engine (`app/settings_dialog.cpp`), not the launcher. Opened from the game, the key layout counts from the next mission, the data folder and the window settings from the next start.

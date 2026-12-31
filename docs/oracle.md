# Oracle: running the original unattended

`tools/oracle/` runs your own copy of the original unseen and unheard on your own machine and records what it draws and what the walker and camera do, step by step. Engine behaviour is checked against these recordings. Nothing is read from the screen, the game folder is not changed, and no game file or recording goes into the repo.

## Requirements

- Windows, Visual Studio 2022 with C++ (builds the 32-bit stand-in DLL), [uv](https://docs.astral.sh/uv/).
- The game data in `.local/game` (the folder that holds `FCopLAPD/`). A linked worktree uses the data of the main work tree.
- `FCopLAPD.exe` of the CD of 1998-10-29 (SHA256 `2dcdd1e78b99947d125712e1a159548e6f5f3929020c29af9e156314ed1c7e5e`). The addresses in `ddraw.cpp` belong to this build, `run.py` refuses any other.

## Run

```sh
uv run --no-project python -I tools/oracle/run.py tools/oracle/scenarios/menu.txt
uv run --no-project python -I tools/oracle/run.py --seconds 60 "wait 8000;shot menu"
```

| Option | Effect |
|---|---|
| `--game <folder>` | folder with `FCopLAPD/` (default `.local/game`) |
| `--work <folder>` | copy of the game, the DLL and the runs (default `.local/oracle`) |
| `--seconds <n>` | time limit, then the game is ended (default 280) |

Every run gets its own folder `<work>/runs/<name>-<time>/`. The exit code is that of the game: 0 the script ran to its end, 1 time limit, 3 too many message boxes, 4 `lock` without a loaded mission (tried five times).

## Parts

| File | Job |
|---|---|
| `tools/oracle/run.py` | builds the DLL, copies the game, starts it on its own desktop under `tools/guard.py` with a time limit and below normal priority, waits while another `FCopLAPD.exe` runs (two at once hang while loading) |
| `tools/oracle/ddraw.cpp`, `ddraw.def` | stand-in `ddraw.dll` beside the exe: DirectDraw in memory, inputs, clock, recording |
| `tools/oracle/scenarios/` | scripts as text files |

The DLL keeps the game on one processor core. On several cores of a busy machine about every third start never finished loading a mission, on one core none of eleven did. Assumed cause: the file reader (`0x415f30`) is a thread that shares its state with the game without a lock.

The DLL patches the import table of the exe: no sound (`PlaySound`, DirectSound), no DirectShow, no message boxes, no cursor capture, no registry writes. The disc question (CD drive with the label of the disc) is answered in the process, because the run plays from a copy of the files of your own disc.

## Scripts

One step per line, `#` starts a comment. On the command line the steps are separated by `;`.

| Step | Effect |
|---|---|
| `wait <ms>` | real time passes |
| `shot <name>` | writes `<name>-<n>.bmp` for every surface of 640x480 or more |
| `click <x> <y>` | left click by window message |
| `mission <n>` | START loads mission n (1 to 8), also a locked one; before the click on START. The win of mission 7 goes on to its second part |
| `message <n>` | the first radio message of the mission is this one instead, so that its picture shows; before the click on START |
| `weapons <gun> <heavy> <special>` | the weapons of the next mission, 0 to 4 in the order of the menu, also locked ones; before the click on START |
| `key <vk>` | key by window message (virtual-key code, decimal) |
| `lock` | from here on the game runs in steps, see below; needs a loaded mission, whose file and walker it writes to `oracle.log`. Once more after a change of the part it checks that the new one is there |
| `lock early` | the same right after the click on START, without waiting for the mission: the next `run` begins with its very first step |
| `run <n> [vk ...]` | n simulation steps with these keys held; loading screens do not count, so a run over a change of the part ends in the new one |
| `place <x> <z> <heading> [<height>]` | moves the walker and stops it, without a height it keeps its own; original units, heading 4096 a turn. Far away give it twice with a few steps between, a lift or bridge there is only switched on once the walker is near |
| `onto <actor> <dx> <dz>` | moves the walker to where that actor is now, plus the offset in original units |
| `actors <name>` | writes `<name>.csv`: every actor of the active list with class, health, flags, radar byte and position |
| `combat` | from the next step on, hit points of vehicles, turrets and aircraft to `combat.csv` (vehicles also their place every 25 steps) and every shot of an actor to `shots.csv` |
| `mute <class> <team>` | after `combat`: actors of this class and team no longer fire |
| `peek <actor> <offset> <count> [<skip>]` | writes that many bytes of the actor's object, from the hex offset on, to `oracle.log`; skip passes over that many actors of the number (a turret is its base, then its gun) |
| `middle <actor>` | writes to `oracle.log` what the walker is locked on to, and every actor of that number with class, flags, place, the middle it is aimed at (+0x5c) and heading |
| `variable <n> <value>` | sets a variable of the mission scripts (0 to 56) |
| `countdown <ticks>` | sets the countdown that ends the mission, in 1/300 s |
| `glows` | from the next step on, every point of every glow (class 87) to `glows.csv`: place, velocity, size, colour stage, colour |
| `showers` | from the next step on, every point of every shower (class 94) to `showers.csv`: place of the actor, place from there, speed, life, size, colour |
| `fragments` | from the next step on, every limb of a model that flies apart (class 90 with flag `0x10`) to `fragments.csv`: place, speed, turn, fall, spin and the faces that show |
| `corners` | writes the four corners of the walker's body to `oracle.log` |
| `watch <actor> ...` | from the next step on, speed, target speed, brake timer and way of these actors to `actors.csv`, every call of the braking routine to `brakes.csv` |
| `ahead <actor> <forward> <side> [<other>]` | moves the walker, or the other actor, to that far in front of the actor and to its right, original units, at its height |
| `set <actor> <offset> <bytes> <value> [<skip>]` | writes 1, 2 or 4 bytes into the actor's object at the hex offset; skip passes over that many actors of the number, for the player the first is its upper body and the second the walker |
| `floors` | writes to `oracle.log` the walker's place, the actor that carries it, how high it floats over its floor (0 as walker, 4096 as hover) and every actor on the program's floor list with transform and model boxes |

| Scenario | What it does |
|---|---|
| `menu.txt` | pictures of the first menu, normal and hard |
| `jump.txt` | mission 1: jumps from standing and running |
| `mission_end.txt` | mission 1: the picture of the last radio message, the restart after a death, the win ([menue.md](menue.md)) |
| `eject.txt` | mission 1: the walker stands, then it is killed and its pilot flies out |
| `transform.txt` | mission 1: seven transforms between walker and hover |
| `cross.txt`, `zone.txt` | mission 1: the walker crosses camera trigger boxes |
| `zuma.txt` | mission 2: pictures of six spots, then the pull of the magnet |
| `tanks.txt` | Precinct Assault on `ConFt`: eight bought tanks against the turrets of the blue base |
| `radar.txt`, `radar_zuma.txt` | mission 1 and 2: radar and map screen at the start, at a station, in the arena and at the tank, with the actor lists ([anzeige.md](anzeige.md)) |
| `spawners.txt` | mission 2 from its first step on: when each spawner makes its actors, at the start and in the magnet arena ([kampf/gegner.md](kampf/gegner.md)) |
| `lock.txt` | mission 2 from its first step on: what the walker locks on to at the start and at the gate ([kampf/waffen.md](kampf/waffen.md)) |
| `idol.txt` | mission 3: the idol 346 from south of it, its place, turn, frame and three pictures ([kampf/einsaetze.md](kampf/einsaetze.md)) |
| `venice.txt` | mission 4: the electric fence, the drawbridge up and down, the walker on the submarine |
| `venice_floors.txt`, `park_floors.txt` | mission 4 and 1: the walker on lifts, a lowered drawbridge, walkways and the submarine, with `floors` at each ([kampf/floors.md](kampf/floors.md)) |
| `hell.txt` | mission 5: pictures of three spots, then the walker shoots in the warden's yard |
| `studio.txt` | mission 6: teleporter 31 and switch 81 with their white flash |
| `spaceport.txt` | mission 7: the start and the switch yard of the first part, then the second part from its first step on: the start, the floor list and the lock that fills with water |
| `brake.txt` | mission 2: highway cars brake for each other, for a prop put in front of them and for the walker |
| `hunters.txt` | mission 1: which way four vehicles take at the junctions of net 18, with and without the chance to take any ([kampf/gegner.md](kampf/gegner.md)) |
| `torn.txt` | mission 1: the walker runs over a soldier, his limbs and pictures of them ([kampf/effekte.md](kampf/effekte.md)) |
| `beach.txt` | mission 8: the start, the pit of the barrels and the yard of the computer |

In the menu the screen is `<name>-0.bmp`, in a mission the one with the highest number. Keys held by `run` are those of the first key layout of the game, listed as "original" in [steuerung.md](steuerung.md).

## Steps and recordings

After `lock`, `QueryPerformanceCounter` advances only when a picture is presented, by 8 ticks of 1/300 s: one picture is exactly one simulation step, on any machine. `GetAsyncKeyState` returns what the script holds. After the last step of a `run` the game is held until the next line is there, so new keys count from the very next step.

| File | Content |
|---|---|
| `trace.csv` | one row per step: walker position, heading, speed, jump and animation state, camera position and angles, model centre, camera preset and mode |
| `soldiers.csv` | one row per step and foot soldier (classes 26 and 27): object address, actor number, health, position, flags, mode, animation track and frame |
| `spawners.csv` | every spawner at the first step and again whenever it made or lost an actor or was switched: ticks until its next one, how many live and how many are left (-1 without end) |
| `boxes.txt` | the trigger boxes of the loaded mission |
| `combat.csv`, `shots.csv` | the step `combat`; a turret is two actors, its gun and its base |
| `actors.csv`, `brakes.csv` | the actors of `watch`, step by step, and their braking |
| `oracle.log` | what the DLL did, files the game opened, crashes, every change of the game's state (4 plays, 2 loads, 11 is over, 13 result screen) with script variables 16 and 17 (equal at 11: won), every radio message as it is queued and every change of the walker's lock (`target`, with the level time: 8 a step, 0 in the first one) |

Positions in the original are x south, z east. The engine's are x = z / 8192 and z = -x / 8192.

## Comparing with the engine

Play the same key sequence through the engine (a temporary test that writes one row per step) and lay the rows side by side: the first differing step shows where a rule is missing.

- After a `place`, take position and heading from the trace only at the first key press: the original checks the way from the old position and pushes the walker back.
- Cut positions the way the original does (speed >> 8), otherwise wall contacts tip over by one step.
- The original tests who is in whose way only within about 20 cells around the view: keep the walker near what is recorded.
- A walker moved over a wall is pushed back to it: the highway of mission 2 cannot be reached.

## Limits

- Without sound the original loads only the first radio message of a mission. All later ones wait, their pictures never show (`message` puts another one first).
- The stand-in replaces DirectDraw only, there is no Direct3D.

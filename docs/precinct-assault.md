# Precinct Assault: rules as the data and the program have them

What the guides say about this mode is in `spielablauf.md`, section 3. This page is what the engine is built on.

- **Proven:** `tests/test_precinct.cpp` runs the scripts of all six maps and checks the result, `tests/test_mission.cpp` wins and loses a match on each of the five open maps, `tests/test_menu.cpp` raises the beaten level, `tests/test_opponent.cpp` checks the decisions of the opponent in scenes made for it.
- **Read from the program:** read in the original, not measured in the running game.
- **Assumed:** marked as such.

Both sides fight, bases and outposts make units, the walker comes back and a match can be won and lost, from the menu to the result screen. The opponent (Sky Captain) plays at its ten levels. The gaps are listed at the end.

In the menu the button "map" switches to Precinct Assault, the arrows below Sky Captain pick a level up to the next one not beaten yet. A developer starts a match with `futurecop.exe -level ConFt -play -opponent 0` (0 to 9, the game calls them levels 1 to 10).

## Maps

| File | Map | Why |
|---|---|---|
| `ConFt` | Urban Jungle | its intro film is `po_jungle` |
| `HK` | Hollywood Keys | bases on the water, its files are named `hk` |
| `OVMP` | Venice Beach | built from the parts of mission 4 (`OV`) |
| `JOKE` | Bug Hunt | seen: loading picture with a butterfly net, caterpillars and butterflies in the film |
| `Slim` | Proving Grounds | same size and same start as `JOKE`, which is a rework of it. Skulls on the red side, green fog in the film |
| `Mp` | La Cantina | seen: the menu button that loads it is labelled with that name in the picture file |

## The scripts keep the score

Points, prices, limits, outposts, announcer and the end are script code in the mission files. The program adds neutral turrets, the opponent and the statistics. In each pair the first variable is the player's (red, team 1), the second the opponent's (blue, team 2).

| Variable | Content | Source |
|---|---|---|
| 3 | number of players, 1 in every mission (`formate.md`) | proven by the load conditions |
| 16, 17 | reached, goal: against the opponent unequal means the player won, see "End" | proven, the reading read from the program |
| 19 | level of the opponent, 0 to 9 | proven by the load conditions |
| 25, 26 | points | proven |
| 27, 29 | living tanks | proven |
| 28, 30 | living choppers | proven |
| 31, 32 | points earned, for the result screen | proven, use read from the program |
| 33, 34 | outposts taken | scripts |
| 39 | what the opponent is up to: 0 free, 1 attack, 2 defence | program |
| 40 to 43 | who owns the four outposts: 0 nobody, 1 red, 2 blue | scripts and program |
| 44 to 55 | orders of the opponent, see below | scripts and program |
| 56 | event the opponent comments on, 1 to 9 | scripts and program |

The load action of the opponent sets 40 to 43 to 1 to 4 in some order, which would give two outposts away, and 17 to 1. The program clears 40 to 43 when it creates the opponent, which is after the load action (read from the program).

## Prices, points and limits (proven)

| What | Price | Points for the other side when destroyed | At once |
|---|---|---|---|
| Hover tank, jet chopper from the base | 1 | 1 | 20 of each kind per side |
| Hover tank, jet chopper from an outpost | 2 | 1 | the same 20 |
| Dreadnought, flying fortress | 50 | 5 | 1 |
| Outpost | 30 | | 4 per map |
| Base turret | | 1 | |
| Walker or Sky Captain | loses up to 10, never below zero | 10 | |

- The generators are trigger boxes (class 95, base) and contact triggers (class 14) that wait for the action key. The two for 50 points stay switched off until a side first has 50.
- An outpost starts with a neutral contact trigger. It hands the 30 points over to the tank generator of the side that used it. That one brings the chopper generator, swaps two neutral turrets for turrets of that side and colours the marks on map and radar.
- **End:** a tank or dreadnought steps into the box in the middle of the other base. Then the countdown runs for 1750 ticks (5.8 s). The script of the red base sets 16 to 1. Variable 23 is 1 in this mode: the program then shows the result screen of the two sides, which reads 16 against 17 the other way round than the campaign. The load action of the opponent has set 17 to 1, so reaching the blue base (16 stays 0) wins and raises the level, reaching the red base loses. Read from the program.
- A generator works while the walker is in its box and the action key goes down: one press, one unit.
- Vehicles do not wait for the walker, they drive into it and push it aside (`kampf.md`).
- **Tested** on `ConFt` without an opponent: `precinct_bought_units_and_an_outpost_win_confluence` buys a chopper and tanks, claims an outpost, buys the dreadnought and the fortress and wins. The test hands over the points for outpost and big units, everything is bought with inputs. `precinct_blue_tanks_in_the_red_base_lose_confluence` orders blue tanks through flag 12 and loses.
- The eight turrets before a base stop a lone line of tanks, in the original too (below). Without an opponent it took the dreadnought to get through.

## Tanks against the base turrets (measured in the original, FUT-6103)

Two runs of the original in the oracle (`tools/oracle/scenarios/tanks.txt`, level 1 on `ConFt`): eight tanks bought at the own base, everybody but the tanks and the class 8 turrets silenced. The engine was run the same way without an opponent.

| | Original | Engine |
|---|---|---|
| Hit points tank, base turret | 150, 500 (destroyed below zero) | the same |
| Damage a shot | turret 100, tank 50 | the same |
| Steps between two shots | turret 76 (2 s), tank 38 (1 s) | the same |
| Who the turrets shoot | the tanks, from within 12 cells | the same |
| Where the line of tanks stands | east 103.6, north -158 | east 103.9, north -158 |
| Result | all eight tanks destroyed, each by two hits, one turret destroyed (both runs) | all eight destroyed, two turrets destroyed |

The one more turret of the engine is no difference in the fire: in the original the silenced opponent's choppers and the neutral turrets it had taken stood there too and drew 48 of the tanks' 60 shots in one run and 47 of 64 in the other. The turrets fired 37 and 33 shots, the tanks took 16 hits in both.

## Timings

From the spawner records, in ticks of 1/300 s. `tests/test_supplies.cpp` proves the 50 s, the rest is read from the files.

| What | Ticks | Seconds |
|---|---|---|
| Neutral turret, turret of an outpost grows back | 7500 | 25 |
| Base turret grows back | 11250 | 37.5 |
| Ammunition and armour | 15000 | 50 |
| Boosts, stealth | 30000 | 100 |
| Tanks of one generator, one after the other (`ConFt`) | about 1000 | 3.3 |

Tanks queue: buying raises a flag, a timer takes one tank per round. Choppers of the player come at once.

## Neutral turrets (class 36, read from the program)

- The player takes one with the action key. Tanks (class 5) and Sky Captain take it by coming near. The distance is field 58 plus two cells plus the radius of who takes it.
- Taking one gives a point, destroying one that is taken gives a point to the other side. The program does this, no script. Its use script (slot 2) runs for who took it.
- A taken turret changes its team, its colour, its radar colour and whom it shoots at. It grows back neutral. The fields are in `formate.md`.
- Nobody can lock on to a neutral one. It still takes damage from shots that hit it, destroying it then is worth nothing.
- The program tells the opponent what to comment on in variable 56: 6 he took one, 7 he broke a taken one, 8 the player got the point.
- **Tested:** `tests/test_sides.cpp` in scenes made for it. `the_player_takes_a_neutral_turret_that_shoots_at_blue` walks to turret 46 of `ConFt` with inputs only and takes it, then it hurts a turret of the blue base.

## Aircraft (class 9, read from the program)

Jet choppers and the flying fortress. The campaign has the same class, the rules of its flight are in `kampf.md` ("Flugzeuge (9)"). The record names speed, turn rate, the heights over the ground it keeps (least, wanted, most), how far around its start it roams, how long it chases and roams, and whom it goes for (`formate.md`).

- It looks around every 3 to 5 s. While it chases it flies at what it saw, flees for half a second when it is too near, and gives up when it gets too far from home. In between it flies to random points around home.
- It shoots only while it chases, and only ahead.
- Shot down, 10 of 16 fall to the ground first, Sky Captain always. The explosion, the points and the removal script come when it hits the ground (`kampf/gegner.md`, "Absturz").
- **Simplified:** no speed lost in a bank. Shots pass through an aircraft that falls.

## The walker (read from the program)

- It comes back 1200 ticks (4 s) after its death, at its start, with full armour and ammunition, the boosts gone. Its removal script runs then: ten points go to the other side. The original waits 150 ticks after a death in water or the abyss, the engine always 1200.
- Stealth (item, 45 s): a shot that homes on it loses it within 4 cells, its texture runs. Shield (20 s): it takes no damage. In the original the leading aim of some enemy shots is also off while hidden, the engine has no leading aim at the walker.
- **The floor of the other base hurts:** ground faces with surface 14 lie at the blue base and 15 at the red one (all maps but `HK`, test `precinct_the_floor_of_a_base_hurts_the_other_side`). 14 takes one hit point per step from the red walker, 15 from the blue one.

## Sky Captain (class 37, read from the program)

A map has up to four of them. The load conditions pick exactly one per level (proven): levels 0 to 2, 3 to 5, 6 to 8 and 9, in `JOKE` 0 to 8 and 9. With two players there is none. It is an aircraft of class 9 with two more weapons and a plan (`sim/opponent.cpp` decides, `sim/sky_captain.cpp` retreats, dies and comes back, `sim/aircraft.cpp` flies it).

**What the level (0 to 9) changes**

| | Rule |
|---|---|
| Hit points | of 1000: 250 (0, 1), 500 (2, 3), 750 (4, 5), 1000 (6, 7), 1125 (8), 1250 (9) |
| Speed | of 3.6 cells/s: slower by 0.29 a level below 3, faster by 0.15 a level above it (2.7 at 0, 4.5 at 9) |
| Aim | the first gun fires only at what is within 22.5° ahead at level 0, the second up to level 2; from then on at everything not behind it (157.5°). The third is as in the data |
| Next decision after | 848 - 80 × level ticks plus up to 255; in defence minus up to 31 |
| Units at the start | level 0 none. Else 10, more tanks at low levels, more choppers at high ones |

**Plan, chosen anew at each decision**

1. **Defence:** an enemy tank within 64 cells of its base, a dreadnought within 72, or fewer than ten turret actors of its own. A turret is two actors in the program, its body and its gun part, so this means fewer than five turrets. It hunts the nearer threat, without one the player.
2. **Attack:** two of its tanks, or its dreadnought, near the base of the player. It flies along.
3. **Free:** the first that applies of: the player nearby below a quarter of the hit points, a dreadnought, a tank, a neutral turret, a chopper, a taken turret, the fortress. Each has its own distance. After that any neutral turret, any taken one, else the point of its plan (half way between the bases).

**A new decision** comes at once when something of the map is destroyed, when its side takes or loses a turret and when the walker dies (read from the program).

**Retreat:** below half of its hit points (a quarter during attack and defence) less a random part. It flies home or to a nearer armour item and is whole again within two cells of its base or half a cell of the item. It takes an armour item within 1.5 cells at any time.

**Death:** the other side gets ten points (its removal script). It always crashes first, both count from where it hits the ground. It comes back after (14 - level) × 150 ticks of 1/300 s at its start, whole.

**Orders:** it does not visit generators. It writes a number into a variable and pays, timers in the scripts make the units.

| Variable | Order |
|---|---|
| 44, 45 | tanks, choppers from the base |
| 46, 47 | dreadnought, flying fortress |
| 48, 50, 52, 54 | tanks from outposts 1 to 4 |
| 49, 51, 53, 55 | choppers from outposts 1 to 4 |

- Outside defence it buys a free outpost whenever it has 30 points. A coin at the start decides which pair comes first.
- In defence it buys choppers while it has fewer than 4 (5 from level 4, 6 from 8), first at the base, then at outposts 3 and 4. Near its base, with more than 65 to 72 points and no fortress of its own, it orders one. The guides say it never does.
- Free, it buys a dreadnought from 50 points while it has none, then tanks in groups at its outposts 1 and 2. The groups grow with the level. From level 6 (8 with the other coin) it does so only while it has a dreadnought and is not saving for a free outpost (`0x4227b7`).
- Under the same condition and with fewer than two tanks, it also orders tanks from the base: below level 5 until it has claimed its first outpost, later only while the player holds outposts 1 and 2 (`0x4228a9`).
- At attack it sends tanks and choppers from outposts 1 and 2.

**It has no income of its own, in the original neither** (read from the program and the scripts of all six maps). Its points, variable 26, rise only by

- the program: one for a neutral turret that it or one of its tanks takes (`0x41c920`), one for a turret of the player that was neutral before and is destroyed (`0x41bc60`);
- the removal scripts: one for a tank, a chopper or a turret of the player, five for a dreadnought or a flying fortress, ten for the walker (test `precinct_the_opponent_earns_only_by_what_the_player_loses`).

No timer gives it any, and the decision (`0x421910`) only spends. So by these rules the original's opponent stalls as well: once every neutral turret is taken and what is left buys nothing, it flies to the point of its plan and waits there until the player loses something. Not compared in the running original.

**Measured in the engine**, level 1, a player who does nothing: it wins on `ConFt`, `HK` and `JOKE` after about 10000 steps and on `Mp` after 90000. On `OVMP` and `Slim` it earns its last point before step 10000, keeps 3 and circles half way for the rest of 200000 steps. Another draw of its chances can end differently.

Bug Hunt (`JOKE`) opens in the menu once all five other maps are beaten at level 10 (program 0x409630, FUT-5542); the save keeps it.

**The messages on the screen** (variable 56): 1 the attack starts, 2 its guns take the player along, 3 it hunts the weak player, 4 repaired, 5 hit by the player, 6 to 8 about turrets, 9 back.

## The match on screen (read from the program)

- Top right: points and living units (tanks/choppers) of the player in red, of the opponent in blue. Points blink yellow from 30 on while an outpost is still free.
- Bottom right: the level and, mirrored to the walker's, the armour and badge of Sky Captain. The bar is gone while it is away.
- **Compared** with a PlayStation recording of level 1 on Proving Grounds: the same places, colours and the yellow points.

## Result screen and progression (read from the program)

The program counts for both sides while the scripts run, the engine does the same (`sim/triggers.cpp`):

| Row | What is counted |
|---|---|
| Tanks, Jets, Dreadnoughts, Flying Fortresses | created: a spawner made one. Destroyed: that side's **own** losses |
| Turrets | claimed, and destroyed for the side that got the point |
| Walkers | deaths; the opponent's kills count only when Sky Captain fired last |
| Outposts Claimed, Current Points, Points Scored | variables 33/34, 25/26, 31/32 |
| First Death, First Outpost | time of the match, 0 if never |
| Time as Walker, Time as Hovercraft | the player only, the computer stays at 00:00. Total Time is the sum, on both sides |

- The words are those of the program, the engine reads them from `FCopLAPD.exe` while it runs (none are in this repository).
- The winner stands above his column, the level blinks. **Compared** with the same recording: layout, rows, colours and the 00:00 of the computer agree. The PlayStation names two rows differently and shows its own buttons.
- **Keys:** the map key plays again, after a win the next level. The camera key goes back to the menu.
- A win counts when it was the level picked in the menu and no higher one is beaten. The tenth level plays the film of the arena. "Save game" keeps the beaten levels.
- **Assumed:** after level 10 "play" repeats level 10, and the see-through of the coloured bars.

## Winning and losing on the open maps (engine, not measured in the original)

The tests play level 1 with player inputs only: the player buys at its base as a hover (a dreadnought once it has 50 points, tanks else) and shoots what comes. To lose it does nothing.

| Map | What the winning player does | What the losing one does |
|---|---|---|
| `ConFt`, `HK`, `Mp` | buys at its base | nothing |
| `OVMP`, `Slim` | buys at its base | goes up to Sky Captain again and again: an idle player does not lose here |

## Compared with recordings

Two recordings of the original: level 1 on Proving Grounds (PlayStation, result screen at the end) and level 10 on La Cantina (PC, the displays during the match). The engine was measured on La Cantina at level 10 with a player who does nothing.

| | Recording | Engine | |
|---|---|---|---|
| Level 1, units | starts with none, four jets bought over the match | starts with none, buys four jets in defence | agrees |
| Level 10, units at the start | 3 tanks, 7 choppers | 0 to 3 tanks, the rest of ten choppers, drawn | agrees |
| First point | about 4 s | about 6 s | close |
| First outpost claimed | about 42 s | about 68 s | **differs** |
| Distance to the walker while attacking | about 4 to 5 cells, estimated from the screen | flies up to 1 cell of its target (the keep distance of its record) | **differs**, the recording is not measured |
| Rate of fire | a shot about every second, hard to tell from turret fire | guns every 60 ms, 0.5 s and 2 s (weapon data) | not comparable |

The flight speed is that of the program (read from it). Why the original collects its points faster is not found: route, reach of the turrets or how often it decides.

## What the engine lacks

- A destroyed Sky Captain disappears at once; the original lets it fall to the ground first.
- Flames of an actor burn only the player.
- Two players and network games are missing.
- No script message of this mode is left without an effect on any of the six maps (test `precinct_no_script_message_of_the_six_maps_stays_unknown`).

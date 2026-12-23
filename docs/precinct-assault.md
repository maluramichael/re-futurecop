# Precinct Assault: rules as the data and the program have them

What the guides say about this mode is in `spielablauf.md`, section 3. This page is what the engine is built on.

- **Proven:** `tests/test_precinct.cpp` runs the scripts of all six maps and checks the result.
- **Read from the program:** read in the original, not measured in the running game.
- **Assumed:** marked as such.

Both sides fight and the neutral turrets work, the opponent does not yet. The mode is not playable to the end. The gaps are listed at the end.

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
| 3 | number of players | proven by the load conditions |
| 16, 17 | reached, goal: equal means won | proven |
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

The load action of the opponent sets 40 to 43 to 1 to 4 in some order, which would give two outposts away. The program clears them when it creates the opponent. Assumed: that happens after the load action.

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
- **End:** a tank or dreadnought steps into the box in the middle of the other base. Then the countdown runs for 1750 ticks (5.8 s).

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

## Sky Captain (class 37, read from the program)

A map has up to four of them. The load conditions pick exactly one per level (proven): levels 0 to 2, 3 to 5, 6 to 8 and 9, in `JOKE` 0 to 8 and 9. With two players there is none. It is an aircraft of class 9 with two more weapons and a plan.

**What the level (0 to 9) changes**

| | Rule |
|---|---|
| Hit points | of 1000: 250 (0, 1), 500 (2, 3), 750 (4, 5), 1000 (6, 7), 1125 (8), 1250 (9) |
| Speed | slower below level 3, faster above it |
| Weapons | the first tightens its aim from level 1, the second from 3 and again from 7 |
| Next decision after | 848 - 80 × level ticks plus up to 255; in defence minus up to 31 |
| Units at the start | level 0 none. Else 10, more tanks at low levels, more choppers at high ones |

**Plan, chosen anew at each decision**

1. **Defence:** an enemy tank within 64 cells of its base, a dreadnought within 72, or fewer than ten turrets of its own. It hunts the nearer of the two.
2. **Attack:** two of its tanks, or its dreadnought, near the base of the player. It flies along.
3. **Free:** the first that applies of: the player nearby below a quarter of the hit points, a dreadnought, a tank, a neutral turret, a chopper, a taken turret, the fortress. Each has its own distance.

**Retreat:** below half of its hit points (a quarter during attack and defence) less a random part. It flies home or to a nearer armour item and is whole again within two cells of its base or half a cell of the item.

**Orders:** it does not visit generators. It writes a number into a variable and pays, timers in the scripts make the units.

| Variable | Order |
|---|---|
| 44, 45 | tanks, choppers from the base |
| 46, 47 | dreadnought, flying fortress |
| 48, 50, 52, 54 | tanks from outposts 1 to 4 |
| 49, 51, 53, 55 | choppers from outposts 1 to 4 |

- Outside defence it buys a free outpost whenever it has 30 points. A coin at the start decides which pair comes first.
- In defence it buys choppers, first at the base, then at outposts 3 and 4. With all outposts taken and more than 65 to 72 points it can order the fortress. The guides say it never does.
- Free, it buys a dreadnought from 50 points while it has none, then tanks in groups at outposts 1 and 2. The groups grow with the level.
- At attack it sends tanks and choppers from outposts 1 and 2.

## What the engine lacks

- Choppers (class 9) and Sky Captain (class 37) stand still.
- Flames of an actor burn only the player.
- Boxes that wait for tanks, the spawner queue and the outposts were never played through.
- A dead walker restarts the mission. Here it comes back at its base with full armour and ammunition.
- Variables 3 and 19 are not set from the menu, and a win does not raise the beaten level.
- No points on the screen, no result screen, no stealth and no shield boost.
- The damage by the floor of the other base is not found in the data yet.

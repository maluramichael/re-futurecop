# Floors that are actors: lifts, bridges, walkways, decks

Part of [kampf.md](../kampf.md). Program: `FCopLAPD.exe`. Heights in original units are 8192 a cell, model boxes (`3DBB`) 512 a cell.

**The rule in one sentence:** the walker stands exactly on the top of the actor's model box, rounded to 1/32 cell; the hover floats half a cell above that, as it does above every floor.

## Where the half cell comes from

FUT-6069 found "half a cell above the top of the box". That was the **hover**: mission 4 begins as one. `MoveHover` (0x442510) adds the field +0xf2 of the player's actor to the floor height, `MoveWalker` (0x444100) does not. The field is 0x1000 as hover and 0 as walker (set at the start in 0x441ab0, blended while transforming in 0x442120). The floor itself has no offset.

Measured on lift 354 of mission 4, same lift, same spot: hover -0.5, after the transform walker -1.0, top of the box -1.0.

## Which actors are floors

Read from the program. `AddFloorActor` (0x450a50) has five callers:

| Class | When | Function |
|---|---|---|
| 10, lifts | always | 0x4302e0 |
| 12, walkways | always | 0x430810 |
| 25, moving props (drawbridges, gates) | flag 4 in class field 17 | 0x41dda0 |
| 5, 20, 26, 28, actors on a path | `0x4000` in class field 32 | 0x425210 |
| 6, 8, 30, 33, 36, turrets | `0x10` in class field 44 | 0x41bf90 |

The list holds 24 actors, more are left out without a word. The longest seen at a mission start has 20 (`Un`). When an actor of the list is removed (message 5), it leaves the list, and the last entry takes its place.

The engine has the same set: `is_platform`, `World::lay` and `World::is_deck` in `engine/sim/world.cpp`.

## How the height is computed

Read from the program, `FindFloorActorBelow` (0x4542b0), called by `GroundHeightBelow` (0x453ef0):

1. Asked is the point 0xccc (0.4 cells) above the player's feet.
2. The list is walked in its order, the first match wins, not the highest. An actor counts while it is switched on (flag `0x20000000`, set in 0x43b520 within 28 cells of the player; assumption: of what the camera shows, when that is something else) and the point is within its ground radius.
3. The point is turned into the actor's model space. The boxes are those of the frame the actor shows. With more than one box a frame the first is skipped, it only holds the others.
4. A box matches when the point is within its half sizes along x and z and not more than 0x200 (1/16 cell) below its bottom.
5. The height is the top of that box at this point, turned back into the world. A tilted deck is therefore a slope. It is rounded to the nearest multiple of 0x100 (1/32 cell).
6. The actor's floor is used when it is not below the map's floor there. The map's floor is the highest face below the point plus 0x200, else the lowest face of the tile.

The player is then set onto that height and carried by the actor (`MoveWithReferenceActor`, 0x443d30).

## Which tile owns an edge

The map counts rows towards the south. The row at engine coordinate `z` is `floor(-z)`. At exactly `z = -147` the point belongs to row 147. Rounding down before changing the sign used to pick row 146.

At the Long Beach pit (`M4A1`, east 80), each row has one flat floor face, surface 0. Row 146 is at -3.59375 and row 147 at -2.6875. The wall between them is vertical. No floor actor carries the player and there is no second floor to choose from.

In the original, `tools/oracle/scenarios/beach.txt` reaches `pit` as a hover at -2.1875 (height -17920, floating 4096). East moves from 80 to 79.9525, where both rows have the same heights as at 80. After transforming, the walker rests at -2.6875, also when placed at exactly (80, -147). Placing it one original unit north makes it fall to -3.59375. The engine checks both forms and the north side in `the_hover_and_walker_rest_on_the_south_side_of_the_long_beach_pit_edge`.

## Measured

In the running original as **walker**, with `tools/oracle/scenarios/venice_floors.txt` and `park_floors.txt`. The engine at the same places, `place` and `where` of a script. Heights in cells, all actors are on the floor list. The formula above gives every value of the original to the unit.

| Mission | Actor | Class | Original | Engine | Difference |
|---|---|---|---|---|---|
| 1 (`M2C`) | lift 61 | 10 | 0.500 | 0.50 | none |
| 1 | lift 484 | 10 | 2.000 | 2.00 | none |
| 1 | walkway 284 | 12 | -2.031 | -3.87 | **the engine's walkway lies on the ground** |
| 1 | walkway 233 | 12 | 1.000 | 0.00 | **the same** |
| 4 (`OV`) | lift 354 | 10 | -1.000 | -1.00 | none |
| 4 | lift 139 | 10 | -2.000 | -2.00 | none |
| 4 | drawbridge 443, lowered | 25 | -0.812 | -0.80 | 0.01 |
| 4 | drawbridge 276, lowered | 25 | -0.812 | -0.82 | 0.01 |
| 4 | walkway 61 | 12 | -0.500 | -0.50 | none |
| 4 | submarine 455 at the quay | 28 | -1.438 | -1.50 | 0.06, the submarine leans in the original |

## The submarine at the quay

In the original it still leans when it stops there: the program blends pitch, heading and place around a node of the path (`AdvancePathMover` 0x4402a0, `StartPathSegment` 0x440920, `ApplyPathMotionStep` 0x441260). The engine changes them at the node at once, its submarine lies level and its deck is at -1.5 everywhere. A leaning deck is a slope, so the height depends on where the walker stands. At the origin of the submarine the original has -1.531: read as hover in FUT-6069 (-1.03, less the half cell), and the formula with the lean worked out from the program gives the same. The -1.438 of the table belongs to another spot of the slope. That spot was not noted (assumption: nothing else makes the difference).

## What this means for the engine

- **Lifts and moving props** (`World::add_platform`, `World::lay`): the model faces lie at the height of the box, at most 0.08 cells beside it on the ones measured. No half cell is missing.
- **Decks** (`World::deck`): the top of the box, rounded to 1/32 cell. The walker stands on it, the hover floats half a cell above (`a_walker_stands_on_the_top_of_a_deck_and_a_hover_floats_half_a_cell_over_it`).
- **Decks and shots:** a deck is no ground for a shot. The program tests a shot against the faces of the map (`RaycastWorld`, 0x454790) and against the bodies of the others, floor actors are not among the faces. `World::blocked` leaves decks out for that reason. Lifts and moving props still stop shots in the engine.
- **Walkways of class 12:** the program reads a pitch from class field 18 and a height over the map's floor from field 20 (1/512 cell, 0x430810). `layout_of` in `engine/data/scene.cpp` reads neither. The pitch is 0 in every mission file. 18 walkways have a height and lie too low in the engine: all 13 of mission 1 (1 to 3.8 cells), 57 of mission 2 (2 cells), 71 of mission 5 (2 cells), 94 of mission 3 (0.24) and 141 and 672 of mission 4 (0.16). In mission 1 they are gratings over the gaps of raised ways, which are open in the engine.

## Measured and read only

Beside the table a run through the floor lists at the start of missions 1, 2, 3, 5, 6, 7 (first part) and 8 put the player on every actor. Everyone it reached at rest had the height of the formula to the unit (as hover plus 0x1000).

| | Actors |
|---|---|
| Measured | all of missions 1, 2, 3, 5 and 7 (first part); in mission 4 the six of the table; in mission 6 (`Un`) all but the ones below; in mission 8 (`M4A1`) lifts 77, 93, 98, 424, 425, 426 |
| Moving while measured, up to 1/32 cell beside the formula | lift 51 of mission 6, lift 89 of mission 8 |
| Read from the program only | the other 14 of mission 4 (lifts 70 and 481, drawbridges 128, 179, 180 and 431, props 28 and 647, walkways 71, 136, 141, 183, 305, 672); vehicles 200, 203 and 271 of mission 6; turret 163 and lifts 165, 166, 167 and 481 of mission 8; the second part of mission 7; Precinct Assault |

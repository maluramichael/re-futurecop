# Help us test

re-futurecop is an unofficial fan-made engine for Future Cop: L.A.P.D., and it gets better with every fan who tries it. You need your own copy of the game and an evening. No code, no tools. The best testers are people who remember how Future Cop felt.

The automated tests know that a mission can be won. They do not know whether the X1-Alpha feels right. That is what we ask you for.

## How it works

1. Install the [latest release](https://github.com/maluramichael/re-futurecop/releases/latest) and point it to your game ([manual](manual.md)).
2. Pick a mission or an arena from the tables. The menu starts the campaign. To jump into any of them, tick "Cheats" in the launcher (page Game), press **F10** in the main menu or in a level, go to the tab "Cheats", choose the level and the weapons you want there, and choose "Go there". Arrows move and change, Page Up and Down switch tabs. A jump does not touch your saved game.
3. Play it next to the original: the real game if you can run it, otherwise the video.
4. [Open an issue](https://github.com/maluramichael/re-futurecop/issues/new/choose) and tell us what differs. "Everything felt right" is a useful report too.

You do not have to finish a mission. Ten minutes in one place, looked at closely, help more than a quick run through all of them.

**What the release can play.** Release 0.6.0 has all eight Crime War missions and Precinct Assault against Sky Captain, with music from your copy. Our autopilot wins all eight, in missions 5 to 8 only with combat damage off. Two-player mode is still missing. Say whether you used the release or a [build from source](building.md).

## Crime War

The video is a longplay of the PC version, each time starts at the briefing of that mission.

| Mission | File | Video |
|---|---|---|
| 1 Griffith Park | `M2C` | [2:55](https://archive.org/embed/pc-longplay-future-cop-lapd-crime-war-w/PC_Longplay_-_Future_Cop_LAPD_%28Crime_War%29_-_W.mp4?start=175) |
| 2 Zuma Beach | `M3A` | [14:25](https://archive.org/embed/pc-longplay-future-cop-lapd-crime-war-w/PC_Longplay_-_Future_Cop_LAPD_%28Crime_War%29_-_W.mp4?start=865) |
| 3 La Brea Tar Pits | `M3B` | [23:50](https://archive.org/embed/pc-longplay-future-cop-lapd-crime-war-w/PC_Longplay_-_Future_Cop_LAPD_%28Crime_War%29_-_W.mp4?start=1430) |
| 4 Venice Beach | `OV` | [35:35](https://archive.org/embed/pc-longplay-future-cop-lapd-crime-war-w/PC_Longplay_-_Future_Cop_LAPD_%28Crime_War%29_-_W.mp4?start=2135) |
| 5 Hell's Gate Prison | `M1A1` | [50:20](https://archive.org/embed/pc-longplay-future-cop-lapd-crime-war-w/PC_Longplay_-_Future_Cop_LAPD_%28Crime_War%29_-_W.mp4?start=3020) |
| 6 Studio City | `Un` | [1:01:50](https://archive.org/embed/pc-longplay-future-cop-lapd-crime-war-w/PC_Longplay_-_Future_Cop_LAPD_%28Crime_War%29_-_W.mp4?start=3710) |
| 7 LAX Spaceport | `LAX1`, `LAX2` | [1:13:35](https://archive.org/embed/pc-longplay-future-cop-lapd-crime-war-w/PC_Longplay_-_Future_Cop_LAPD_%28Crime_War%29_-_W.mp4?start=4415) |
| 8 Long Beach | `M4A1` | [1:29:00](https://archive.org/embed/pc-longplay-future-cop-lapd-crime-war-w/PC_Longplay_-_Future_Cop_LAPD_%28Crime_War%29_-_W.mp4?start=5340) |

## Precinct Assault

| Arena | File |
|---|---|
| Urban Jungle | `ConFt` |
| Hollywood Keys | `HK` |
| Venice Beach | `OVMP` |
| Proving Grounds | `Slim` |
| La Cantina | `Mp` |
| Bug Hunt (hidden) | `JOKE` |

In the main menu the button "map" switches to Precinct Assault, the arrows below Sky Captain pick a level. Bug Hunt opens once the other five are beaten. The same uploader has a [video of Precinct Assault on the PC](https://archive.org/details/pc-longplay-future-cop-lapd-crime-war-w).

## What to look at

**Feel.** Do walking, turning, jumping and landing have the right weight? Does the hover glide the way you remember? Does the camera follow the way it did, and does the transformation?

**Speed.** How long does it take from one landmark to the next, as walker and as hover? How fast do enemies and shots move? How quickly does a weapon fire and reload?

**Health and damage.** How many shots does an enemy take, with which weapon? How much armour and ammunition does a hit cost you, and how much does a station or a pickup give back? Read the bars and counters, in the original and here.

**Mechanics.** Fifteen weapons, target lock, supply stations, power-ups, lifts, switches, force fields, falling, water and lava. Does anything work that should not, or the other way round?

**Enemies.** Are they in the same places, in the same number? When do they notice you, and what do they do then? How does a boss fight run? In Precinct Assault: how does Sky Captain play?

**The mission.** Goals, radio messages, sounds and films: at the right moment, in the right order? Do winning and losing work, and does the next zone open? Does the music fit the mission, and is it as loud as in the original next to shots and radio?

**Languages.** The engine has been made with the English US CD. The game was also sold with German speech and texts, and other versions may exist. If you have one of them: does it start, are films, radio and texts in your language, is anything broken or left out?

## What a good report has

- the mission and roughly where you were
- what happens here, and what the original does
- how you know: the real game (which version), a video with the time, or your memory. Memory is fine, just say so
- a screenshot or a short clip if something can be seen
- the version of the engine (the launcher shows it, or name the commit), your system, and which copy of the game you have
- the difficulty and whether you used modern or original keys

Numbers beat adjectives, but a feeling is a start. "The jump seems too short" is enough for us to go and measure it. If you can measure it yourself: "from the gate to the lift, 9 seconds in the original, 7 here".

Please do not attach files of the game. Screenshots and clips are fine.

Whoever sends a report that helps gets a place with their avatar in the [README](../README.md#contributors), if they like. Just say so in the issue.

## Also wanted

- Does it run with a European or a German CD?
- Does it run on a real Windows XP machine?
- Does a gamepad work well? It has not been tried much.

# Waffen, Ziele, Schaden

Teil von [kampf.md](../kampf.md).

## Die drei Startwaffen

| | Mini-Gun (`gun`) | Hellfire (`heavy`) | Mörser (`special`) | Quelle |
|---|---|---|---|---|
| Art | trifft sofort | Rakete, folgt dem Ziel | Bogenschuss | Block +0 |
| Munition in den Daten | 6000 | 145 | 25 | Block +2 |
| Munition auf "normal" | 7500 | 181 | 31 | Programm: ein Viertel mehr |
| Schaden | 1 | 25 | 200 | Block +12 |
| Streuradius | keiner | keiner | 3,2 Zellen | Block +14 |
| Nachladen | jeder Schritt | alle 19 Schritte (0,5 s) | alle 76 Schritte (2 s) | Block +8, Programm |
| Tempo | | 2 bis 15,8 Zellen/s | 7,6 Zellen/s | Block +18, +20 |
| Reichweite | 12 Zellen | 16 Zellen | Wurfbogen, Schwerkraft 6 Zellen/s² | Block +22 |

- Feuern, solange die Taste gehalten wird (Ausnahme: Special 33 und 36). Ein Schritt sind 8 Takte zu 1/300 s.
- Die Startwaffen sind die Definitionen der Klasse 99 mit den Nummern 0, 16 und 32. Das Ziel zeigt die Zielmarke (`anzeige.md`).

## Waffenwahl

Das Menü zählt je Platz 0 bis 4, die Nummern der Klasse 99 steigen damit **nicht** auf (am Programm abgelesen, `loadout()` in `combat.cpp`, Test `menu_choice_becomes_weapon_numbers`):

| Wahl im Menü | 0 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| Gun | 0 Mini-Gun | 2 Flammenwerfer | 1 Gatling-Laser | 3 Elektrowaffe | 5 Schild |
| Heavy | 16 | 18 | 19 | 20 | 21 |
| Special | 32 Mörser | 34 Bouncing Mine | 33 Plasma Flare | 35 Shockwave Generator | 36 Grenade Launcher |

- Die Wahl von Spieler 1 geht an `Mission` und `Combat`. Die Skriptvariablen 10 bis 12 bekommen die Nummern, denn die Ladebedingungen der Waffendefinitionen fragen danach. Test: `menu_weapons_reach_the_mission`.
- `-weapons <Gun> <Heavy> <Special>` gibt die Wahl von außen vor, gezählt wie im Menü (`switches.md`).
- Die Symbole der Anzeige hängen im Original nur am Platz, nicht an der Waffe. Die Engine hält es genauso.

## Die vier weiteren Gun-Waffen

Alle Werte stehen auf allen 15 Karten gleich im Block (Test `gun_weapons_in_every_map`), das Verhalten ist am Programm abgelesen. Hinter dem Schrägstrich: verstärkt.

| | Gatling-Laser (1) | Flammenwerfer (2) | Elektrowaffe (3) | Schild (5) | Quelle |
|---|---|---|---|---|---|
| Art | 12 | 14 | 11 | 13 | Block +0 |
| Munition auf "normal" | 6250 / 750 | 3750 / 750 | 3750 / 625 | 750 / 375 | Block +2, +4 und ein Viertel mehr |
| Schaden | 1 / 2 | 6 / 10 je Flamme | 3 / 6 | 20 / 40 je Schritt | Block +12 |
| Radius | keiner / 1 Zelle | Feld ungenutzt | keiner | 1,6 / 2,4 Zellen | Block +14 |
| Nachladen | jeder Schritt | jeder Schritt | jeder dritte Schritt | jeder dritte Schritt | Block +8 |
| Reichweite ohne Ziel | 12 Zellen | 6 Zellen (Flugweite) | 9,6 Zellen | | Block +22, Effekt 40 |

- **Laser:** trifft sofort wie die Mini-Gun. Der grüne, verstärkt rote Strich ist nur zu sehen, 24 bis 39 Zellen/s schnell und 1 Zelle lang (verstärkt 48 bis 63 und 1,5).
- **Flammenwerfer:** kein Sofortschuss. Er stößt Flammen aus, die mit 4 Zellen/s und dem Tempo des Walkers aufs Ziel zufliegen und dabei wachsen. Jede verbrennt einmal, was sie berührt, höchstens 8 Zellen um den Walker, und endet an Wänden; eine Wand kappt den ganzen Rest des Strahls (unten, `FlameHitCallback`). Tempo, Dauer, Abstand und Größe kommen aus den Effekten 40 und 45. Nach dem letzten Schuss brennt er 50 Takte nach.
- **Elektrowaffe:** trifft das Ziel sofort. Verstärkt springt der Blitz auf bis zu zwei weitere Gegner, die höchstens 4 Zellen je Achse vom Ziel entfernt sind, mit demselben Schaden. Der Blitz ist der Strahl aus Effekt 50 (Bank 1, die Nummer steht in der Waffe): eine Linie aus 15 Stücken, Farbe `0x606060`, einmal gelegt und nach 25 Takten schwarz (Test `electric_gun_draws_the_bolt_of_effect_50`, mit einem Bild des laufenden Originals verglichen). Ohne diesen Effekt nimmt das Programm eigene Werte: 32 Stücke, `0x7F7FFF`, 43 Takte.
- **Schild:** ein Druck schaltet ihn ein, der nächste aus, Halten ändert nichts. Losgelassen bleibt er an und verbraucht von selbst weiter, bis die Munition oder die Verstärkung leer ist. Dann geht er aus. Normal wirkt nur die vordere Hälfte, verstärkt die ganze Kugel. Eine Berührung stößt ihn kurz zurück. Gegnerische Geschosse hält er verstärkt alle auf, sonst in jedem Schritt eines von acht.
- **Bögen des Schilds** (Programm): zwölf Punkte wandern über die Kugel. Jeder springt nach 63 bis 190 Takten bis zu 45 Grad weiter, höchstens 45 Grad aus der Waagerechten und ohne Verstärkung nur in der vorderen Hälfte. Vom alten zum neuen Ort läuft ein Strahl wie in Klasse 88: 8 Stücke, Farbe `0x303040`, nach 32 Takten schwarz. Jeder achte Sprung lädt den Punkt. Der verstärkte Schild schlägt aus geladenen Punkten auf den ersten Gegner in Reichweite (4 Zellen je Achse), mit dem Schaden einer Berührung: 32 Stücke, Farbe `0x7F7FFF`, 43 Takte. Ohne Gegner in Reichweite verfällt die Ladung. Belegt am Programmcode, nicht am laufenden Original verglichen (Tests `arcs_run_over_the_riot_shield`, `powered_riot_shield_strikes_from_its_arcs`).
- **Flächenschaden der verstärkten Sofortwaffen** (Mini-Gun, Laser) wirkt am Ende des Schusses auch ohne Ziel. Ein Ziel mit Flag `0x200000` nimmt den direkten Schaden.
- **Aussehen:** Farben aus Programm und Effektdaten, Formen und Helligkeit nach Aufnahmen des Originals nachgebaut.

## Die vier weiteren Heavy-Waffen

Alle Werte stehen auf allen 15 Karten gleich im Block (Test `heavy_weapons_in_every_map`), das Verhalten ist am Programm abgelesen. Hinter dem Schrägstrich: verstärkt.

**Abschusspunkt** (am Programm abgelesen und an Aufnahmen des Originals geprüft): jeder Schuss des Walkers verlässt Punkt 0 eines der beiden Armgeschütze, rechts 0,25 Zellen neben der Mitte, links ebenso weit, etwa 0,75 Zellen über den Füßen. Der rechte Arm ist dran, wenn das, was die Waffe noch hat (verstärkte Schüsse vor der Munition), vor dem Schuss gerade ist, sonst der linke. Das entscheidet, was ein Schuss streift: auf der Rampe in Mission 1 geht der Torpedo vom rechten Arm am Schild in die Seitenwand, der vom linken kommt vorbei (Tests `heavy_shots_leave_the_arms_in_turn`, `gun_and_special_shots_leave_the_arms_in_turn` und `scene_pictures_from_fixed_camera_points`). Electric Gun (`0x45968a`) und Flammenwerfer (`0x459b1f`) nehmen immer den rechten Arm (Test `electric_gun_and_flames_stay_on_the_right_arm`), der Ring des Shockwave Generator liegt um den Walker selbst (`0x44b570`). Mit dem Cheat der Unverwundbarkeit verbraucht sie keine Munition und bleibt darum bei einem Arm.

**The walker leans toward its lock** (program: `UpdateWalkerAim`, 0x4470d0): the cockpit with arm pods and light bar pitches and turns about its mount on the legs toward the middle of the locked target, at most 400 up or down and 128 aside (of 4096 a turn), at most 24 a step, and back to level without a lock. The length on the ground it pitches by is the longer axis and 15/64 of the shorter one (a blend of both near the diagonal). The arm guns, and so the shots, go with it. Measured in the running program, mission 1, locked on vehicle 71 (pitch 232, yaw 49): the rocket starts within 0.003 cells of the original's, clears the raised floor on the way and bursts on the vehicle in the same step (test `the_walker_leans_its_arm_guns_to_the_locked_target`).

**Kick of the arm** (program: `FireWeapon`, 0x459179, `UpdateWalkerAim`, 0x447329): a heavy shot starts 132 ticks in which the arm that shot stands back along its axis, 8 ticks a step. It goes 1/512 of a cell a tick for 44 ticks and comes home at 1/1024, after the walker's arms are placed and before it fires, so the next shot can leave from a kicked arm. Measured in the running program, mission 1: the muzzle moves on the screen as in the engine, within a pixel (test `heavy_shot_kicks_its_arm_back`).

**A new shot and its muzzle effect** (program: `SendMessageToActiveActors`, 0x43a8c0, `ComputeEffectPlacement`, 0x42c850, at 0x42ca04): the actors of a step are listed before they are updated, so a new projectile first flies in the next step, and it is not seen in the step it is fired. An effect on an actor sits at the point its definition names in byte 0x1E, 255 (every muzzle effect of the walker rocket) the middle of the model in its current frame, about 0.127 cells ahead of the rocket's origin; the glows of class 87 stay at the actor. The point is 0 to 3 for a mount of the model, anything else its middle (`GetEffectAnchor`, 0x42c4d0); a definition with 255 takes the point of the effect before it in the chain, and the point turns with the model only with flags 0x4 or 0x100 of word 0x32, else it keeps the axes of the map. A shot's hit effect is made on the dying shot, so it has the same rule. The engine does this for the muzzle effects of every shot with a model, the walker's and the enemies', and for their hit effects (tests `an_effect_sits_at_the_point_its_definition_names`, `a_heavy_shot_starts_at_the_gun_and_flies_a_step_later`). Measured in the running program, mission 1, steps 1 to 8: rocket and muzzle disc within 2 pixels (tests `a_heavy_shot_starts_at_the_gun_and_flies_a_step_later`, `a_glow_stays_at_the_actor_and_a_disc_at_its_middle`). Measured the same way for the hit of the first heavy rocket (within 2 pixels once both burst at the same place; the program's rocket dies at z -127.000, the engine's 0.064 cells further) and for the muzzle ring of turret 217 (the model's middle is the same to 0.007 cells; on the screen the ring is 1 to 3 pixels off, before 9). Every new shot waits that step, the walker's and the enemies': measured in the running program, a mortar shell (special) is at the gun and not seen in the step it is made, only its smoke, and a turret's shot is made in the step of `FireEnemyWeapon` and has not moved yet; no gun weapon makes a projectile (test `special_and_enemy_shots_fly_a_step_later`). Not done: hits and muzzles of beams without a shot stay at their place, and the turret's rocket starts about 0.2 cells off the program's.

**A shot against an actor** (program: `TestActorPair`, 0x450190, `TestBodyOverlap`, 0x44f640): there is no ray to an actor. After all actors have moved, the shot's model box, turned as it flies, is tested against the part boxes of the other model, after a rough test of radius and half height; the shot bursts where it stands at the end of that step, not where its way entered. It is the test the walker's body uses too (`World::push`, `World::in_solid`), with the actor's own matrix: the boxes move, turn and tilt with it and are those of the frame shown. A turret is two actors, base and gun, and both are met. Every actor the shot overlaps at the end of that step takes its full contact damage, a spent shot too (`TestCrossListPairs`, 0x4503d0, `HitActor`, 0x41a770): the base hands the hit on to the gun (`ItemHandler`, 0x41ce30), which keeps the hit points (`TurretActorHandler`, 0x41bc60), and a part of a carrier or path turret without hit points of its own hands it to its owner (`TurretPartHandler`, 0x4253c0). So a walker rocket of 25 takes 50 from a turret or carrier when it is in two parts (running original, mission 1: turret 75 from 50 to 0, carrier 27 from 60 to 10, test `a_rocket_in_two_parts_of_an_actor_hits_each`). The blast counts the actor once. Not done: a turret of a class 20 path turret with its own hit points (bit 0 of byte 56) has no body of its own in the engine. The engine keeps a box set per part; the walker still runs into the first part of an actor only, and only with flag `0x40`. Measured in the running program in mission 1 with a rocket: parked cars at east 138.374 (engine 138.377), turret 217 at 120.243 (120.238), turret 75 at 100.922 (100.932), vehicle 71 at (103.299, -83.515, 0.218) (103.299, -83.515, 0.219). Tests `a_rocket_bursts_where_its_box_meets_a_prop`, `a_shot_meets_a_body_where_it_has_turned_and_moved_to`.

**Models and glows** (program: `EmitModelFace`, 0x428690, `FlushDrawCommands`, 0x40ca10): the program sorts everything by one depth a polygon, a model's face half a cell (0x100) nearer than the mean of its corners, a flat ring and a ball the same from their own, the disc of class 89 a whole cell. So a model covers the balls, pictures and smoke just before it and the muzzle disc still lies over the walker's arm. Every model gets that bias (`DrawModelFaces`, 0x4284b0), except the parts of actors with flag 0x8000 (`SetModelInstance`, 0x426e00). The engine draws the faces of the models a second time into the depth only, half a cell towards the eye, after the mixing faces and before dark smoke and light (`add_frame`); of a translucent face only its solid texels count, and the model's own added light moves along. Models that stand still are built once, so their cover is moved towards the eye of every picture (`cover_standing`); the flying pieces of a wreck sort the same way (`AddPolygonCommand`, 0x427dd0).

| | Concussion Beam (18) | Hypervelocity Rockets (19) | Fusion Torpedo (20) | K-9 Drone (21) | Quelle |
|---|---|---|---|---|---|
| Art | 17 | 2 | 3 | 21 | Block +0 |
| Munition auf "normal" | 93 / 18 | 150 / 100 | 50 / 12 | 31 / 22 | Block +2, +4 und ein Viertel mehr |
| Schaden | 50 / 100 | 30 / 30 | 100 / 150 | 150 / 200 je Biss | Block +12 |
| Streuradius | Feld ungenutzt | keiner | 1 / 2 Zellen | keiner | Block +14 |
| Schüsse je Salve | 1 | 4 / 8 | 1 | 1 / 3 | Block +6 |
| Nachladen nach der Salve | 300 Takte | 339 / 324 Takte | 300 Takte | 901 / 1202 Takte | Block +8, +10, Programm |
| Tempo | 37,5 Zellen/s | 2,5 bis 20 Zellen/s | 1,5 bis 12 Zellen/s | 0,6 bis 4,8 Zellen/s | Block +18, +20, Strahl: Effekt 100 |
| Reichweite | 13 Zellen (verstärkt 12) | 16 Zellen | 16 Zellen | 16 Zellen | Block +22, Strahl: Effekt 100 |

- **Concussion Beam:** kein Geschoss. Der Strahl bleibt stehen, wo er abgefeuert wurde. Er ist ein Glühen (Klasse 87, Effekte 100 und 105): 150 Takte lang verlässt jeden Schritt ein Punkt das Geschütz, fliegt 1 Zelle je Schritt und färbt sich Schritt für Schritt (beim Effekt 100 von 32,32,64 je 3 Blau mehr, nach 11 Schritten schwarz), er lebt 13 Schritte. Der Strahl ist damit 13 Zellen lang (verstärkt 12) und verschwindet vom nahen Ende her. Er geht durch alle Aktoren hindurch, trifft jeden einmal und höchstens zehn, und endet am Gelände. Ist er vom neuesten bis zum fernsten Punkt auf einer Achse 10 Zellen oder länger, verletzt er niemanden (`StrikeAlongBeam` 0x44b880). Punkte und Farben sind am laufenden Original gemessen (Oracle-Schritt `glows`, Test `concussion_beam_goes_through_everybody`).
- **Hypervelocity Rockets:** der Abstand in der Salve ist negativ (-2, verstärkt -1). Das Programm zählt nur Wartezeiten über null herunter, also fliegt jeden Schritt eine Rakete, und das Nachladen danach ist um die Gutschrift der übrigen Raketen kürzer.
- **Fusion Torpedo:** folgt dem Ziel. Wen er trifft, der bekommt den vollen Schaden und dazu seinen Anteil am Flächenschaden. Der Flächenschaden sinkt mit dem Weg vom Abschuss bis auf null am Ende der Reichweite (Flag 2).
- **K-9 Drone:** hat 40 Punkte. Jeder Biss kostet sie die Trefferpunkte des Gebissenen, mindestens 2. Bleibt etwas übrig, läuft sie zum nächsten Gegner im Umkreis der Reichweite um den Walker und beginnt mit einem Sechzehntel des Tempos. Kommt sie dem Boden näher als ein Viertel einer Zelle, steigt sie und verliert dabei die Hälfte des Tempos.

## Die vier weiteren Special-Waffen

Alle Werte stehen auf allen 15 Karten gleich im Block (Test `special_weapons_in_every_map`), das Verhalten ist am Programm abgelesen. Hinter dem Schrägstrich: verstärkt.

| | Plasma Flare (33) | Bouncing Mine (34) | Shockwave Generator (35) | Grenade Launcher (36) | Quelle |
|---|---|---|---|---|---|
| Art | 4 / 20 | 5 | 15 | 9 | Block +0 |
| Munition auf "normal" | 37 / 18 | 37 / 18 | 25 / 12 | 37 / 20 | Block +2, +4 und ein Viertel mehr |
| Schaden | 250 / 200 | 600 / 1000 | 300 / 300 | 400 / 600 | Block +12 |
| Streuradius | 6 / 6 Zellen | 5,6 / 8 Zellen | Feld ungenutzt | 4,2 / 4,2 Zellen | Block +14 |
| Nachladen | 601 / 901 Takte | 300 / 300 Takte | 901 / 300 Takte | 300 / 300 Takte | Block +8 |
| Schwerkraft | 5,2 Zellen/s² | 8 Zellen/s² | | 8 Zellen/s² | Block +22, Mine: Programm |
| Zünder | keiner | 1503 Takte | | 901 bis 1337 Takte | Block +24, Programm |
| Verletzt den Walker | ja | ja | nein | ja | Programm |

- **Plasma Flare und Grenade Launcher** (Flag 4): ein Schuss je Tastendruck. Fliegt der letzte Schuss noch, zündet der nächste Druck ihn und alle übrigen dieser Waffe, statt zu feuern. Das kostet keine Munition und geht auch während des Nachladens. Mörser und Mine haben das Flag nicht.
- **Art 20** (verstärkter Mörser und verstärkte Flare): am höchsten Punkt fliegen vier weitere Granaten aus der ersten, bis 2 Zellen/s zur Seite und 0 bis 4 Zellen/s nach oben. Jede hat den vollen Schaden.
- **Bouncing Mine:** fällt an der Mündung ohne Tempo herunter, prallt mit 5/8 des senkrechten und 7/8 des waagrechten Tempos ab und geht hoch, sobald sie liegt (unter 0,75 Zellen/s je Achse). Kommt ein Gegner näher als 2 Zellen plus seinen Radius, springt sie einmal mit 4 Zellen/s hoch und zündet nach 300 Takten. Requisiten der Klasse 11 lösen sie nicht aus. Berührt sie einen Aktor oder eine Wand, geht sie sofort hoch.
- **Grenade Launcher:** Wurfbogen wie der Mörser mit 7,6 Zellen/s, auf dem Boden wie die Mine, aber ohne Annäherung. Der Zünder ist um bis zu 31/64 länger, gewürfelt.
- **Shockwave Generator:** kein Geschoss. Ein Ring um den Walker wächst mit 5,6 Zellen/s (verstärkt 6,6) von 0,6 auf 4 (5,6) Zellen und trifft bis 2,4 (0,8) Zellen darüber hinaus. Er schadet jeden vierten Schritt allen zwischen dem Radius beim vorigen Mal und dem äußeren Rand, wer weit draußen steht also mehrmals. Wer dichter am Walker steht als der Anfangsradius, bleibt verschont, ebenso, wer eine halbe Zelle unter der Mitte endet. Verstärkt sind es drei Ringe im Abstand von 0,1 s. Alle Maße kommen aus den Effekten 170 und 175 (Test `special_weapon_effects_and_models`). Gezeichnet wird er als Halbkugel in den beiden Farben des Effekts, wie im Original.
- **Gegner mit Art 9** (Waffe 3 in `M2C`) werfen dieselbe Granate. Ihre Druckwelle trifft auch andere Aktoren.

## Zielerfassung

Read in `FCopLAPD.exe` (`UpdateWalker` `0x446e00`) and measured in the running program (`tools/oracle/scenarios/lock.txt`), in this order in every step from the first one on, also while the walker transforms:

1. Without a target it takes the nearest actor less than 12 cells away and at most 12.5 degrees off its heading (`UpdateTargetLock` `0x45a240`, `FindNearestOtherTeamActor` `0x45a1b0`, cosine `0xF9EE`). Not its own team, nobody with one of the flags `0x20005` (crates, structures, lifts).
2. It lets go of a target that is gone, has one of the flags `0x20001`, is 12 cells away or more than 25 degrees off (`DropLostTarget` `0x45a2a0`, cosine `0xE804`).
3. The button takes the nearest other one by rule 1. When there is none, the target stays (`UpdateWalkerTriggers` `0x4452a0`).

- So one step without a target follows a lost one. Measured in mission 1: vehicle 71 gone at level time 840, turret 595 locked at 848. Test `a_step_without_a_target_follows_a_destroyed_one`.
- Distance and angle go from the walker to the origin of the actor's model (`actor+0x50`), of a turret that of its gun, on the ground (`DistanceIfInView` `0x43ba60`). The middle (`+0x5c`) only counts for aiming.
- The walker is the first in the list of actors: it goes by where the others stood after the step before. Test `a_lock_comes_and_goes_in_the_step_of_the_original` with recorded places.
- Walls do not count for the lock, only for the shot.
- Mission 2: at the start car 15 is locked at level time 112 (the 15th step), at the gate soldier 12 behind the wall, as soon as he walks into the cone. When that is changes from run to run, he picks his way at random. Test `the_first_locks_of_mission_2_are_those_of_the_original`. Car 15 is lost at level time 304, in the engine one step earlier: a path piece is up to 3 % longer in the program ([gegner.md](gegner.md)), so its vehicles are slower.
- A shot is aimed at the actor's middle (actor+0x5c; homing in `UpdateProjectile`, 0x4231d0). Every actor's middle is that of its model box as it stands and turns, so a parked vehicle's depends on where it faces: the way it will set off (`ChooseNextPathNode`, 0x440f70). A turret with a base is two actors (`InitTurretActor`, 0x41bf90) and the locked one is its gun, so shots and other turrets aim at the middle of the gun's model box as it stands, not at the middle of base and gun. Measured in the running program, mission 1, a rocket at turret 75: it ends at 100.922, the engine's at 100.912 (test `a_turret_is_aimed_at_the_middle_of_its_gun`).
- Ein Turmfahrzeug (Klasse 20) bekommt im Original seinen Turm als eigenen Aktor. Hat Byte 56 der Aktorfelder Bit 0 oder 6, ist dieser erfassbar, auch wenn die Aktorflags das verbieten. **Am laufenden Original gemessen** an der Kanone 358 der Sternwarte: die Mini-Gun zieht ihr je Schritt 1 ab. In `M2C` betrifft die Regel außerdem sechs kleine Türme mit 30 Trefferpunkten.
- Which of the two a shot at a path turret is aimed at, measured in the running program in mission 1 (step `middle` of the [oracle](../oracle.md)): with bit 0 or 6 the lock is on the gun, even when the vehicle could be locked on as well (242: both stand at the same place, seen from four sides), and `actor+0x5c` is the middle of the gun's model box as it turns (310: 736/8192 cell ahead and 528/8192 above its place). Without the bits it is on the vehicle, by the middle of the vehicle's own model box (lock and middle measured on 403, the middle also on 349), however the gun turns. Tests `a_path_turret_is_aimed_at_the_middle_of_its_gun`, `a_path_turret_with_a_bare_gun_is_aimed_at_the_middle_of_its_vehicle`.
- Own hit points on the gun of a path turret (class 20, bit 0 of byte 56): the program has the case (`TurretPartHandler`, 0x4253c0, keeps such a hit on the gun), but none of the 147 class 20 records of the 15 maps sets the bit (test `no_path_turret_has_a_gun_with_hit_points_of_its_own`), so the engine gives the gun no body of its own. Read from the program, not measured: the vehicle also writes its own hit points over the gun's at every update (`PathTurretHandler`, 0x425710, message 6), so even with the bit only a single hit larger than what is left would take the gun off alone.

## Treffer und Schaden

- Die Mini-Gun prüft nur, ob Boden oder Wand zwischen Walker und erfasstem Ziel liegen. Ohne Ziel richtet sie nichts an.
- Raketen und Granaten enden am ersten Körper, an Boden, Wand oder am Ende ihrer Reichweite.
- A shot that crosses a wall ends at the point where its way meets the wall, not at the end of the step behind it (`RaycastWorld` `0x454790`, test `a_shot_hits_a_wall_at_the_wall` in `tests/test_sides.cpp`).
- Ground under a flying shot (read in the program, `UpdateProjectile` `0x4231d0`, `GroundHeightBelow` `0x453ef0`): only the spot where a step ends is tested, against the map's faces, not against lifts or decks. The ground is the highest face up to 1/16 cell over the shot, else the lowest face of the cell, else height 0. A shot below it ends half way along that step. A raised floor over the shot therefore does not count while there is a face under the shot (test `a_rocket_flies_under_a_raised_floor`). Lobbed shells and instant shots test the whole line (`RaycastWorld`).
- Flächenschaden fällt linear bis zum Radius auf null, ganzzahlig abgerundet. Der Abstand ist waagrecht gemessen, längere Achse plus halbe kürzere, die Höhe zählt nicht (Programm). Er trifft jeden, auch den Spieler selbst.
- Ein Aktor mit dem Flag `0x80` nimmt keinen direkten Schaden, mit `0x200080` auch keinen Flächenschaden.
- Zerstört ist ein Aktor erst **unter** null Trefferpunkten. Er verschwindet aus der Szene und hält niemanden mehr auf.
- Der Spieler hat die 5000 Trefferpunkte seines Aktors, auf "normal" ein Viertel mehr (Schwierigkeit).

## Schwierigkeit

Die Stufe aus dem Menü (0 schwer, 1 normal, 2 leicht, gezählt wie dort) gilt für den ganzen Einsatz (am Programm abgelesen).

| | schwer | normal | leicht | Test |
|---|---|---|---|---|
| Panzerung und Munition des Spielers, auch Nachschub und Verstärkung | wie in den Daten | ein Viertel mehr | die Hälfte mehr | `the_difficulty_scales_ammunition_and_armour` |
| Sturzschaden als Anteil der Panzerung | ganz | 4/5 | 2/3 | `walker_jumps_ducks_and_takes_fall_damage` |
| Walker im Wasser | ertrinkt | wird zum Hover | wird zum Hover | `water_drowns_the_walker_on_hard_only` |

- Die Skripte lesen die Stufe in Variable 2: sie entscheidet, welche Aktoren es gibt, und stellt Trefferpunkte ein. Belegt an `M1A1`: die Stationen 104 und 293 nur auf leicht, die Gunships 82, 25 und 168 mit 1500, 1000 und 800 Trefferpunkten (`mission_5_follows_the_difficulty`).
- Ertrinken: der Walker sinkt je Schritt um 0xC0 (1/8192 Zelle), kann noch hinauslaufen und ist 0x3800 unter der Fläche verloren, ohne Wrack. Die Engine zeigt dafür kein eigenes Bild.

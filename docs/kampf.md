# Kampf: Waffen, Ziele, Schaden, Gegner

Code in `engine/sim/combat.cpp` (Waffen, Geschosse, Schaden, Berührung), `engine/sim/combat_guns.cpp` (Flamme, Kettenblitz, Schild), `engine/sim/combat_heavy.cpp` (Strahl, Drohne), `engine/sim/combat_special.cpp` (Mine, Granate, Druckwelle), `engine/sim/gun_view.cpp` (deren Aussehen), `engine/sim/enemies.cpp` (Gegner) und `engine/data/actors.cpp` (Felder). Die Regeln sind am Programmcode von `FCopLAPD.exe` abgelesen, die Werte stehen in den Missionsdateien. Sie sind **nicht** am laufenden Original nachgemessen. `tests/test_combat.cpp` prüft das Verhalten an einem künstlichen Schießstand und die Werte an allen Karten, `tests/test_enemies.cpp` stellt je Gegnerklasse einen Aktor aus `M2C` auf eine ebene Fläche. Felder und Offsets: `formate.md`.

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
- `-weapons <Gun> <Heavy> <Special>` gibt die Wahl von außen vor, gezählt wie im Menü (`architecture.md`).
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

**Abschusspunkt** (am Programm abgelesen und an Aufnahmen des Originals geprüft): jeder Schuss des Walkers verlässt Punkt 0 eines der beiden Armgeschütze, rechts 0,25 Zellen neben der Mitte, links ebenso weit, etwa 0,75 Zellen über den Füßen. Der rechte Arm ist dran, wenn das, was die Waffe noch hat (verstärkte Schüsse vor der Munition), vor dem Schuss gerade ist, sonst der linke. Das entscheidet, was ein Schuss streift: auf der Rampe in Mission 1 geht der Torpedo vom rechten Arm am Schild in die Seitenwand, der vom linken kommt vorbei (Tests `heavy_shots_leave_the_arms_in_turn` und `scene_pictures_from_fixed_camera_points`). Die Engine macht das bisher nur bei den Heavy-Waffen. Mit dem Cheat der Unverwundbarkeit verbraucht sie keine Munition und bleibt darum bei einem Arm.

**Kick of the arm** (program: `FireWeapon`, 0x459179, `UpdateWalkerAim`, 0x447329): a heavy shot starts 132 ticks in which the arm that shot stands back along its axis, 8 ticks a step. It goes 1/512 of a cell a tick for 44 ticks and comes home at 1/1024, after the walker's arms are placed and before it fires, so the next shot can leave from a kicked arm. Measured in the running program, mission 1: the muzzle moves on the screen as in the engine, within a pixel (test `heavy_shot_kicks_its_arm_back`).

**A new shot and its muzzle effect** (program: `SendMessageToActiveActors`, 0x43a8c0, `ComputeEffectPlacement`, 0x42c850, at 0x42ca04): the actors of a step are listed before they are updated, so a new projectile first flies in the next step, and it is not seen in the step it is fired. An effect on an actor sits at the point its definition names in byte 0x1E, 255 (every muzzle effect of the walker rocket) the middle of the model in its current frame, about 0.127 cells ahead of the rocket's origin; the glows of class 87 stay at the actor. The point is 0 to 3 for a mount of the model, anything else its middle (`GetEffectAnchor`, 0x42c4d0); a definition with 255 takes the point of the effect before it in the chain, and the point turns with the model only with flags 0x4 or 0x100 of word 0x32, else it keeps the axes of the map. A shot's hit effect is made on the dying shot, so it has the same rule. The engine does this for the muzzle effects of every shot with a model, the walker's and the enemies', and for their hit effects (tests `an_effect_sits_at_the_point_its_definition_names`, `a_heavy_shot_starts_at_the_gun_and_flies_a_step_later`). Measured in the running program, mission 1, steps 1 to 8: rocket and muzzle disc within 2 pixels (tests `a_heavy_shot_starts_at_the_gun_and_flies_a_step_later`, `a_glow_stays_at_the_actor_and_a_disc_at_its_middle`). Measured the same way for the hit of the first heavy rocket (within 2 pixels once both burst at the same place; the program's rocket dies at z -127.000, the engine's 0.064 cells further) and for the muzzle ring of turret 217 (the model's middle is the same to 0.007 cells; on the screen the ring is 1 to 3 pixels off, before 9). Every new shot waits that step, the walker's and the enemies': measured in the running program, a mortar shell (special) is at the gun and not seen in the step it is made, only its smoke, and a turret's shot is made in the step of `FireEnemyWeapon` and has not moved yet; no gun weapon makes a projectile (test `special_and_enemy_shots_fly_a_step_later`). Not done: hits and muzzles of beams without a shot stay at their place, and the turret's rocket starts about 0.2 cells off the program's.

**A shot against an actor** (program: `TestActorPair`, 0x450190, `TestBodyOverlap`, 0x44f640): there is no ray to an actor. After all actors have moved, the shot's model box, turned as it flies, is tested against the part boxes of the other model, after a rough test of radius and half height; the shot bursts where it stands at the end of that step, not where its way entered. It is the test the walker's body uses too (`World::push`, `World::in_solid`), with the actor's own matrix: the boxes move, turn and tilt with it and are those of the frame shown. A turret is two actors, base and gun, and both are met. Every actor the shot overlaps at the end of that step takes its full contact damage, a spent shot too (`TestCrossListPairs`, 0x4503d0, `HitActor`, 0x41a770): the base hands the hit on to the gun (`ItemHandler`, 0x41ce30), which keeps the hit points (`TurretActorHandler`, 0x41bc60), and a part of a carrier or path turret without hit points of its own hands it to its owner (`TurretPartHandler`, 0x4253c0). So a walker rocket of 25 takes 50 from a turret or carrier when it is in two parts (running original, mission 1: turret 75 from 50 to 0, carrier 27 from 60 to 10, test `a_rocket_in_two_parts_of_an_actor_hits_each`). The blast counts the actor once. Not done: a turret of a class 20 path turret with its own hit points (bit 0 of byte 56) has no body of its own in the engine. The engine keeps a box set per part; the walker still runs into the first part of an actor only, and only with flag `0x40`. Measured in the running program in mission 1 with a rocket: parked cars at east 138.374 (engine 138.377), turret 217 at 120.243 (120.238), turret 75 at 100.922 (100.932), vehicle 71 at (103.298, -83.515, 0.219) (103.331, -83.524, 0.238, with the engine's ground test off: its rocket flies 0.03 cells higher, because the walker's arm does not lean yet, and ends on the raised floor before the vehicle). Turret 75's rocket flies 0.19 cells lower in the engine than in the original: the original aims at the middle of the gun, the engine at the middle of the box around base and gun; with the original's aim point it ends 0.011 cells from the original's. Tests `a_rocket_bursts_where_its_box_meets_a_prop`, `a_shot_meets_a_body_where_it_has_turned_and_moved_to`.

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

- Ohne Ziel sucht der Walker in jedem Schritt den nächsten Aktor, der höchstens 12 Zellen entfernt und höchstens 12,5 Grad neben der Blickrichtung steht.
- Ein erfasstes Ziel bleibt bis 25 Grad. Die Taste "Ziel wechseln" nimmt ein anderes.
- Kein Ziel sind das eigene Team und Aktoren mit einem der Flags `0x20005` (Kisten, Aufbauten, Lifte).
- Gelände verdeckt die Erfassung nicht, nur den Schuss.
- A shot is aimed at the actor's middle (actor+0x5c; homing in `UpdateProjectile`, 0x4231d0). A turret with a base is two actors (`InitTurretActor`, 0x41bf90) and the locked one is its gun, so shots and other turrets aim at the middle of the gun's model box as it stands, not at the middle of base and gun. Measured in the running program, mission 1, a rocket at turret 75: it ends at 100.922, the engine's at 100.912 (test `a_turret_is_aimed_at_the_middle_of_its_gun`).
- Ein Turmfahrzeug (Klasse 20) bekommt im Original seinen Turm als eigenen Aktor. Hat Byte 56 der Aktorfelder Bit 0 oder 6, ist dieser erfassbar, auch wenn die Aktorflags das verbieten. **Am laufenden Original gemessen** an der Kanone 358 der Sternwarte: die Mini-Gun zieht ihr je Schritt 1 ab. In `M2C` betrifft die Regel außerdem sechs kleine Türme mit 30 Trefferpunkten.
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

## Geschosse im Bild

Code: `add_shots` in `engine/sim/gun_view.cpp`, die Schweife in `engine/sim/effects.cpp`.

- **Modell:** ein fliegender Schuss zeigt das Modell aus Steckplatz 0 seiner Waffe (Klasse 98 und 99), verstärkt das aus Steckplatz 3. Die Vorderseite zeigt in Flugrichtung; Granaten, Minen und Mörsergeschosse bleiben dabei waagerecht. Schüsse, die sofort treffen (Mini-Gun), Schild, Strahl und Waffe 35 haben keines. Belegt an allen Karten, die Nummern an `M2C` (Test `weapons_name_the_models_of_their_shots`).
- **Bild am Schuss:** ein Bild aus der Folge des Mündungsfeuers (Klasse 93) fliegt nur mit dem Flag `0x100` mit: bei der Flare ja, beim Mörser nicht, dort bleibt es als Rauch am Walker (im laufenden Original ebenso). In der Engine gilt das für das Licht der Bogenschüsse.
- **Drall:** mit Flag 8 der Waffe (Spieler) oder Block-Flag `0x2000` (Gegner) dreht sich der Schuss um seine Flugrichtung, 64 von 4096 je Takt. Am Programm abgelesen, nicht im Bild verglichen.
- **Schweif:** führt die Folge des Mündungsfeuers zu einem Leuchten (Klasse 87) mit Punktabstand, zieht der Schuss daran ein Band hinter sich her, additiv. Nach dem Ende des Schusses verblasst es (Test `shots_draw_the_trail_of_their_muzzle_effect`, Mörser in `M2C`).
  - Ohne Bit 4 in Wort `0x56` der Definition ist jedes Stück ein Viereck mit dem Rauchstreifen aus `Cbmp` 10 (ab Texel 144/84, 19x64), getönt mit der Farbe des Leuchtens (Programm: `DrawGlows` `0x448970`, Tabelle `0x48c568`). Mit Bit 4 ist in der Mitte die Farbe des Leuchtens, an den Rändern schwarz.
  - Mit Bit `0x10` bleibt der Ausstoß stehen, wo er entstand, statt mit dem Schuss zu fliegen (`UpdateGlows` `0x449430`). Das hat nur Leuchten 79, das an der ersten schweren Waffe des Walkers hängt: sein Rückstoß, mit halber Drehung gegen die Schussrichtung. Sein Ausstoß zählt die Zeit vor dem neuen Punkt herunter und lebt 0,1 s, darum hat er nur einen Punkt: ein Band vom Ursprung dorthin, solange er brennt, danach nur noch das Flammenbild (Flag 2), ein dunkler olivfarbener Dunst links unter der Mündung. Am laufenden Original Schritt für Schritt abgelesen (Oracle-Schritt `glows`): 614/8192 Zellen und 15 weniger Rot je Schritt, beim 7. Schritt (32,32,0), beim 8. schwarz, dann weg (Test `walker_rocket_trail_is_dark_red_smoke`). Der Schweif hinter der Rakete ist allein Leuchten 80.
  - **Zeit und Tempo eines Leuchtens** (`UpdateGlows` `0x449430`, Farbschritt `0x4498d0`): die drei Dauern zählen 1/4800 s, das Tempo ist `w * 300 / (16 * 8192)` Zellen je Sekunde, auch bei der Flamme einer Waffe (gleiche Reichweite, kürzer und schneller). Die Farbe läuft ganzzahlig: je Schritt `(Ziel - Start) * 4096 / Dauer * 8 >> 8` je Kanal, die nächste Stufe beginnt, wenn alle drei da sind, eine Dauer unter 16 gilt einen Schritt. Punkte entstehen vor dem Schritt aller Punkte. Am Original verglichen beim Raketenschweif (Leuchten 80) und einem Gegnerschweif von Zuma Beach (Leuchten 227), Test `glow_ribbons_fade_at_the_programs_pace`.
  - Mit Flag 2 in Wort `0x56` steht auf jedem Punkt das Bild 10, so breit wie das Band dort (Flammen am brennenden Schutt, Leuchten 117). Es steht zum Betrachter, um einen Zufallswinkel gedreht: `DrawDecal` `0x4373e0` projiziert bei Decals mit Flag 4 nur die Mitte. Dasselbe gilt für die Bilder der Klasse 93.
  - Ein solches Bild addiert Texel mal Farbe / 128, und ein Kanal über 127 zählt wie 127 (Aufbau des Software-Polygons `0x40d911`; an einem Sprite mit Grün `ff` und Blau `7f` im laufenden Original nachgemessen). Die Engine zeichnet Bilder mit verdoppelter Farbe und kappt sie deshalb bei 127 (Test `pictures_face_the_camera_and_stop_at_half_colour`). Brennender Schutt ist mit dem Original verglichen, mit Testdaten, in denen die Trümmer eines Turms in Mission 1 die Flamme ziehen.
  - A picture is sorted half a cell (`0x100`) nearer than its middle (`DrawDecal` `0x4373e0`), so the flame of a hit shows in front of the wall the shot struck. The engine moves it that far towards the eye, with the same size on the screen.
- Rakete, Mörsergranate und ein Turmschuss in Mission 1 sind mit dem laufenden Original verglichen.

## Effekte ohne Bild

Am Programm abgelesen, gezeichnet in `add_particles` (`engine/sim/effects.cpp`). Alle Formen sind additiv und zeigen ihre Farbe doppelt so hell. Fusionstorpedo und Erschütterungsstrahl sind in Mission 1 mit Aufnahmen des laufenden Originals verglichen (`docs/oracle.md`, Schritt `weapons`).

- **Klasse 89, eine Lichtscheibe** je Instanz, keine Partikel. Radius aus Feld `0x34` (512 je Zelle; 0 und negativ vom Modellradius dessen, woran sie entsteht, `docs/formate.md`), Wachstum `0x38`, Ecken `0x36` (4 bis 20). Die Mitte geht von der Farbe `0x3e` nach `0x41` (in `0x3a`), der Rand von `0x44` nach `0x47` (in `0x3c`); mit Flag 1 (`0x56`) pendeln beide hin und her. Flag 4: statt der Scheibe ein Stern aus schmalen Spitzen, Breite Radius >> `0x52`. Flag 2: der erste Keil jedes Viertels ist `0x52` + 1 Ecken breit. Sie lebt `0x20` (65536 je Sekunde), ohne Dauer so lange wie das, woran sie entstand, und geht mit `0x100` mit ihm. Die Farbe wird erst über die Fläche verlaufen und dann verdoppelt: Die Mündung des Torpedos ist außen orange und innen gelb wie im Original. Blau verläuft dabei nicht: im Software-Renderer des Originals hat die ganze Scheibe das Blau des Randes (an geänderten Definitionen im laufenden Programm gesehen).
- **Klasse 92, ein wachsender Ring** (Flags `0x52`): vom Radius `0x4c` mit dem Tempo `0x34` bis `0x38`. Eine Beschleunigung `0x36` bremst, unter 4096 wird das Tempo auf 4096 gesetzt. Ein Band der Breite `0x3a` von Farbe `0x42` innen nach `0x45` außen, mit Flag `0x10` zwei Bänder mit `0x42` in der Mitte. Flag `0x200`: gestrichelt. Alle Kanäle verlieren gleich viel, so dass der stärkste nach `0x48` aus ist. Flag `0x40`: statt des Rings eine Kugel mit Verlauf, mit `0x80` nur die obere Hälfte.
- **Lage eines flachen Rings** (`ComputeEffectPlacement`, einmal beim Entstehen): Winkel `0x3e` 1024 liegt waagrecht, 0 steht aufrecht, `0x3c` dreht um die Senkrechte, unter 0 gilt ein Zufallswert. Mit den Flags `0x104` (Definition `0x32`) zählen die Winkel von der Richtung dessen aus, woran der Effekt entsteht. So stehen die Mündungsringe der Gegner (220 bis 228) und des Walkers (81, 112, 117) quer zum Schuss und neigen sich mit ihm (Test `effect_class_92_is_a_growing_ring_or_ball`). Ein Turmschuss und die Startrakete in Mission 1 sind Schritt für Schritt mit dem laufenden Original verglichen.
- **Start of an enemy shot** (program: `FireEnemyWeapon`, 0x44d960, `GetPartPoint`, 0x429830): every shot leaves point 0 of the model of the part that fires, in the frame the part shows, with the muzzle ring at the same place. Aim and the check for walls start there too; a gun with flag `0x20` takes points 1 and 0 in turn. An actor aims, turns, chooses its target and homes at the target's middle (`+0x5c`), for the player the middle of the legs' box of the frame shown (walker 189/512 cell above the feet, hover 88/512 above and 168/512 behind; turret 217's rockets reach the walker of mission 1 at 0.368 above its feet in the running original, test `an_enemy_aims_at_the_middle_of_the_walker_and_the_hover`); a shot meets the walker by the same test as an actor (`TestBodyOverlap` 0x44f640): its box against the model box of the legs, and of the cockpit, which is an actor of its own that hands hits on (`WalkerTurretHandler` 0x4479f0), both of the frame shown; standing 132x189x164/512 and 102x85x198/512 half sizes. Walls and actors meet another box, the one `UpdateWalkerBodyBox` builds. The cockpit's lean is left out. Test `a_passing_shot_meets_the_walker_and_the_hover_up_to_their_boxes`. A tilting gun turns as a whole about its origin, model and shot start together, by the line from the middle of its own model as it stands to the middle of the target's; a turret turns left and right from the same point (`UpdateTurretActor` 0x41c3e0, mounted guns `UpdatePathTurret` 0x4258d0, test `a_tilting_turret_shoots_from_its_pitched_gun`, launchers of turret 217 compared pixel for pixel with the running original). Carriers (class 28) and pop-up turrets count the same; a hidden pop-up looks from where it would come out (tests `enemy_shot_starts_at_the_gun`, `enemy_*`). Which guns a wall holds back depends on the weapon type (0x44d960): 1 to 3, 7, 15, 16, 18, 19 and 21. The types 8 to 14 and 17 are let go with a wall in between, their shots end at it on their own (test `enemy_wall_holds_back_only_the_checked_types`); 4, 5, 6 and 20 are never blocked, sector neither, and type 8 not while its actor moves: then it is not aimed and leaves with the actor's way (`LaunchProjectileSpread`, 0x44d7c0, test `enemy_moving_type_8_knows_no_sector`; assumption: at the actor's speed and falling like a grenade, no map has such a gun). No damage in a radius asks for a wall: a shot's splash and the shockwave (`DamageActorsInRadius`, 0x42f170) and the shield balls of the walker and of actors (`UpdateBeamSphere`, 0x44c5e0) reach through it. A flame stream is cut at a wall: each step `FlameHitCallback` (0x44b2b0) goes through the flames of one shooter, newest first, casts a ray from the stream's gun point to the newest, then from flame to flame, and ends the first one whose ray hits; that one still burns what it touches, the older ones burn nobody that step. A flame's touch itself asks for no wall. The gun point is where the stream began: `FireFlameStream` (0x44ae10) sets it once, however far the gun moves while it fires on (measured in the running original at the start of mission 1: 8 cells of walking, same point), so a gun that steps behind a wall loses the whole stream. A flame that ends this way, or ten steps after it has burnt somebody, takes all older ones with it (`UpdateGlows` 0x449430, read from the program). Tests `walls_stop_flames_but_neither_splash_nor_a_shield_ball`, `a_flame_stream_ends_when_its_gun_steps_behind_a_wall`, `a_flame_that_has_burnt_out_takes_the_older_ones_along`. A shot that fire sector or wall block when it is let go goes back into the burst, unloads the gun and sets its timer back 0 to 255 ticks (0x44d960): the retry comes a whole delay and that much later, on a gun with flag 0x20 from the other point, and close to the gun only one of the two may be inside the sector (test `enemy_blocked_shot_waits`). Only asking does not cost that: a hidden pop-up, and marker 1 of a firing animation. The arc types 4 and 20 are never blocked, by no sector and no wall (test `enemy_shell_knows_no_fire_sector`).
- **Klasse 88 ist ein Strahl** (Programm: `BeamEffectHandler`, 0x43f1a0), kein wiederholter Untereffekt: gezackte Linien aus einer Mitte (Test `effect_class_88_is_a_beam`). Wiederholen und Verketten teilt er mit den anderen Klassen.
- **Klasse 93** ohne Bild in den Daten: ein runder Lichtpunkt (vermutet).
- Vermutet: die erste Farbe einer Kugel liegt oben. Nicht gebaut: die Geschwindigkeit der Klasse 89 (zwei Definitionen) und die Viertelbögen (Flag `0x400`) der Klasse 92.

## Debris (class 90)

Debris is not particles: it is the faces of the model that breaks, textured and coloured as they were, tumbling (`CreateDebrisEffect` 0x4383b0, `EmitModelDebris` 0x4388a0, `InitParticleVelocity` 0x437b20, `UpdateParticleMotion`, `DrawDebris` 0x438140). Built in `engine/sim/debris.cpp`, tests `debris_is_the_faces_of_what_broke` and `a_broken_turret_burns_where_its_pieces_land`. A turret of mission 1 (actor 90 of `M2C`) is compared with the running original: the same parts fly (the yellow gun barrels among them) and they are gone after about 50 steps in both.

| Field | |
|---|---|
| `0x34` | effect where a piece ends; about half of the faces show it |
| `0x35`, `0x36` | effect so many pieces drag along (the burning debris), -1 all |
| `0x38`, `0x3a` | speed away from the model's origin, from `0x3a` up to `0x3a` + (`0x3a` - `0x38`); upward part always positive |
| `0x3c`, `0x3e` | push on top, along the angles `0x40` (around) and `0x42` (above the level) |
| `0x44`, `0x46` | spin, about two axes |
| `0x48` | gravity in percent of 1280 to 1528, signed: below 0 the pieces rise |
| `0x49` | number of faces, 0 all, at most 50; 200 pieces live at once |
| `0x4a` | flag 8: the model flies in one piece; flag 4: no speed up or down |
| `0x20` | life, plus up to 255 ticks; 0 until it comes down |

Proven on the program: the fields and how the pieces are made and moved. Guessed: angle `0x40` runs from east towards north, a face shows from both sides, the floor is the one under the model for all its pieces. Not built: flag `0x10` (the model flies apart as fragment actors, `CreateDebrisActor`) is treated as the faces, and the spin and speed the source passes on.

Showers of points (class 94) are flat squares of 1 to 7 pixels in the original too (`DrawShowerPoints` 0x42aaa0).

## Effekte, Töne und Wracks

- Ein Schuss zeigt das Mündungsfeuer und spielt den Ton seiner Waffe, ein Treffer zeigt den Treffereffekt. Welche Nummern das sind, steht im Waffenblock (`formate.md`).
- **Size of a shot's hit:** a shot dies where it strikes and its hit effect is made at that dying actor, so a size of 0 (or a negative factor) counts from the radius of the shot's model (`CreateEffectSource` `0x42c620`), not from the half cell of what has no model. The disc of the Hypervelocity Rocket (effect 83) starts small that way. Compared step by step with the running original at the start of mission 1: same size and place, and the flame (effect 84) shows. The engine moves a new shot one step earlier than the original, so its hit comes one step sooner. Test `a_shot_hit_is_sized_by_the_shot`.
- **Effektbank** (am Programm abgelesen, Test `the_players_hits_show_the_weapons_bank`): dieselbe Nummer gibt es in zwei Bänken. Mündungsfeuer und Treffer des Walkers kommen aus Bank 1 (Waffen), die der Aktoren aus Bank 0. Ein Treffer der Mini-Gun ist darum Effekt 21 der Bank 1, drei gelbe Punkte, und nicht das Feuerbild 21 der Bank 0.
- **Schauer** (Klasse 94, Blut und Funken): Anzahl, Tempo, Winkel, Schwerkraft, Widerstand, Farbverlauf und Punktgröße stehen in der Definition (`formate.md`). Gezeichnet wird deckend in Bildpunkten, doppelt so hell wie gespeichert (am laufenden Original gemessen), ein Punkt am Boden ist weg.
- Ein Aktor mit Schadenstabelle zeigt ihre Effekte, wenn er unter 3/4, unter 1/2 und auf ein Viertel seiner Trefferpunkte fällt, und beim Tod. **Ohne Tabelle vergeht er still**, gleich welcher Klasse. Nur ein zerrissener Fußsoldat (Klasse 26) zeigt dann die allgemeine Explosion 91 (am Programm abgelesen, Test `only_a_torn_soldier_explodes_without_a_table`).
- **Schadensart** (am Programm abgelesen, Test `the_kind_of_damage_picks_the_effect`): ein Aktor sammelt die Arten, die ihn treffen, und zeigt für jede den Effekt ihrer Gruppe. Nennt keine einen, kommt Gruppe 0. Ein fliegendes Geschoss, das einschlägt, und die Berührung mit dem Walker löschen die gesammelten Arten, Flächenschaden lässt sie stehen.
- **Fußsoldaten fallen erst um** (Klassen 26 und 27). Am laufenden Original nachgemessen (`M2C`, `docs/oracle.md`): die Dauer je Spur stimmt auf den Schritt (Spur 66 79 Schritte, 63 und 60 72), nach Spur 63 und 60 bleibt der Rest liegen, nach 66 nichts, Überfahren zerreißt im selben Schritt, act193 fällt ohne Explosion um. Solange die Todesanimation läuft, stehen sie still, halten niemanden auf, nehmen keine Treffer, sind kein Ziel und schießen nicht. Danach sind sie zerstört: jetzt erst kommen ihr Rest und das Skript für "zerstört und weg", das Skript für den Treffer läuft sofort. Am Programm abgelesen und an den Modellen von `M2C` geprüft (Tests `ways_soldiers_fall`, `a_shot_soldier_falls_before_it_is_destroyed`, `soldiers_draw_every_way_to_fall`, `what_tears_a_soldier_apart`):
  - Klasse 26 würfelt eine der Spuren 58 bis 67. Die 67 ist in jedem Modell leer, dafür nimmt sie 68. Nach 58 bis 63 bleibt der Rest liegen, nach 64, 65, 66 und 68 nichts.
  - Klasse 27 nennt ihre Spur in Feld 56, der Rest bleibt immer. Bei 255 (`act318`) gibt es keine Animation, sie wird sofort zu ihrem Rest.
  - Vorbei ist es, wenn das Bild mit dem Signal 3 kommt, das ist immer das letzte. Das sind 1,2 bis 2,1 Sekunden.
  - Klasse 26 wird ohne Animation **zerrissen**, wenn der Walker sie überfährt, wenn Flächenschaden des Spielers sie tötet (also durch jede Rakete und Granate) oder wenn sie auf minus das Vierfache ihrer Trefferpunkte fällt. Das Letzte gilt nur, wenn sie allein Schaden einer Art unter 2 genommen hat (Mini-Gun). Klasse 27 wird nie zerrissen.
  - **Stromtod:** hat Klasse 26 nur Schaden der Art 8 genommen (Elektrowaffe, Schild), zeigt sie Spur 42 und den Effekt 210, der Rest bleibt. Die Spur 42 hat in jedem Modell der Läufer das Signal 3 (alle Missionen geprüft).
  - Die Schadensart steht im Waffenblock (Byte 31). Die Flamme meldet fest 2, der Schild fest 8.
  - Die Effekte dazu stehen an eigenen Stellen der Schadenstabelle (`formate.md`). Nur beim Zerreißen ohne Eintrag kommt die allgemeine Explosion 91.
- **Klasse 5 mit Todesspur** (Feld 54, in `M1A1`, `M3B` und `LAX1`): die Klasse fährt oder läuft auf Wegen, in `M3B` sind es auch Figuren zu Fuß. Sie gehen denselben Weg wie die Fußsoldaten: sie bleiben stehen, spielen die Spur mit dem Effekt des Umfallens (Byte 1 der Tabelle), nehmen dabei keine Treffer und sind erst beim Signal 3 zerstört, mit dem Effekt des Todes und ihrem Rest. Am Programm abgelesen (`PathVehicleHandler` 0x424e60), nicht am laufenden Original nachgemessen.
- Was von einem zerstörten Aktor bleibt, liegt an seiner Stelle und hält niemanden auf.
- Höchstens 8 einmalige Töne und 8 Dauertöne laufen zugleich, je `Cwav` so viele, wie die Tontabelle erlaubt. Einmalige Töne sind zu hören, wenn sie höchstens 24 Zellen entfernt sind (vermutet). Lautstärke und Richtung werden nicht nachgebildet.
- **Walker** (am Programm abgelesen, Test `steps_hover_vehicles_and_the_supply_station_name_their_sounds`): die Spuren der Beine melden mit ihrem Signal (Bit 0x20, die unteren 3 Bit der Zustand), wann etwas klingt. Je Spieler gibt es einen Kanal. Der erste Schritt eines Zustands startet seine Schleife (Code 34 + Zustand, Zustand 6 spielt nur einmal Code 61), jedes weitere Signal desselben Zustands ist ein Schritt darauf (56 + Zustand). Ein anderer Zustand beendet die Schleife mit 50 + altem Zustand, Zustand 7 (Stehen) startet nichts Neues.
- **Schweber:** derselbe Kanal. Code 40 im Stand, 41 beim Fahren und Drehen, 42 beim Bremsen (dass diese Taste die Bremse ist, ist vermutet), vom Beginn der Verwandlung bis der Walker wieder steht.
- **Aktoren mit eigenem Ton** (Klassenfeld 13, in `M2C` Fahrzeuge, Türme und Läufer): Dauerton, solange der Aktor lebt und höchstens 17 Zellen entfernt ist, waagrecht gemessen (längere Achse plus halbe kürzere, Programm). Klasse 27 mit Flag `0x40` klingt nur beim Auf- und Abtauchen.
- **Versorgungsstation:** wenn sie zu bedienen beginnt, Code 33 (der Ton von Effekt 200, den das Original auf dem Bedienten erzeugt) und zwei blaue Ringe (Effekte 201 und 202), die am Walker hängen, kreiseln und in 40 Takten verblassen. Die Winkel, ihr Zuwachs, Farben, Radius und Breite stehen in den Definitionen, die Rechnung ist am Programm abgelesen und Bild für Bild mit dem laufenden Original verglichen. Solange sie bedient, steht die Kamera nah hinter dem Bedienten (`steuerung.md`). Um den Walker schlagen dazu 0,7 s lang gelbe Blitze (Effekt 200 selbst, ein Strahl der Klasse 88) aus dem ersten Anbaupunkt des Cockpits, mit einer PC-Aufnahme des Originals verglichen. Vermutet: die Engine zieht die Ringe eine Zelle zum Auge, damit die Wand neben der Station sie nicht verdeckt.
- Dauertöne wiederholen die ganze Welle, die Schleifenpunkte im `smpl`-Chunk liest die Engine nicht.
- Mit `-background` und `-script` wird kein Ton abgespielt. Jeder ausgelöste Ton steht als Zeile `sound <Code> wave <Nummer>` in der Ausgabe, ein Dauerton mit `loop` dahinter und `sound <Code> off`, wenn er endet.
- Höchstens 700 Partikel zugleich (im Programm 700 Punkte der Schauer). Die Zufallszahlen haben einen festen Startwert, gleiche Eingaben geben gleiche Bilder.

## Gegner

Ein Gegner hat bis zu vier Waffenblöcke (16 Bytes je Waffe, `formate.md`). Die Waffe selbst ist eine Definition der Klasse 98.

- **Ziel:** der Block nennt, auf wen er schießt: Klasse, Nummer, Gruppe, Team, mehrere Teams oder ein Flag (Zielart, `formate.md`). Der Spieler ist ein Ziel unter anderen. Am Programm abgelesen, getestet in `tests/test_sides.cpp`.
- **Auswahl:** das nächste Ziel. Mit dem Block-Flag `0x40` das mit dem höchsten Rang (Feld 11, höchstens 15), bei gleichem Rang das nächste. Mit `0x4000` sucht er vor jedem Schuss neu.
- **Sehen:** alle paar Takte (Block +14) sucht er in seiner Reichweite (+12) und seinem Suchkegel (+8). Im Modus 3 braucht er dabei freie Sicht. Er behält sein Ziel, solange es in Reichweite und im Haltekegel (+10) ist.
- **Wen ein Schuss trifft:** den Spieler immer. Andere Aktoren nur, wenn der Block das Flag `0x200` hat oder der getroffene Aktor selbst dieses Flag trägt (Feld 0). Nie den Schützen und keine Kopie desselben Erzeugers. Das Team spielt keine Rolle.
- **Flächenschaden** trifft alle im Umkreis, auch die eigene Seite und den Schützen, außer Aktoren mit einem der Flags `0x200080`. Er nimmt bis zum Radius gleichmäßig ab. In `M2C` schaden sich Gegner damit auch gegenseitig.
- **Schießen:** Salve (Feld Burst) mit dem Abstand "delay", danach "reload". Nachladen und Abstand laufen auch ohne Ziel: die geladene Waffe wartet, wer nach dieser Zeit wiederkommt, wird sofort beschossen (am Programm abgelesen, `0x44e5e0`, Test `enemy_gun_loads_without_a_target`; Klasse 27 lädt anders, unten). Ist der Schuss beim Loslassen verdeckt oder außerhalb des Sektors, wird die Waffe entladen und wartet erneut (oben, "Start of an enemy shot"), außer bei den Arten 4, 5, 6 und 20; eine Wand zählt nur für die dort genannten Arten. Ob er beim Winkel zum Ziel schießen darf, sagen die Block-Flags (am Programm abgelesen, `0x44d960`): `1` sperrt das Ziel bis 22,5 Grad voraus (Kosinus `0xec83`/65536), `2` das bis 22,5 Grad genau hinten, `4` alles dazwischen. Die meisten Geschütze haben `6` (nur nach vorn) oder `2` (alles außer hinten). Mit `0x800` muss der Kosinus 62000/65536 erreichen (18,9 Grad). Verglichen wird der Winkel im Raum, Höhe inbegriffen, zwischen der Blickachse des Gegners und dem Weg zum Ziel. Türme (Klassen 6, 8, 30, 36) mit Bit 2 in Feld 44, die ihrer Waffe folgen (1) oder selbst suchen (4 und Byte 33), und die Geschütze auf Trägern (Klassen 20, 28) mit Bit `0x10` in ihrem Byte (Feld 56 bis 59) neigen die Achse dem Ziel nach, höchstens 45 Grad und so schnell, wie sie sich drehen (`InitTurretActor` `0x41bf90`, `UpdateTurretActor` `0x41c3e0`, `InitTurretPart` `0x425530`, `UpdatePathTurret` `0x4258d0`). Fahrzeuge und Läufer auf Wegen neigen die Nase mit dem Weg, außer das Wegflag `0x100` hält sie waagerecht (`0x424bc0`). Test `enemy_fire_sector_takes_the_height_along`. Vereinfacht: die Engine nimmt die Steigung des Wegstücks, auch wo das Original die Nase nach dem Boden richtet, misst von der Mitte des Gegners statt vom Geschützrohr und zeigt die Neigung nicht im Bild. Vermutet: alle übrigen Gegner blicken waagerecht.
- **Abgeschaltet:** Block-Flag `0x100`. Ein Skriptbefehl schaltet die Waffe ein, das kommt mit den Skripten.
- **Geschosse:** wie beim Spieler. Die Typen 3, 18, 19 und 21 folgen ihrem Ziel, Typ 2 fliegt geradeaus und hält vor (unten), Typ 4 fliegt im Bogen, 10 bis 12 treffen sofort, Typ 14 stößt dieselben fliegenden Flammen aus wie der Flammenwerfer des Spielers (Test `flames_of_an_enemy_fly_before_they_burn` mit Soldat 83 aus `M3A`), Flächenschaden fällt bis zum Radius ab.
- **Vorhalten (Typ 2):** nur diese Art eines Aktors rechnet das Tempo des Ziels ein, die anderen zielen dorthin, wo es gerade ist. Am Programm abgelesen (`0x44cee0`): in Scheiben von 64 Takten rückt das Ziel um sein Tempo weiter und das Geschoss um seines, bis es eingeholt oder die Reichweite erreicht ist, höchstens neunmal. Gezielt wird auf die Mitte der letzten Scheibe. Ist das Geschoss mehr als 16 mal so schnell wie das Ziel, gibt es nur eine. Auf einen getarnten Walker geht es ohne Vorhalt. Tempo (Aktor `+0x84`, Positionseinheiten je Takt) und Richtung (`+0x78`) sind am laufenden Original an Walker und Fahrzeug nachgemessen. Test `only_weapon_type_2_leads_and_flies_straight`.
- **Flammen eines Aktors** (am Programm abgelesen, `0x44b2b0`): sie folgen nicht den Regeln seiner Geschosse. Sie verbrennen sein Ziel und dazu jeden einer anderen Seite (auch den Spieler), der auf jeder Achse höchstens 8 Zellen vom Brennenden steht, mit oder ohne Flag `0x200`. Klasse 25 verbrennt von jeder Seite, wer das Flag `0x80` trägt, nimmt keinen Schaden. Dasselbe gilt für die Flammen des Spielers. Test `flames_of_an_actor_burn_other_actors`. Ist der Werfer aus dem Spiel (`DeactivateActor` 0x43b170 löscht seine Nummer, `FlameHitCallback` entfernt dann den Strahl), verschwinden seine Flammen in der Luft und verbrennen niemanden mehr. Wer noch umfällt, ist noch da, und das Wrack des Walkers auch (`KillWalker` 0x447610). Am Programm abgelesen, nicht gemessen. Test `the_flames_of_a_destroyed_shooter_vanish_with_it`.
- **Feuerstöße der Kulisse:** nennt ein Block mit Typ 14 einen anderen Aktor als Ziel (Zielart 0), brennt er auf diesen zu, auch ohne den Spieler zu sehen. So arbeiten die Öfen von `M3A`. Der Spieler nimmt Schaden, wenn er im Strahl steht.
- **Mehrfachturm (28):** Türme mit eigenen Trefferpunkten sind eigene Ziele. Ist einer weg, fehlen sein Modell und seine Waffe, der Träger fährt weiter. Fällt der Träger, fallen alle.
- **Drehen:** Klassen 6, 8 und 30 mit der Geschwindigkeit aus Feld 40 (0 heißt fest), mit dem Flag `0x20` in Feld 44 höchstens 67,5 Grad zu jeder Seite. Ohne Ziel drehen sie zurück.
- **Auftauchen:** Klasse 27 wartet versteckt (Feld 46). Ist die Waffe geladen und würde sie den Spieler von oben sehen, kommt sie heraus, schießt nur dann, bleibt die Zeit aus Feld 48 und taucht wieder ab. Ohne Flag `0x20` dauert jede Wartezeit bis zur Hälfte länger. Heraus kommt sie über eine Animation ihres Modells (Spuren aus den Feldern 50 bis 53), über eine Fahrt um den Versatz (Felder 38 bis 44) oder beides. Mit Flag 4 dreht sie sich oben zum Spieler, mit `0x10` dreht sie sich oben im Kreis, mit Flag 2 nimmt sie versteckt keinen direkten Treffer, mit `0x40` hört man sie beim Auf- und Abtauchen (im Original als Dauerton, hier einmal je Bewegung), mit `0x80` wartet sie auf das letzte Bild ihrer versteckten Spur.
- **Schuss der Klasse 27:** Oben meldet ein Bild ihrer Spur (Marke 1), dass sie schießen darf, dann läuft die Schussspur (Feld 54), und deren Marke 2 lässt den Schuss los. Die Waffe lädt nur, solange sie gefragt wird: versteckt nach der Wartezeit, oben an der Marke 1. Vor dem Ende der Schussspur taucht sie nicht ab.
- **Skripte an Klasse 27:** Mit Flag 1 wechselt sie nur auf Nachricht 85 (0 abtauchen, sonst auftauchen). Nachricht 86 setzt das Tempo der Spuren unten und oben in Sechzehnteln (0 normal). In `M3B` und `M4A1`.
- Auch die 6 Fußsoldaten der Klasse 27 in `M2C` durchlaufen diese Zustände, zu sehen ist davon ihre Schussspur. Bei act415 ist die Spur zum Auftauchen ein Standbild ohne Ende, er steht dann nach dem Programm erst nach 60 s oben.
- **Im Weg:** Die Kästen eines Gegners auf einem Weg fahren mit und halten den Spieler auf, wenn er das Flag `0x40` hat (`steuerung.md`).
- **Kein Warten in `M2C`:** dort bremst ein Fahrer nicht für den Walker, er fährt mit seinem Tempo in ihn hinein. Am laufenden Original aufgezeichnet (Fahrzeuge aus dem ersten Einsatz, Walker davor): mit dem Flag `0x40` wird der Walker beiseite geschoben (je Schritt und Achse 0x24000 Schub) und nimmt Kontaktschaden, ohne das Flag bleibt er stehen und nimmt nur Schaden. Fahrzeuge bremsen nur hinter Körpern mit dem Flag `0x2000`, das hat der Walker nur in einem Teil der Einsätze (unten).
- **Wege:** Klassen 5, 20, 26 und 28 fahren auf ihrem `Cnet`-Netz, an Kreuzungen zufällig weiter (fester Startwert, also jedes Mal gleich), zurück nur in Sackgassen. Gesperrte Knoten lassen sie aus, sind alle gesperrt, warten sie. Läufer (26) bleiben stehen, solange sie den Spieler sehen. **First way** (program: `ChooseNextPathNode`, 0x440f70): the path record names a mode (byte 18, low four bits), a value (16), a range (14, cells * 512) and a chance in 4096 (12) to take any link all the same. Mode 0 takes any, 1 to 5 head for the nearest actor in range of a class, number, group, team or mask of teams, 9 to 13 away from it, 6 and 14 for the node of that number. A link weighs by the highest bit of its dot product with the way there, a tie is a coin toss. The actor looks along the way chosen: vehicles 111 and 219 of mission 1 face west as in the running original (tests `vehicles_of_mission_1_look_the_way_they_set_off`, `a_path_follower_sets_off_the_way_its_mode_says`). Later junctions do not use the mode yet, the original does.
- **Bremsen hintereinander** (**am laufenden Original aufgezeichnet**, Einsätze 1, 2, 5 und 8: jeder mitgeschriebene Aufruf von `BrakeForObstacle` passt zu diesen Regeln; die Tests in `tests/test_enemies.cpp` prüfen sie an gebauten Szenen, mit den aufgenommenen Zahlen):
  - **Hindernis** ist der nächste Aktor mit dem Flag `0x2000`, wenn zwischen den Radien beider Modelle weniger als 2 Zellen liegen, er höchstens 60 Grad neben der Fahrtrichtung ist und höchstens 0,625 Zellen höher oder tiefer (die halben Höhen zählen mit). Nur am Programm abgelesen, nicht gesondert aufgenommen: dass es der nächste ist, und dass, wer sich schon berührt, als Berührung zählt.
  - **Abstände** misst das Programm mit einer Näherung: die längere Seite plus 15/64 der kürzeren, ab der halben Länge 105/128 der längeren plus 76/128 der kürzeren, zweimal hintereinander für drei Achsen. Neben den Achsen ist sie bis zu 3 % länger, deshalb ist der Kegel unten bei einer Fahrt entlang des Rasters nur etwa 9 Grad weit. Aufgezeichnet: 13 Grad daneben und knapp unter 2 Zellen blieb ein Fahrzeug nicht stehen.
  - **Hindernis ohne Weg:** höchstens 16 Grad neben der Richtung (mit dieser Länge) und mit den Mitten unter 2 Zellen auseinander bleibt das Fahrzeug stehen (141 auf 0 in einem Schritt), ein Läufer (26) geht mit einem Viertel seines Tempos weiter (13 auf 3). Sonst geht das Tempo gegen die Hälfte (105, 87, 78, 74, 72, 71, 70 bei 141). Gemessen wird zwischen den Mitten der Modelle, also zählt auch der Höhenunterschied. Ein Bit 8 im Wegfeld 32 (bremst nie) ist nur am Programm abgelesen, stehende Fahrzeuge (`0x40`) bremsen nicht (aufgezeichnet).
  - **Hindernis mit Weg:** Tempo auf die Hälfte dessen, was der andere fährt. Auf demselben Netz mit demselben Zielknoten bremst nur, wer es weiter hat. Mit anderem Zielknoten bremst er nur für den, der von seinem Ziel kommt (Gegenverkehr oder schon einen Knoten weiter) oder dessen Ziel sein übernächster Knoten ist, sonst endet sein eigenes Bremsen. Bremst der andere schon, endet dessen Bremsen, damit sich zwei nicht gegenseitig festhalten.
  - **Dauer:** 300 Takte (1 s, 38 Schritte) nach dem letzten Mal, so lange wird das Fahrzeug nur langsamer. Feld 40 ist die Zunahme des Tempos je Takt, Feld 42 die Abnahme. Mit den Werten der Dateien ist beides nach einem Schritt vorbei.
  - **Der Walker** ist nur dort ein Hindernis, wo sein Aktor das Flag trägt: in `M1A1`, `M3A`, `M4A1` und den Precinct-Assault-Karten `ConFt`, `HK`, `JOKE`, `Mp`, `Slim`, nicht in `M2C`, `M3B`, `LAX1`, `LAX2`, `OV` und `Un` (in den Dateien nachgesehen, Test `which_walkers_vehicles_brake_for` an sieben Karten). Aufgezeichnet: in `M3A` wird ein Fahrzeug hinter ihm von 109 auf 54 langsamer, in `M2C` nicht. Zum Stehen bringt er es dort nicht, weil seine Mitte über der des Fahrzeugs liegt.
- **Erzeuger:** ein `Csac` setzt alle `Intervall * 5` Takte eine Kopie an seinen Platz, bis "gleichzeitig" leben, insgesamt höchstens "gesamt". Er kann auf ein Skript warten und lässt sich von einem Skript ein- und ausschalten (`formate.md`, Missionslogik).

- **Flugzeuge (9):** sie fliegen in der Kampagne wie in Precinct Assault (`sim/aircraft.cpp`, am Programm abgelesen):
  - Ein neues steht sofort auf seiner Wunschhöhe über Grund, mit Flag 2 16 Zellen höher, mit Flag 4 startet es vom Boden. Flag 8 setzt es an die Stelle aus den Feldern 60 und 62 statt an die seines Erzeugers.
  - Alle 3 bis 5 s sucht es sein Ziel, verfolgt es, weicht aus, wenn es zu nah ist, und gibt auf, wenn es sich zu weit von zu Hause entfernt. Dazwischen fliegt es Zufallspunkte um sein Zuhause an. Es schießt nur beim Verfolgen.
  - Der Weg zum Ziel wird in die Blickrichtung gemischt: beim Drehtempo 5120 höchstens 0,078 rad je Schritt, weniger, je besser die Richtung schon passt.
  - **Belegt** im Original (Orakel, Mission 7, Aktoren 187 und 249 aus `LAX1`): Starthöhe 3,26 Zellen, 4 Zellen/s, beim Steigen und Sinken weniger, Drehen um bis zu 3,2 rad/s. Tests `aircraft_of_the_campaign_fly`, `aircraft_with_a_place_of_its_own_starts_there`.
  - **Vereinfacht:** die Schräglage nimmt kein Tempo, kein Absturz beim Abschuss. Das Original hält Aktoren weit außerhalb des Bildes an, die Engine nicht.

### Die Gegnerklassen von `M2C`

"Ohne Skript" sind die Aktoren, die beim Start da sind oder aus einem Erzeuger kommen, der auf kein Skript wartet. Die wartenden schalten die Auslöser der Mission ein.

| Klasse | Was | Ohne Skript | davon schießen | Stand |
|---|---|---|---|---|
| 5 | Fahrzeug auf Weg | 20 (2 davon eigene) | 4 | fertig. 14 haben die Waffe abgeschaltet |
| 6 | stehender Turm | 31 | 26 | fertig. 4 abgeschaltet, 1 zielt auf einen anderen Aktor |
| 8 | Geschützturm | 9 | 9 | fertig |
| 9 | Flugzeug | 0 | | alle drei Erzeuger warten auf ein Skript |
| 20 | Turmfahrzeug auf Weg | 6 | 4 | fertig. 2 abgeschaltet |
| 26 | Läufer auf Weg (Fußvolk) | 6 und 3 Erzeuger | 8 | fertig |
| 27 | Schütze, taucht auf und ab | 17 | 17 | taucht auf, schießt, taucht ab |
| 28 | Mehrfachturm auf Weg | 1 | 1 | fertig |
| 30 | Turm mit Schadensstufen (Boss) | 3 | 0 | fertig: alle warten abgeschaltet auf ein Skript |

Ein Skript startet weitere (7 der Klasse 5, 14 der 20, 17 der 26, 10 der 28, 1 der 30). Skripte halten Aktoren an, schicken sie zu Knoten und schalten ihre Waffen (`formate.md`, Nachrichten).

## Die Bosse von Mission 1

Alles kommt aus Skripten und Aktordaten. **Belegt** (`tests/test_movers.cpp`):

- **Zwischenboss:** drei zerstörte Fahrzeuge des Erzeugers 117 bringen die Untertasse. Ab 900 Trefferpunkten schirmt sie sich ab, fliegt ihren Weg und zerschellt an der Mauer.
- **Boss:** steht der Spieler vor der Sternwarte, verlieren die Türme 110 und 345 ihren Schutz. Sind beide weg, öffnet die Kuppel 115, Kanone 358 und Schildblätter 155 erscheinen. Die Blätter zeigen ihren Schaden in vier Stufen, der Tod der Kanone gewinnt den Einsatz nach 6 s.

Vermutet: ein Aktor, der selbst keinen direkten Schaden nimmt (Flag `0x80`) und sich per Nachricht 50 geöffnet hat, hält keine Schüsse mehr auf. Ohne diese Regel fängt der Quader der offenen Kuppel fast alles ab, was zur Kanone fliegt.

## Zuma Beach

**Belegt** an `M3A` (`tests/test_movers.cpp`, `tests/test_mission.cpp`), die Reihenfolge steht in `durchspielen.md`:

- **Magnetfalle:** das Kraftfeld 284 (Klasse 31, Radius 9,2 Zellen) zieht zur Mitte. Seine Kraft wächst mit dem Quadrat des Abstands, am Rand ist sie am größten. Es geht aus, wenn die vier Anlagen am Rand zerstört sind.
- **Am laufenden Original gemessen** (`tools/oracle/scenarios/zuma.txt`): ein stehender Walker 3,51 Zellen vor der Mitte ist 100 Schritte später bei 1,44 und 200 Schritte später bei 0,91 Zellen, die Engine liegt je höchstens 0,03 Zellen daneben (`the_magnet_trap_of_mission_2_draws_to_its_middle_until_it_is_off`). Die ganzzahlige Formel des Programms trifft die Aufzeichnung über 300 Schritte auf die Einheit. Ab 0,65 Zellen stößt das Gerät in der Mitte den Walker auf 0,79 Zellen zurück, in beiden gleich. Nahe der Mitte zieht das Original durch seine Rundung von Süden her etwas stärker (16 bis 18 statt 15 Einheiten je Schritt), die Engine rechnet ohne sie: ein Rückstoß folgt dort alle 68 statt alle 77 Schritte.
- **Bilder:** Start, Generator, Tor, Arena, Schalter, Riesenpanzer und Turm liegen im Ausschnitt und in den Aktoren deckungsgleich mit dem Original. Im Radar des Originals fehlen Aktoren mit Flag `0x10` (die versenkten Türme um Panzer und Arena), seit FUT-5936 auch in der Engine. Marken mit blinkender Farbe zeigen sich je nach Takt.
- **Unterboss:** der Riesenpanzer kommt aus Spawner 65, hat 1200 Trefferpunkte auf Normal und vier Waffen, zwei davon einzeln abzuschießen.
- **Boss:** die Kanzel ist erst zu treffen, wenn Schild und Schaft des Turms weg sind. Dann fliegt sie ihren Weg ab, ihr Tod gewinnt den Einsatz.

## La Brea Tar Pits

**Belegt** an `M3B` (`tests/test_movers.cpp`, `tests/test_effects.cpp`, `tests/test_mission.cpp`), die Reihenfolge steht in `durchspielen.md`:

- **Tempelstatuen:** kommen als Requisiten aus Spawnern der Klasse 11 (`spawners_of_mission_3_put_up_props`). Unter jeder liegt ein Schalter.
- **Idol 346:** steht in zehn Ringen aus Licht (Effekt 232), die sich um zwei Achsen drehen. Sie hängen von Anfang an, das Skript nimmt sie ab, wenn alle vier Schalter gedrückt sind. Mit jeder Statue verschwindet einer der Funkeneffekte 235, 243, 245 und 247.
- **Boss 84:** 1500 Trefferpunkte auf Normal, Auslöser 230 startet den Kampf. Unter 1100 bekommt er Waffe 13. Vier Auslöserboxen (353, 358, 359, 362) steuern Tempo, Waffen und die fallenden Felsen (357). Sein Tod gewinnt den Einsatz nach 10 s.
- Die Statuen der Gruppe 22 um den Boss haben Flag `0x80`: sie nehmen keinen direkten Schaden und halten Torpedos auf. Mini-Gun und Mörser treffen ihn von (199,5, -82) aus.

Offen: eine Aufnahme der PS1-Fassung zeigt die Ringe um das Idol höher als die Daten der PC-Fassung. Am laufenden PC-Original ist das nicht verglichen, ebenso wenig der Rest dieses Einsatzes.

## Venice Beach

**Belegt** an `OV` (`tests/test_movers.cpp`, `tests/test_mission.cpp`), die Reihenfolge steht in `durchspielen.md`:

- **Elektrozäune:** die Pfosten sind Türme der Klasse 6 mit Waffe 3 (Typ 11), die mit Zielart 2 auf die Nummer des Nachbarpfostens zielen. Ihr Strahl ist der Blitz der Klasse 88 aus dem Mündungseffekt 230, er wechselt zwischen den zwei Aufhängungen des Modells (Waffenflag `0x20`). Der Strahl zeigt sich nur: tödlich ist die Box dazwischen, die Nachricht 60 an das Team des Spielers schickt. Schalter 437 und 448 stellen die Waffen ab.
- **Gefangener im Kasino:** vier Pfosten zielen auf die Gruppe 2, der auch der Spieler angehört. Schalter 116 schaltet sie ab und weckt den Boss.
- **Boss 455:** Mehrfachturm auf Netz 7 mit 5000 Trefferpunkten auf Normal. Er wartet am Kai, bis ihn ein Schuss trifft, und zieht dann endlos Runden von etwa 58 s. Boxen auf dem Weg setzen mit den Nachrichten 63 und 64, ob er zu erfassen ist, die Höhe geben die Knoten des Netzes: aufgetaucht -2,5, sonst -4 und -8. Sein Tod gewinnt den Einsatz nach gut acht Sekunden.
- **Minen:** auf seiner Runde räumt er sie selbst ab (Boxen 166, 167, 168 und 193).

Mit einer Aufnahme der PS1-Fassung verglichen: Zäune, Strahlen am Gefangenen, Kasino und U-Boot sehen gleich aus.

**Am laufenden PC-Original verglichen** (`tools/oracle/scenarios/venice.txt`, Bilder an denselben Stellen): der Elektrozaun 653/655 und die Zugbrücke 276/443 oben und abgesenkt sind deckungsgleich. Der Schalter 116 schickt das U-Boot in beiden auf denselben Weg: es taucht am Kai bei Ost 76,3 / Süd 99,8 auf (Engine 76,3 / 100,1) und wartet.

**Auf dem U-Boot stehen** (**belegt** am Original, `the_walker_stands_on_the_submarine_of_mission_4_and_rides_along`): Weg-Aktoren mit `0x4000` in Klassenfeld 32 und Türme mit `0x10` in Feld 44 stehen in der Bodenliste des Programms (`AddFloorActor`, 0x450a50). Der Boden ist die Decke ihrer Modellkästen (`3DBB`, bei mehreren ohne den ersten), und der Walker steht **eine halbe Zelle darüber**: gemessen am U-Boot (Kastendecke -1,53, Walker -1,03), am Aufzug 354 und an der Zugbrücke 443. Woher die halbe Zelle im Programm kommt, ist offen. Wer darauf steht, fährt mit und dreht sich mit (`MoveWithReferenceActor`), auch beim Abtauchen geht er mit nach unten. In der Engine: `World::deck`, `Player::ride`. Betroffen sind außer 455: die Türme 144, 145 und 147 in `M1A1`, 163 in `M4A1` und sechs Fahrzeuge in `Un`.

Offen:

- Die Brücken, Aufzüge und Stege der Engine tragen auf ihren Modellflächen, im Original steht man auch dort eine halbe Zelle über der Kastendecke. Nicht umgestellt.
- Solange der Walker auf dem wartenden U-Boot steht, bleibt es im Original 175 Schritte lang liegen und verliert keine Trefferpunkte, obwohl der Walker dabei getroffen wird (von wem, ist nicht gemessen). In der Engine trifft der Splash der eigenen Geschütze das Boot, und es fährt los. Warum das im Original nicht passiert, ist offen.
- Die Neigung des U-Boots (im Original leicht gekippt) zeichnet die Engine nicht.

## Schild der Gegner

Waffenart 13 bei einem Aktor (der Zwischenboss von Long Beach) schießt nicht. Jeder Aufruf schaltet eine Kugel um den Aktor für 120 Takte ein, so wie das Riot Shield, aber rundum und nie verstärkt. In jedem Schritt nimmt, wer von einer anderen Seite darin steht, den Schaden der Waffe, auch der Walker. Vom Spieler hält sie in jedem Schritt eines von acht Geschossen auf. Belegt am Programmcode (`FireBeamSphere` 0x44c1f0, `UpdateBeamSphere` 0x44c5e0), Test `an_enemy_shield_hurts_only_what_it_touches`, nicht am laufenden Original verglichen. Die Fußsoldaten-Sonderregel des Programms (Schaden 300 in einem von acht Schritten, sonst keiner) baut die Engine nicht.

## Teleporter und die Pfosten der Schlossschalter (Studio City)

- **Teleporter (Klasse 29):** wer in seinem Radius steht und darf, steht sofort am Ziel (`formate.md`), behält sein Tempo und fällt von dort auf den Boden. Das Bild blitzt weiß: 300, je Schritt 12 weniger. Ein Teleporter, der auf ein Skript wartet, ist ein Spawner und schläft, bis Nachricht 70 kommt. Am Original verglichen (`tools/oracle/scenarios/studio.txt`): Ziel und Blitz. Test `a_teleporter_of_mission_6_sends_the_walker_across_the_lava`. Die Kugel daneben trägt bis zu vier gelbe Ringe (Effekt 238, vier Wiederholungen im Abstand von 0,75 s), im Original und in der Engine gleich.
- **Spawner hören nur 70 und 71** (am Programm abgelesen, `0x44f2c0`). Studio City schickt einem die 60, sie verpufft.
- **Waffen mit Sichtmodus 0 schießen ohne Zielsuche.** Mit Waffenart 7 fliegt der Schuss dahin, wohin der Aktor zeigt, auch wenn der genannte Zielaktor fehlt (am Programm abgelesen, `0x44d960`). So arbeiten die sechs Pfosten an den drei Schlossschaltern: zwei Bahnen je Schalter, die die Auslöser 162 und 384 einschalten. Test `the_posts_at_the_castle_switches_of_mission_6_fire_straight_ahead`.

## LAX Spaceport

- **Katapult (Klasse 31, Kraftfeld eines Spawners):** das Feld ist nur da, solange seine Kopie lebt. Die Kopie fährt auf dem Weg ihres Netzes (Feld 16 an: Weg-Flags, 18 Tempo, 20 Höhe, 24 und 26 schneller und langsamer, wie bei Fahrzeugen ab Feld 32), das Feld folgt ihr (Programm `InitForceField`). Wer im Feld steht, fährt mit.
- **Klasse 27 kommt für den heraus, den sie sieht:** versteckt zählen die Sektoren des Geschützes (Block-Flags 1, 2 und 4) nicht, sie taucht auf und dreht sich erst dann (Programm `0x41d510`). Der Schuss selbst, beim Marker 2 der Schussanimation, prüft Sektor und, je nach Waffenart, Wand wie jeder andere (`0x44d960`, Test `enemy_popup_shot_keeps_its_fire_sector`).
- **Nachricht 67** setzt das Team (`vitals.team`) des Aktors, den sie trifft.

## Berührung und Tod

- Wer sich berührt, nimmt dem anderen dessen Kontaktschaden (Aktorfeld 6). Der Spieler teilt 1 aus, je Schritt. Mit dem Flag `0x80` nimmt ein Aktor nichts.
- Kontaktschaden wirkt je Schritt, bei Aktoren mit Flag `0x40` in jedem Schritt, in dem der Spieler aus ihnen gestoßen wird (belegt im Programm; die Laserstreifen in `M2C` kosten 100 je Schritt).
- Ein Aktor wird mit den Kästen des Modells berührt, das er gerade zeigt (belegt im Programm, `CollideWalkerWithContacts` 0x442e70). Eine abgeschaltete Lasersperre behält so nur ihre zwei Pfosten (Test `an_exchanged_model_is_touched_with_its_own_boxes`).
- **Überfahren:** Fußsoldaten haben 3 bis 5 Trefferpunkte und sind nach wenigen Schritten tot. Klasse 26 wird dabei zerrissen, Klasse 27 fällt um.
- **Minen** sind keine eigene Klasse. Vermutet: die Requisiten der Klasse 11 mit dem Modell `Cobj111`, 1 Trefferpunkt und Kontaktschaden 150. Sie wirken über dieselbe Regel.
- **Menschenmengen:** vermutet die Läufer aus den Erzeugern (bis zu 7 gleichzeitig).
- Panzerung auf null: nach zwei Sekunden beginnt die Mission von vorn, mit allen Gegnern. In Precinct Assault kommt nach vier Sekunden nur der Walker zurück (`precinct-assault.md`).

## Vermutet

- Die Schüsse der Gun- und Special-Waffen beginnen 0,6 Zellen über den Füßen und 0,3 Zellen vor dem Walker. Gegner zielen auf die Mitte des Beinmodells (Walker 0,369 Zellen über den Füßen, Hover 0,172 darüber und 0,328 dahinter, `Player::model_middle`).
- Ohne Ziel werfen Mörser, Flare und Granate 6 Zellen weit.
- Der Radius, mit dem ein Aktor die Mine auslöst, ist der des Quaders um sein Modell. Boden bis eine halbe Zelle über Mine oder Granate gilt als der, auf dem sie rollen.
- Von den beiden Farben der Druckwelle liegt die erste oben. Das Licht, das mit der Flare fliegt, hat 0,25 Zellen Radius. Die gesprungene Mine dreht sich um die Hochachse.
- Flamme und Schild berühren einen Aktor, wenn sie seinen Quader erreichen. Das Original rechnet mit einem Radius je Aktor.
- Die K-9 Drone bezahlt mit den Trefferpunkten vor dem Biss. Im Original hängt das an der Reihenfolge der Aktoren. Das nächste Ziel sucht sie nur vor dem Walker.
- Der Strahl trifft, wer mit seinem Quader so nah an ihm steht, wie er am fernen Ende dick ist. Das Original rechnet mit einem Radius je Aktor. Seine Helligkeit ist an einer Aufnahme gemessen.
- Die Schläge des Schilds enden in der Mitte des Gegners, im Original an einem zufälligen Punkt seines Modells. Ein vom Schild gestopptes Geschoss zeigt seinen Treffereffekt.
- Ein Treffereffekt, dessen Bild es in den Daten nicht gibt (Nummer 2), ist ein runder Lichtfleck.
- Körper eines Aktors ist der Quader um sein Modell, der Flächenschaden misst zu dessen Mitte. Körper haben die Klassen 5, 6, 8, 9, 11, 20, 25 bis 28, 30 bis 33, 36 und 37.
- Der Spieler ist für Treffer und Berührung ein Quader von 0,6 mal 1 Zelle.
- Gebremst wird überall. Im Original zählt als Hindernis nur, was im Bild ist oder das Flag `0x100` trägt; in der Engine soll die Kamera nicht ändern, wo jemand fährt.
- Ein fallender Fußsoldat zählt für seinen Erzeuger noch als lebend, der Ersatz kommt also erst danach.
- Beim Auftauchen bleibt der Körper der Klasse 27 der Quader um das erste Bild der Animation.
- Wo die Daten keine Drehgeschwindigkeit nennen (20, 28), 80 Grad je Sekunde. Fahrzeuge und Läufer zielen sofort.
- Beim Vorhalten auf den Walker zählt nur sein waagerechtes Tempo. Gemessen ist das Original nur auf ebenem Boden.
- Suchart 0 nimmt im Original das erste, Suchart 2 irgendein Ziel, die Engine immer das nächste. In den angesehenen Karten kommen beide nicht vor.
- Ein Erzeuger, den ein Skript einschaltet, setzt seine erste Kopie sofort.
- Ein Erzeuger wartet vor der ersten Kopie ein volles Intervall (das Original würfelt bei positivem Intervall).
- Eine Rakete endet spätestens nach 5 s. Das Original bremst sie ab dann.
- Die Gamepad-Tasten zum Feuern (`steuerung.md`).

## Offen

- In Kurven fahren Fahrzeuge im Original langsamer (Feld 38, aufgezeichnet: 105 statt 141), die Engine nicht.
- Anzeige, Nachladen und die verstärkten Waffen: `anzeige.md`.
- Musik ist noch stumm. Sprache gibt es nur bei den Funksprüchen.
- Special-Waffen: nicht am laufenden Original gemessen. Aufnahmen der Flare und der Druckwelle im Einsatz fehlen noch, Mine und Granate zeigen in Aufnahmen Feuerball und breiten Ring beziehungsweise einen grünen Blitz, seit den Formen der Klassen 89 und 92 nicht neu verglichen. Die Funken der Granate bleiben an der Mündung, statt mitzufliegen. Die Schüsse kommen aus einem Punkt statt abwechselnd von links und rechts. Beim Auslösen spielt die Mine ihren eigenen Effekt noch nicht. Minen von Gegnern (Art 5) fliegen noch geradeaus.
- Heavy-Waffen: Raketen und Strahl zielen nicht vor. Der Strahl zerstört keine Aktoren, die kein Körper sind.
- Gun- und Special-Waffen: die Mündung ist ein Punkt vor dem Walker statt der Armgeschütze (siehe Abschusspunkt), die Folgeeffekte der Flamme (41, 46) und der Ton in Effekt 50 fehlen.
- Sofortschüsse der Gegner hält der Schild nicht auf.
- `goto` und `kill` feuern den Schild wie eine gewöhnliche Waffe und schalten ihn dabei ein und aus.
- Die Streuung der Mini-Gun und die Grenze freier Geschosse sind nicht nachgebaut.
- Gegner weichen nicht aus, fliehen nicht und verfolgen nicht.

# Gegner und Fallen einzelner Einsätze

Teil von [kampf.md](../kampf.md).

## Die Bosse von Mission 1

Alles kommt aus Skripten und Aktordaten. **Belegt** (`tests/test_movers.cpp`):

- **Zwischenboss:** drei zerstörte Fahrzeuge des Erzeugers 117 bringen die Untertasse. Ab 900 Trefferpunkten schirmt sie sich ab, fliegt ihren Weg und zerschellt an der Mauer.
- **Boss:** steht der Spieler vor der Sternwarte, verlieren die Türme 110 und 345 ihren Schutz. Sind beide weg, öffnet die Kuppel 115, Kanone 358 und Schildblätter 155 erscheinen. Die Blätter zeigen ihren Schaden in vier Stufen, der Tod der Kanone gewinnt den Einsatz nach 6 s.

Vermutet: ein Aktor, der selbst keinen direkten Schaden nimmt (Flag `0x80`) und sich per Nachricht 50 geöffnet hat, hält keine Schüsse mehr auf. Ohne diese Regel fängt der Quader der offenen Kuppel fast alles ab, was zur Kanone fliegt.

## Zuma Beach

**Belegt** an `M3A` (`tests/test_movers.cpp`, `tests/test_mission.cpp`), die Reihenfolge steht in `durchspielen.md`:

- **Magnetfalle:** das Kraftfeld 284 (Klasse 31, Radius 9,2 Zellen) zieht zur Mitte. Seine Kraft wächst mit dem Quadrat des Abstands, am Rand ist sie am größten. Es geht aus, wenn die vier Anlagen am Rand zerstört sind.
- **Am laufenden Original gemessen** (`tools/oracle/scenarios/zuma.txt`): ein stehender Walker 3,51 Zellen vor der Mitte ist 100 Schritte später bei 1,44 und 200 Schritte später bei 0,91 Zellen, die Engine liegt je höchstens 0,03 Zellen daneben (`the_magnet_trap_of_mission_2_draws_to_its_middle_until_it_is_off`). Die ganzzahlige Formel des Programms trifft die Aufzeichnung über 300 Schritte auf die Einheit. Ab 0,65 Zellen stößt das Gerät in der Mitte den Walker auf 0,79 Zellen zurück, in beiden gleich. Nahe der Mitte zieht das Original durch seine Rundung von Süden her etwas stärker (16 bis 18 statt 15 Einheiten je Schritt), die Engine rechnet ohne sie: ein Rückstoß folgt dort alle 68 statt alle 77 Schritte.
- **Bilder:** Start, Generator, Tor, Arena, Schalter, Riesenpanzer und Turm liegen im Ausschnitt und in den Aktoren deckungsgleich mit dem Original. Im Radar des Originals fehlen Aktoren mit Flag `0x10` (die versenkten Türme um Panzer und Arena), in der Engine ebenso ([anzeige.md](../anzeige.md)). Marken mit blinkender Farbe zeigen sich je nach Takt.
- **Unterboss:** der Riesenpanzer kommt aus Spawner 65, hat 1200 Trefferpunkte auf Normal und vier Waffen, zwei davon einzeln abzuschießen. Its dome mirrors the surroundings ([shiny faces](../formate/gelaende-und-modelle.md#modelle-cobj)).
- **Boss:** die Kanzel ist erst zu treffen, wenn Schild und Schaft des Turms weg sind. Dann fliegt sie ihren Weg ab, ihr Tod gewinnt den Einsatz.

## La Brea Tar Pits

**Belegt** an `M3B` (`tests/test_movers.cpp`, `tests/test_effects.cpp`, `tests/test_mission.cpp`), die Reihenfolge steht in `durchspielen.md`:

- **Tempelstatuen:** kommen als Requisiten aus Spawnern der Klasse 11 (`spawners_of_mission_3_put_up_props`). Unter jeder liegt ein Schalter.
- **Idol 346:** steht in zehn Ringen aus Licht (Effekt 232), die sich um zwei Achsen drehen. Sie hängen von Anfang an, das Skript nimmt sie ab, wenn alle vier Schalter gedrückt sind. Mit jeder Statue verschwindet einer der Funkeneffekte 235, 243, 245 und 247.
- **Idol 346 measured in the running original** (`tools/oracle/scenarios/idol.txt`): it stands exactly where the engine puts it, there is no difference to correct.

  | Actor 346, class 11, model 58 | Original | Engine |
  |---|---|---|
  | Place (x south, y up, z east), 8192 a cell | 721408, -17746, 786178 | the same |
  | Turn | none (unit matrix) | none (yaw field 0) |
  | Frame | 0, unchanged 125 steps later | 0 |
  | Radius | 8416 | 8416 |

  The height is the map's floor (-2.40625) plus field 20 of the class (1966 / 65536 of 8 cells), read from the program at `0x41cf70`. In pictures from the same spot the statue, the arch over it and the ground around it are shifted by the same 0 to 3 pixels (43 pixels a cell), which is the shake of the camera while the walker is hit.
- **The 0.2 cells reported earlier** were the camera of the two pictures: everything in them is shifted by about 9 pixels (0.2 cells) and turned by about 3.6 degrees, the arch, roof and grating as much as the idol. A single `place` over a long way explains such a shift: the original pushes the walker back (measured at two spots: 0.16 cells on each axis and 0.44 on each axis, turned by 8 of 4096), the second `place` is exact. Assumption: the turn comes from a picture taken while the camera was still swinging round, the scripts of those pictures are not kept.
- **Boss 84:** 1500 Trefferpunkte auf Normal, Auslöser 230 startet den Kampf. Unter 1100 bekommt er Waffe 13. Vier Auslöserboxen (353, 358, 359, 362) steuern Tempo, Waffen und die fallenden Felsen (357). Sein Tod gewinnt den Einsatz nach 10 s.
- Die Statuen der Gruppe 22 um den Boss haben Flag `0x80`: sie nehmen keinen direkten Schaden und halten Torpedos auf. Mini-Gun und Mörser treffen ihn von (199,5, -82) aus.

Offen: eine Aufnahme der PS1-Fassung zeigt die Ringe um das Idol höher als die Daten der PC-Fassung. Am laufenden PC-Original sind Idol und Ringe verglichen und gleich, der Rest dieses Einsatzes nicht.

## Venice Beach

**Belegt** an `OV` (`tests/test_movers.cpp`, `tests/test_mission.cpp`), die Reihenfolge steht in `durchspielen.md`:

- **Elektrozäune:** die Pfosten sind Türme der Klasse 6 mit Waffe 3 (Typ 11), die mit Zielart 2 auf die Nummer des Nachbarpfostens zielen. Ihr Strahl ist der Blitz der Klasse 88 aus dem Mündungseffekt 230, er wechselt zwischen den zwei Aufhängungen des Modells (Waffenflag `0x20`). Der Strahl zeigt sich nur: tödlich ist die Box dazwischen, die Nachricht 60 an das Team des Spielers schickt. Schalter 437 und 448 stellen die Waffen ab.
- **Gefangener im Kasino:** vier Pfosten zielen auf die Gruppe 2, der auch der Spieler angehört. Schalter 116 schaltet sie ab und weckt den Boss.
- **Boss 455:** Mehrfachturm auf Netz 7 mit 5000 Trefferpunkten auf Normal. Er wartet am Kai, bis ihn ein Schuss trifft, und zieht dann endlos Runden von etwa 58 s. Boxen auf dem Weg setzen mit den Nachrichten 63 und 64, ob er zu erfassen ist, die Höhe geben die Knoten des Netzes: aufgetaucht -2,5, sonst -4 und -8. Sein Tod gewinnt den Einsatz nach gut acht Sekunden.
- **Minen:** auf seiner Runde räumt er sie selbst ab (Boxen 166, 167, 168 und 193).

Mit einer Aufnahme der PS1-Fassung verglichen: Zäune, Strahlen am Gefangenen, Kasino und U-Boot sehen gleich aus.

**Am laufenden PC-Original verglichen** (`tools/oracle/scenarios/venice.txt`, Bilder an denselben Stellen): der Elektrozaun 653/655 und die Zugbrücke 276/443 oben und abgesenkt sind deckungsgleich. Der Schalter 116 schickt das U-Boot in beiden auf denselben Weg: es taucht am Kai bei Ost 76,3 / Süd 99,8 auf (Engine 76,3 / 100,1) und wartet.

**Auf dem U-Boot stehen** (**belegt** am Original, `the_walker_stands_on_the_submarine_of_mission_4_and_rides_along`): Weg-Aktoren mit `0x4000` in Klassenfeld 32 und Türme mit `0x10` in Feld 44 stehen in der Bodenliste des Programms (`AddFloorActor`, 0x450a50). Der Walker steht genau auf der Decke ihrer Modellkästen (`3DBB`, bei mehreren ohne den ersten), der Hover schwebt wie überall eine halbe Zelle darüber: Regel, Messwerte und was die Engine noch anders macht in [floors.md](floors.md). Wer darauf steht, fährt mit und dreht sich mit (`MoveWithReferenceActor`), auch beim Abtauchen geht er mit nach unten. In der Engine: `World::deck`, `Player::ride`. Betroffen sind außer 455: die Türme 144, 145 und 147 in `M1A1`, 163 in `M4A1` und sechs Fahrzeuge in `Un`.

**Under fire on deck.** In the PC recording the walker takes hits while the submarine stays at the quay with all 5000 hit points. The recording does not identify the shooter. In the engine scene above, path turret 311 hits the walker with a weapon whose blast radius is zero.

The submarine's guns with a straight shot see the walker, but none has a clear line from its muzzle. `FireEnemyWeapon` (FCopLAPD.exe 0x44d960) takes the firing part's muzzle from `GetPartPoint` (0x429830) and checks the direction in three dimensions and the line to the target. In the scene test, moving the shot origin back to the hull centre alone makes the submarine hit itself on step 82. With the old horizontal sector check as well, it happens on step 6.

Its mortar (weapon type 20) does fire. The shell leaves through the deck, which is no ground for shots, and comes down on the player. Its blast then scratches the submarine too: in the scene test for the first time in step 172. The recording shows no damage for the 160 steps before the player shoots, so the two do not contradict each other.

The shooter has no general protection from its own blast. `DamageActorsInRadius` (0x42f170) measures from the explosion to the actor origin (+0x50) on the ground. `GetOctagonalDistance` (0x458000) takes the longer horizontal distance plus half the shorter one. An ordinary projectile (0x42418f) requests no height filter.

Offen:

- Die Neigung des U-Boots (im Original leicht gekippt) hat die Engine nicht: sie wechselt Neigung, Richtung und Ort am Knoten des Wegs auf einmal, das Programm blendet über ([floors.md](floors.md)).

## LAX Spaceport

- **Katapult (Klasse 31, Kraftfeld eines Spawners):** das Feld ist nur da, solange seine Kopie lebt. Die Kopie fährt auf dem Weg ihres Netzes (Feld 16 an: Weg-Flags, 18 Tempo, 20 Höhe, 24 und 26 schneller und langsamer, wie bei Fahrzeugen ab Feld 32), das Feld folgt ihr (Programm `InitForceField`). Wer im Feld steht, fährt mit.
- **Klasse 27 kommt für den heraus, den sie sieht:** versteckt zählen die Sektoren des Geschützes (Block-Flags 1, 2 und 4) nicht, sie taucht auf und dreht sich erst dann (Programm `0x41d510`). Der Schuss selbst, beim Marker 2 der Schussanimation, prüft Sektor und, je nach Waffenart, Wand wie jeder andere (`0x44d960`, Test `enemy_popup_shot_keeps_its_fire_sector`).
- **Nachricht 67** setzt das Team (`vitals.team`) des Aktors, den sie trifft.

# Anzeige, Radar, Karte, Nachladen

Code in `engine/hud` (Anzeige, Radar, Karte), `engine/data/font.cpp` (Schrift) und `engine/sim/supplies.cpp` (Stationen und Fundstücke). Maße, Farben und Regeln sind am Programmcode von `FCopLAPD.exe` abgelesen. Was davon am laufenden Original verglichen ist, steht unter "Abgleich mit dem Original". Dateiformate: `formate.md`.

Alle Angaben gelten für ein Bild von 640 × 480. Die Engine skaliert sie in das Fenster: was am linken Rand sitzt, bleibt dort, was unten sitzt, ebenso.

## Anzeige

| Teil | Ort | Inhalt |
|---|---|---|
| Panzerung | unten links, x 10 bis 26, 96 Pixel hoch bis y 436 | Länge = Anteil × 96. Farbe von Grün (voll) nach Rot (leer), blinkt ab einem Drittel |
| Zeichen und Waffen | y 440 bis 472, x 4, 48, 130, 212 | Abzeichen und je Platz ein Symbol aus `GlblData` `Cbmp` 11 |
| Munition | x 82, 164, 246, y 456 | Schrift `Cfnt` 3, weiß |
| Verstärkte Schüsse | darüber, y 436 | gelb und orange im Wechsel, das Symbol blinkt |
| Zielmarke | auf dem erfassten Ziel | vier grüne Ecken aus `Cbmp` 10 der Mission, dazu eine dunkelrote Linie von der Waffe |

## Funkfenster

Unten rechts das Bild des laufenden Funkspruchs, 128 x 96 ab (508, 380), ohne Spruch mit Bild ist dort nichts. Aufbau, Takt und Warteschlange stehen in `formate.md`. Zum Start von Mission 1 sagt die Zentrale `1_01_04`. Auf dem Kartenbildschirm ist das Fenster nicht zu sehen.

## Radar

Scheibe oben links (4 bis 116), 3 Pixel je Zelle, die Blickrichtung zeigt nach oben. Ein weißer Strich am Rand (Radius 48 bis 60) zeigt nach Norden.

- Der Strich fehlt, solange der Spieler fast genau entlang einer Achse schaut (Norden, Osten, Süden, Westen). Das Programm gibt ihn immer in Auftrag (`FCopLAPD.exe` `0x44a2b0`), sein Software-Renderer verwirft aber jede Linie, deren Enden in derselben Pixelspalte oder derselben Pixelzeile liegen (`0x40cc30`). Bis etwa 3 Grad neben der Achse kommt und geht er, je nachdem, auf welche Pixel die Enden fallen.
- **Belegt** am laufenden Original bei 640 × 480: kein Strich bei Blickrichtung 0, 1024, 2048, 3068, 3072 und 3088, ein Strich bei 1994, 2560, 2596, 2952, 3060, 3084 und 3096 (`radar_north_stroke_as_the_original_draws_it`).
- Der Weg für 3D-Karten (`0x456270`) verwirft Linien nicht, gelesen, nicht gesehen. Die Engine folgt dem Software-Renderer und rechnet in jeder Fenstergröße mit den Pixeln von 640 × 480.

- Reichweite 18,67 Zellen (`0x25555`), gemessen mit der achteckigen Schätzung des Programms (`engine/core/octagonal.h`), also fast ein Kreis.
- Reihenfolge: Pfeile und Nordstrich, der Spieler, die Aktoren in der Folge ihrer Liste, zuletzt die Marken. Alle anderen liegen also über dem Spieler. Stationen kommen vor den Geschützen der Türme und vor allem, was ein Erzeuger gesetzt hat.
- Jeder Aktor bringt ein Byte mit: Bit 0 bis 4 Farbe (0 heißt unsichtbar), Bit 5 bis 7 Form (0 Punkt, 1 Dreieck, 2 und höher Raute). Farben ab 23 blinken. Der Punkt ist 6 x 6 Pixel groß und sitzt ein Pixel tiefer als die anderen Formen.
- Aktoren mit Flag `0x10` oder `0x20` (unsichtbar) in den Daten stehen weder im Radar noch auf der Karte. **Belegt** an den Aktorlisten des laufenden Originals in `M3A`: 11 Türme fehlen (`the_radar_leaves_out_hidden_actors`).
- Ein Turm (Klassen 8, 33, 36) besteht im Programm aus zwei Aktoren. Der Sockel bekommt beim Laden `0x10`, zu sehen ist also das Geschütz, mit seinem Ort und seinem kleineren Kasten. **Belegt** in `M3A`.
- In Mission 1: Gegner rote Punkte, Versorgungsstationen gelbe Dreiecke, der Spieler ein weißes Dreieck in der Mitte.
- Die Kartenmarken (Klasse 35) zeigen Ziele, außerhalb als Pfeil am Rand.
- Eine Station verschwindet, sobald sie benutzt wird.

## Karte

Taste M (`steuerung.md`), das Spiel steht so lange. Senkrecht von oben auf das Gelände, 20 Pixel je Zelle, Norden oben.

- Die Richtungstasten schieben den Ausschnitt (bis 75 Zellen je Sekunde), die Aktionstaste springt zurück zum Spieler.
- Wer im Radar stehen darf, ist auch hier zu sehen, Versorgungsstationen eingeschlossen (`0x4516e0`): ein Dreieck über dem Kasten seines Modells im gezeigten Bild (`3DBB`), die Spitze vorn. Farben blinken hier nicht.
- Der Spieler ist das unterste Dreieck, weiß und dreimal so groß wie der Kasten, mit dem er anstößt (`0x441cf0`). Als Hover ist es deshalb etwa doppelt so lang: 79 x 37 statt 37 x 30 Pixel.
- Farben: hinten das Doppelte der Tabelle, zur Spitze hin das Einfache. Was über 255 geht, schneidet der Software-Renderer ab, helle Farben laufen deshalb zur Spitze nach Schwarz aus.
- Kartenmarken sind wachsende Leuchtscheiben, Radius (Takte und 255) / 2 Pixel, mit doppeltem Licht über den Dreiecken.
- Oben links die Übersicht (`0x44a5b0`, `0x455d30`): 54 Einheiten je Achse zu 2 Pixeln, gerundet. Darin der Punkt des Spielers, die Marken und über ihnen halb durchsichtig der Ausschnitt.

## Nachladen und Verstärken

In Crime War liegen beide in den Versorgungsstationen (Klasse 32), in Precinct Assault in Fundstücken (Klasse 16). Was etwas gibt, sagt eine Bitmaske: `0x1`, `0x2`, `0x4` Munition für Gun, Heavy, Special, `0x10`, `0x20`, `0x40` Verstärkung dieser Plätze, `0x20000` Panzerung. `tests/test_supplies.cpp` prüft jede Art in einer künstlichen Szene und die Stationen aller Karten an den Dateien.

| Art | Gibt | Wie lange | Quelle |
|---|---|---|---|
| Panzerung | voll (5000, auf "normal" 6250) | einmal | Aktor des Spielers, Programm |
| Munition | den Platz voll: 7500, 181, 31 | einmal | Block +4 der Waffe, ein Viertel mehr |
| Verstärkung Gun | 750 Schüsse, Schaden 2 statt 1, streut 1 Zelle | bis verschossen | verstärkter Block |
| Verstärkung Heavy | 18 Schüsse, Art 18, Nachladen 12 statt 8 | bis verschossen | verstärkter Block |
| Verstärkung Special | 12 Schüsse, Schaden 100 statt 200, lädt doppelt so schnell, streut 4 Zellen | bis verschossen | verstärkter Block |

- Die Verstärkung zählt Schüsse, keine Zeit. Die normale Munition bleibt dabei stehen. Dieselbe Verstärkung noch einmal füllt auf, sie stapelt nicht.
- **Station** (`FCopLAPD.exe 0x41ee70`): The station measures between the world centres of the two current `3DBB` boxes. It checks the octagonal ground distance first, then uses that distance and the height difference in a second octagonal check. Both must be strictly below the limit. To open, the limit is (field 22 + 1024) / 512 cells plus the player's frame radius. Once open (600 ticks), a new action press works within the sum of the two frame radii. The station gives its supply immediately, holds the player for 400 ticks, then closes and waits for the respawn time in field 30 if reusable.
- **Fundstück:** wer in seinen Quader läuft, bekommt alles. Ein neues legt der Erzeuger nach 50 s (Munition, Panzerung) oder 100 s (Verstärkung) hin.

## Abgleich mit dem Original

Mission 1 (`M2C`), Original im Software-Renderer 640 × 480 gegen die Engine ohne Fensterfokus (`-script`), Station 478 (Verstärkung der Gun) bei Süden 136,95, Osten 95,16.

Gleich:

- Ausschnitt am Start und an der Station (Bildöffnung 26,4 Grad, `steuerung.md`), Zielmarke und Ziellinie am ersten Ziel.
- Anzeige beim Start: Panzerungsbalken, Symbole, 7500, 181, 31.
- Radar: Scheibe, Nordstrich (am Start keiner, an der Station einer), rote Punkte, gelbes Stationsdreieck, das nach der Benutzung verschwindet.
- Karte: Ausschnitt, Gelände, Dreiecke, Übersicht.
- Station: öffnet, gibt 750 verstärkte Schüsse, nach 8 Schritten Feuern 742, die Munition bleibt 7500.
- Nachladen: Kamera (`steuerung.md`), gelbe Blitze, die zwei blauen Ringe und der Ton (`kampf.md`), Bilder 6, 15 und 30 Schritte nach Beginn nebeneinander.

Radar und Karte in Mission 1 und `M3A`, Bild neben Bild (`tools/oracle/scenarios/radar.txt`, `radar_zuma.txt`), jeweils am Start, dazu Station 478, Ecke der Karte, Arena und Panzer: Orte, Formen, Farben und Reihenfolge der Punkte, wer fehlt, Größe und Farbverlauf der Dreiecke, Leuchtscheiben, Übersicht, Anschlag beim Schieben.

Unterschiede:

- Der Name der Kameraansicht (3 s nach dem Wechsel) fehlt.
- Die Karte zeichnet alle Flächen des Geländes und darüber die Dreiecke. Das Original lässt Wände weg und sortiert nach Höhe: Gitter und höherer Boden verdecken dort Dreiecke zum Teil (in `M3A` die Türme am Panzer). Dafür muss der Boden der Karte anders gezeichnet werden.
- Das Programm schreibt ein "P" auf den Spieler. Auf keinem Bild ist es zu sehen, die Engine lässt es weg.
- Das Original setzt Punkte und Dreiecke auf ganze Pixel von 640 × 480, die Engine nicht. Dreiecke im Radar sind im Original deshalb 14 x 7 statt 16 x 8 Pixel groß.
- Fehler des Software-Renderers sind nicht nachgebaut: ein bis zwei helle Pixel an der Spitze heller Dreiecke auf der Karte und ein senkrechter Strich durch die Leuchtscheiben.
- Die Engine füllt das ganze Fenster, die Anzeige bleibt links und unten.
- Die Zahl der roten Punkte weicht zu einzelnen Zeitpunkten ab, weil Gegner fahren und erst erscheinen. Das Original läuft vor der ersten Aufnahme schon einige Sekunden.
- Beim Nachladen steht der Walker still, das Original schiebt ihn zusätzlich aus dem Kasten der Station.
- Am Start erfasst das Original sofort ein Ziel, die Engine erst später.

Nicht gebaut, weil Mission 1 es nicht braucht: die Schutz-Verstärkung (`0x80000`, blauer Balken) und die Tarnung (`0x40000`), Anzeigen für zwei Spieler und Precinct Assault, der Modus ohne Munitionsverbrauch, Skripte der Stationen.

Nicht am Original verglichen: die Fundstücke von Precinct Assault, die Verstärkungen für Heavy und Special, die Zielmarke Pixel für Pixel.

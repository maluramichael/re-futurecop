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

Scheibe oben links (4 bis 116), 3 Pixel je Zelle, Reichweite 18,7 Zellen, die Blickrichtung zeigt nach oben. Ein weißer Strich am Rand (Radius 48 bis 60) zeigt nach Norden.

- Der Strich fehlt, solange der Spieler fast genau entlang einer Achse schaut (Norden, Osten, Süden, Westen). Das Programm gibt ihn immer in Auftrag (`FCopLAPD.exe` `0x44a2b0`), sein Software-Renderer verwirft aber jede Linie, deren Enden in derselben Pixelspalte oder derselben Pixelzeile liegen (`0x40cc30`). Bis etwa 3 Grad neben der Achse kommt und geht er, je nachdem, auf welche Pixel die Enden fallen.
- **Belegt** am laufenden Original bei 640 × 480: kein Strich bei Blickrichtung 0, 1024, 2048, 3068, 3072 und 3088, ein Strich bei 1994, 2560, 2596, 2952, 3060, 3084 und 3096 (`radar_north_stroke_as_the_original_draws_it`).
- Der Weg für 3D-Karten (`0x456270`) verwirft Linien nicht, gelesen, nicht gesehen. Die Engine folgt dem Software-Renderer und rechnet in jeder Fenstergröße mit den Pixeln von 640 × 480.

- Jeder Aktor bringt ein Byte mit: Bit 0 bis 4 Farbe (0 heißt unsichtbar), Bit 5 bis 7 Form (0 Punkt, 1 Dreieck, 2 und höher Raute). Farben ab 23 blinken.
- Aktoren mit Flag `0x10` (aus den Daten, das Programm ändert es nie) oder `0x20` (unsichtbar) stehen weder im Radar noch auf der Karte. **Belegt** am laufenden Original in `M3A` (`the_radar_leaves_out_the_sunk_turrets_of_mission_2`).
- In Mission 1: Gegner rote Punkte, Versorgungsstationen gelbe Dreiecke, der Spieler ein weißes Dreieck in der Mitte.
- Die Kartenmarken (Klasse 35) zeigen Ziele, außerhalb als Pfeil am Rand.
- Eine Station verschwindet, sobald sie benutzt wird.

## Karte

Taste M (`steuerung.md`), das Spiel steht so lange. Senkrecht von oben auf das Gelände, 20 Pixel je Zelle, Norden oben.

- Die Richtungstasten schieben den Ausschnitt (bis 75 Zellen je Sekunde), die Aktionstaste springt zurück zum Spieler.
- Aktoren mit Trefferpunkten sind Dreiecke so groß wie ihr Modell, der Spieler eines in Weiß, dreimal so groß. Versorgungsstationen haben keine Trefferpunkte und fehlen dort.
- Kartenmarken sind wachsende Leuchtscheiben.
- Oben links die Übersicht: die ganze Karte, der Ausschnitt, Spieler und Marken.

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
- **Station:** öffnet von selbst, wenn der Walker näher ist als (Feld 22 + 1024) / 512 Zellen plus sein Radius (bei Mission 1 etwa 4,2 Zellen). Nach 600 Takten ist sie offen, erst dann gilt die Aktionstaste, in Reichweite beider Radien. Sie gibt sofort und hält den Walker 400 Takte (1,3 s) fest. Danach schließt sie und ist verbraucht oder kommt nach der Zeit aus Feld 30 wieder.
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

Unterschiede:

- Der Name der Kameraansicht (3 s nach dem Wechsel) fehlt.
- Die Karte zeichnet alle Flächen des Geländes, das Original lässt Wände weg und sortiert nach Höhe.
- Das "P" auf dem Dreieck des Spielers fehlt, im Original ist es schwarz und kaum zu sehen.
- Die Engine füllt das ganze Fenster, die Anzeige bleibt links und unten.
- Die Zahl der roten Punkte weicht zu einzelnen Zeitpunkten ab, weil Gegner fahren und erst erscheinen.
- Beim Nachladen steht der Walker still, das Original schiebt ihn zusätzlich aus dem Kasten der Station.
- Am Start erfasst das Original sofort ein Ziel, die Engine erst später.

Nicht gebaut, weil Mission 1 es nicht braucht: die Schutz-Verstärkung (`0x80000`, blauer Balken) und die Tarnung (`0x40000`), Anzeigen für zwei Spieler und Precinct Assault, der Modus ohne Munitionsverbrauch, Skripte der Stationen.

Nicht am Original verglichen: die Fundstücke von Precinct Assault, die Verstärkungen für Heavy und Special, die Zielmarke Pixel für Pixel.

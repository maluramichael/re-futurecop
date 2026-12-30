# Gelände und Modelle

Teil von [formate.md](../formate.md).

## Gelände

Belegt an allen 15 Karten (`tests/test_terrain.cpp`, Leser `engine/data/terrain.cpp`, der jede Abweichung als Fehler meldet):

- `Cptc` ist ein Chunk `GRDB`: Breite bei Inhalt +0x08, Höhe bei +0x0C, das Raster aus Breite x Höhe `u32` beginnt bei +0x28. Wert >> 2 = Nummer des `Ctil`, die untersten zwei Bits sind 0. Letzte Spalte und Zeile sind leer. Spalte = Osten, Zeile = Süden.
- Ein Stück hat 16x16 Zellen. `Ctil` beginnt mit `Sect`, dazu je nach Stück `SLFX` und `ScTA`. In `Sect` folgen ab 0x5C8 Flächen, uv-Paare, Farben, Texturen in dieser Reihenfolge.
- Jede Zelle zeigt bei 0x3C4 auf ihre Flächen. Jede Fläche nennt eine Form unter 112, Texturkoordinaten und einen Textureintrag, die es in ihrem Stück gibt, und eine Seite, für die die Datei ein `Cbmp` hat (Seite 0 = `Cbmp` 1).
- `PX16` sind 256x256 Texel, 15 Bit mit Rot oben (`R << 10 | G << 5 | B`), Zeilen von oben. 0x0000 ist durchsichtig, auch am Rand einzelner Wandtexturen.
- Die Formentabelle (112 x 4 Eckbytes, dann 112 Typbytes) steht in `FCopLAPD.exe`. Die Engine liest sie dort zur Laufzeit.

Im Bild geprüft, aber nicht gegen das Original (Texturen sitzen, Schilder sind seitenrichtig):

| Offset in `Sect` | Inhalt |
|---|---|
| 0x000 | `u16` Farbanzahl, 0x002 `u16` Anzahl Texturkoordinatenpaare |
| 0x004 | Höhen: 17x17 Punkte zu je 3 Stufen, `i8`, Höhe in Zellen = Wert/32 |
| 0x367 | Nullbyte |
| 0x368 | vier Bodenarten, eine Fläche wählt mit Bit 13-14 eine davon (0: keine) |
| 0x36C | 84 Byte Culling |
| 0x3C0 | zwei `i8` UV-Scroll, 0x3C2 `u16` Länge der Flächenliste |
| 0x3C4 | 256 x `u16` Zellen (`erste Fläche << 6 \| Anzahl`), Index x + 16*z, 0x5C4 `u16` Flächenzahl << 6 |

- Fläche `u32`: Bit 0 letzte der Zelle, Bits 1-10 erstes uv-Paar, 11 und 12 sichtbare Seiten (Boden: 11 = von unten nicht zu sehen), 13-14 Bodenart, 15-21 Form, 22-31 Textureintrag.
- Eckbyte einer Form: Versatz zum ersten Höhenpunkt der Zelle, 3 je Zelle nach Osten, 51 je Zelle nach Süden, dazu die Stufe 0 bis 2. Typbyte, Bits 0-2: 0 Boden, 1 bis 4 Wandebene (Ost-West, Nord-Süd, zwei Diagonalen).
- Textureintrag `u16`: Bits 8-10 Seite, 11 UV-Scroll, 12 halbtransparent, 13-15 Zeichenart (ungerade = vier Ecken).
- Farben multiplizieren das Texel, 0x80 lässt es unverändert. Zeichenart 0/1: ein Grauwert (`Eintrag & 0xFC`). 2/3: je Ecke ein Grauwert zu 6 Bit, verteilt auf den Eintrag und das folgende `u16`. 4/5: je Ecke ein Index in die Farbtabelle (15 Bit, Rot oben, gesetztes Bit 15 verdoppelt). 6/7: Wasser, Helligkeit aus `SLFX`.

Bodenarten an `M2C` (belegt): 1 Wasser, 4 rutschig, 128 nur an Wandflächen. Aus dem Programmcode, nicht an Dateien geprüft: Bit 6 = Fläche trägt nicht, 2 tödlich, 3 bis 5 rutschig, 6 bis 15 Schaden, 0x20 bis 0x2F Förderband.

**Förderbänder** (Bodenarten 0x20 bis 0x2F, Programm `0x443a50`, in der Engine vom Test `a_conveyor_belt_carries_the_walker` geprüft, im Original nicht gemessen): wer darauf steht, wird je Schritt um einen festen Betrag verschoben, in Positionseinheiten (8192 sind eine Zelle), Osten und Süden: 0x20 bis 0x27 je 0x200 oder 0x400 nach Osten, Westen, Süden oder Norden (0x20 Ost 0x200, 0x21 Ost 0x400, 0x22 West 0x200, 0x23 West 0x400, 0x24 bis 0x27 ebenso nach Süden und Norden), 0x28 bis 0x2F mit 0x92 und 0x124 (langsame Bänder). Die Verschiebung gilt auch gegen Wände.

Vermutet: `Cptc` hat bei +0x04 eine Anzahl und bei +0x1C den Randbereich.

### Bewegung

Zeit zählt in 1/300 Sekunde.

Belegt an allen 15 Karten (der Leser meldet Abweichungen als Fehler): `SLFX` ist ein `u32`, die obersten vier Bits sind 0 oder 1. Kein Stück mit Wasserflächen ohne `SLFX` gefunden (beim Sichten, ohne Test). `ScTA` ist `u32` Anzahl und je 16 Byte, alle Verweise liegen in den Daten, Art immer 1.

Am Programm abgelesen, im Bild nur auf Bewegung geprüft (nicht Bild für Bild gegen das Original gemessen):

- **UV-Scroll** (Textureintrag Bit 11): `Sect` 0x3C0 Tempo in u, 0x3C1 in v (`i8`). Der Versatz läuft über 28 Texel. Tempo 1 bis 32 rückt `Tempo/64` Texel je Zeiteinheit vor, negative Werte laufen rückwärts, Werte über 32 springen zwischen 0 und 28.
- **Animierte Texturen** (`ScTA`-Eintrag): `u8` Bildzahl, `u8` aktuelles Bild, `u8` Art (1 = rückwärts), `u8` Flags (Bit 0: vier uv-Paare, sonst drei), `i16` Dauer je Bild, `i16` Restzeit, `u32` Offset der Bilder hinter der Tabelle, `u32` Byte-Offset der überschriebenen uv-Paare in den uv-Paaren des Stücks.
- **Wasser**, `SLFX` mit oberstem Halbbyte 0 (Welle): Bits 0-7 Winkel je Zeiteinheit, 8-15 Grundhelligkeit, 16-19 Wellenlänge, 20-23 Dämpfung der Höhe, 24-27 Anteil der Diagonale.
- **Wasser**, oberstes Halbbyte 1 (Flackern): Bits 0-1 Dämpfung, 8-15 Grundhelligkeit. Jeder der 16 x 16 Punkte eines Stücks läuft als Dreieck auf und ab.
- Wasser ändert nur die Helligkeit, eine Bewegung in der Höhe wurde nicht gefunden.

Die Spitze des Flackerns würfelt das Original immer neu (64 bis 127), die Engine hält sie je Punkt fest.

### Vergleich mit dem Original

18.12.2026, erster Einsatz (`M2C`), Bilder des Software-Renderers in 640x480 gegen die Engine mit angepasster Kamera:

- **Flächenfarben** am Startpunkt (Mauer, Sand, Rampe, Gehweg, Gras): im Mittel 2 bis 6 % Abweichung je Farbkanal über alle Messfelder, kein systematischer Farbstich.
- **Halbtransparenz** am Wasserbecken: Das Original mischt zur Hälfte mit dem, was darunter liegt. Geprüft an einer Kopie der Missionsdatei mit rot gefärbtem Boden (er scheint durch) und mit gelöschtem Bit 12 (Wasser deutlich heller).
- **Unterschied:** Das Original rechnet in 16 Bit und schneidet beide Hälften ab, gemischte Flächen sind dort etwas dunkler (im Becken Grün 27 gegen 30 von 255, Rot und Blau 0 gegen 7). Die Engine mischt in 32 Bit und bleibt dabei.

Die Bilder sind Spieldaten und liegen nicht im Repo.

Am Kartenrand fehlen an manchen Höhenstufen Wände in den Daten (etwa `OV`), man sieht dort von schräg oben den Hintergrund.

## Modelle `Cobj`

Belegt an allen 1209 Modellen der 16 Dateien (`tests/test_model.cpp`, Leser `engine/data/model.cpp`):

- Erstes Chunk ist `4DGI`: bei +4 `u16` Bildzahl, bei +0x28 vier Vertexnummern als Anbaupunkte (0xFF = keiner). Jedes Modell hat `3DTL`, `3DQL`, `3DRF` und `4DVL`.
- `4DVL` (Vertices), `4DNL` (Normalen): `u32` Nummer des Satzes, `u32` Anzahl, je `i16 x, y, z, pad`. 512 Einheiten sind eine Zelle. x nach rechts, y nach oben, z nach vorn, wie die Welt linkshändig (im Bild geprüft: Schriftzüge auf Fahrzeugen sind seitenrichtig).
- `3DRF`: `u32` Art (1 Vertices, 2 Normalen), bei +8 `u32` Anzahl, dann die Satznummern in Bildreihenfolge. Modelle ohne Skelett animieren, indem sie den Satz wechseln.
- `3DQL`: `u32`, `u32` Anzahl, je 12 Byte: 2 Flagbytes, `u16` Offset in `3DTL` (hinter dessen führendem `u32`), 4 Vertex- und 4 Normalenindizes (`u8`). Erstes Flagbyte: Bit 3 halbtransparent, Bits 4-6 Schattierung (0 Grau, 1 Farbe, 2 und 3 je Fläche beleuchtet, 4 und 5 je Ecke beleuchtet, 6 additiv). Zweites Flagbyte: Bits 0-3 Form (3 Dreieck, 4 Viereck, 5 Billboard, 7 Linie, 8 Leuchtscheibe), Bits 4-6 Gruppe (Aktoren zeigen Gruppe 0). Ein Viereck ist (0, 1, 3) und (1, 2, 3).
- `3DTL`: `u32` 1, dann Einträge. Byte 0 = 1: 4 Byte, Farbe RGB. Byte 0 = 2 oder 3: 16 Byte, Farbe RGB, vier uv-Paare, `u32` Texturseite (Seite 0 = `Cbmp` 1). Modelle nutzen die Seiten 0 bis 9, das Gelände nur 0 bis 7.
- `3DHY` (Skelett): `u32`, je Knochen 20 Byte: Ebene, erste Normale, Normalenzahl, erster Vertex, Vertexzahl, 2 Byte offen, Maske, sechs `i16` (Verschiebung x, y, z, Winkel um y, x, z). Ist das Maskenbit gesetzt (32 für das erste Feld), ist der Wert fest, sonst der erste Index seiner Kurve in `3DMI`. Elternknochen ist der nächste davor mit einer Ebene weniger. 4096 Winkeleinheiten sind eine Umdrehung, gedreht wird erst um x, dann um y, dann um z.
- `3DHS`: `u32` Kanäle, je Bild Kanäle x `i16[4]`: die Lage der Anbaupunkte. Damit ist das Skelett geprüft: von 56 Modellen mit beidem treffen 44 auf 1/50 Zelle, 53 auf 1/10 Zelle. Die übrigen 3 sind Figuren mit 12 Knochen (M1A1 `Cobj` 21, M3B und Un `Cobj` 55) und weichen bis 0,85 Zellen ab, nur am Waffenarm und nur in ganzen Spuren; die anderen Spuren derselben Modelle stimmen exakt. Vermutet: diese Werte in `3DHS` stammen aus einem älteren Stand der Animation.
- `AnmD`: `u32`, je Spur 16 Byte: nächste Spur, Art, Verhalten am Ende, Flags, `u16` erstes und letztes Bild, ein Byte mit der Spur, die beim Anhalten statt der nächsten folgt (0: stehen; am Lauf des Walkers belegt, Test `first_mission_from_the_start_to_the_first_gate`), ein Byte offen, `u16` Signal (untere 10 Bit das Bild, obere 6 Bit der Wert, den das Programm meldet, wenn dieses Bild kommt; 3 heißt "Tod vorbei", belegt an den Spuren 58 bis 66 und 68 der Fußsoldaten; am Schützen heißt 1 "darf schießen" und 2 "Schuss los", Test `enemy_popup_fires_with_its_animation`), `u32` Zeit je Bild in 1/300 Sekunde.
- `3DAL` (Farbanimation, 36 Modelle, je ein Eintrag): `u32` Anzahl, je 8 Byte: Nummer der Fläche, Tempo, Farbe A und Farbe B (RGB). Die Mittenfarbe der Leuchtscheibe läuft als Dreieckswelle zwischen beiden und überschreibt die Farbbytes der Fläche, deshalb ändert ein Patch dort nichts. Am Programm abgelesen und am laufenden Original nachgemessen: u = t × Tempo mod 4096 (t in 1/300 s), ab 2048 gespiegelt (4095 - u), je Kanal A + (B - A + 1) × u / 2048. `Cobj` 111 läuft so von `004a80` nach `ff00ff` und zurück.

- **Shiny faces** (`4DGI` flags at +4, bit 30; face: bit 7 of the second flag byte, 95 models): the program draws such a face twice (`DrawModelFaces` `0x4284b0`, `0x429030`, `0x429150`). First comes a picture of the surroundings, the disc of 126 texels at (1, 125) on page 9 (`Cbmp` 10), unlit, half blended only with bit 29 of the flags. Then the face itself goes over it, mostly half blended. The texel is where the reflected ray points: to the south counts as u, to the east as v, up and down look the same. Two oddities are kept: the eye counts at a quarter of its distance, and a model with a skeleton (the walker's canopy) takes its normals along the axes of the camera and its corners as they are before the bones move them. Engine: `engine/data/mirror.cpp`. Compared with the running original: the dome of the giant tank (`M3A` `Cobj` 37), the canopy, a half blended one (`LAX1` `Cobj` 28).

Vermutet:

- Zeichenart: 12 und 13 addieren Licht, 11 ist mit Textur deckend und ohne halbtransparent, sonst heißt ungerade halbtransparent, ab 14 schwarz. An den Texturflächen einer Kiste (`Cobj` 82) alle 16 Werte im Original durchgeschaltet: 12 und 13 addieren, 14 und 15 sind schwarz, 11 ist deckend. Halbtransparenz ohne Textur ist damit nicht gemessen.
- `AnmD`: Art 0 hält das erste Bild, Ende 0 springt zur nächsten Spur, 1 läuft hin und her, 2 bleibt stehen. Die Engine spielt bei Aktoren die erste Spur, bei den Beinen des Spielers die Spur der Bewegung, jeweils samt den Nachfolgern. Spuren dürfen im Kreis aufeinander folgen (der Lauf des Walkers).
- `3DTA` (UV-Animation): `u32` Anzahl, je 16 Byte: Bildzahl, bei +4 `u16` Dauer (Einheit 0,001652 s), bei +8 Offset der uv-Sätze, bei +12 Offset des `3DTL`-Eintrags + 4. Dahinter je Bild vier uv-Paare.
- Effektflächen (`3DRL`: `u32` 3, Anzahl, Radien als `i16` je Bild): Billboard und Leuchtscheibe stehen an einem Vertex mit zwei Radien zum Betrachter, eine Linie verbindet zwei Vertices. Eine Leuchtscheibe blendet von der Mittenfarbe zur Randfarbe und addiert Licht, beide Farben doppelt und je Kanal gekappt. Scheibe, Linie und Billboard sind im Bild gegen das Original geprüft (unten).
- `3DBB` (Kästen je Animationsbild): `u32` Kästen je Bild, `u32` Anzahl der Einträge, je 16 Byte acht `i16`: Mitte (x, y, z), halbe Größen, Radius, Bodenradius (alle / 512 Zellen). Bei mehreren Kästen umschließt der erste das Ganze, die anderen seine Teile, Kasten k in Bild f steht bei k × Bildzahl + f. Mitte und Radius sind an den Beinen des Walkers am Original gemessen: mit dem Radius berührt er Auslöserboxen, um die Mitte steht die Umbaukamera. Halbe Größen und Bodenradius prüft der Kontakt mit Aktoren (`steuerung.md`).
- `3DMI`-Skalierung ist offen.

### Licht

Im Bild gegen das Original geprüft (Mission 1): Modelle zeigen nur die Vorderseite. Beleuchtete Flächen haben die Helligkeit 32 + max(0, cos) × Grauwert, höchstens 255, mit 128 als unverändert. Das Licht kommt mit (Ost 1, oben 4, Nord -2) / √21.

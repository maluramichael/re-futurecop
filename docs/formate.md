# Dateiformate (Windows-Fassung)

Stand 19.12.2026. **Belegt** heißt an den Dateien der eigenen CD geprüft und in `tests/test_formats.cpp`, `tests/test_mission_file.cpp`, `tests/test_terrain.cpp`, `tests/test_model.cpp`, `tests/test_radio.cpp` oder `tests/test_script.cpp` festgehalten. **Vermutet** heißt Vorwissen, das vor dem Gebrauch an den Dateien zu prüfen ist.

## Missionscontainer (`FCopLAPD/missions/*`)

Belegt an allen 16 Dateien. Der Leser ist `engine/data/mission_file.cpp`, er nimmt eine Datei nur an, wenn er jedes Byte zuordnen kann.

### Chunks und Blöcke

- IFF-artig: Tag (4 Byte, rückwärts geschrieben, `LRTC` = `CTRL`), dann `u32` Größe einschließlich der 8 Byte Kopf, little endian.
- Raster von 0x6000 Byte: Alle Dateien sind Vielfache davon, kein Chunk läuft über eine Blockgrenze.
- Den Rest eines Blocks füllt der Chunk `FILL`. Bleiben nur 4 Byte, steht dort das bloße Tag ohne Größe.
- Den Inhalt von `FILL` überspringt der Leser. Dort stehen Reste, nicht nur Nullen.
- `SHOC`, `SWVR`, `MSIC`: ab +8 zwei `u32` offenen Sinns (meist 0), bei +16 ein zweites Tag.

### Aufbau einer Datei

`CTRL` ist 24 Byte lang und steht am Anfang. Bei +12, +16 und +20 stehen die Größen von Musik, Strömen und Daten, zusammen die Dateigröße. In der Datei liegen die Teile in der Reihenfolge Daten, Ströme, Musik. Nur `GlblData` hat keine Teile, dort steht bei +16 `SYNC`.

| Teil | Inhalt |
|---|---|
| Daten | Ressourcen als `SHOC`-Folgen |
| Ströme | je Strom ein `SWVR` mit Namen, danach seine Ressourcen (`canm` und `snds`, nur `snds` bei Precinct Assault) |
| Musik | ein `SWVR` mit Namen, danach `MSIC`-Blöcke |

- `SWVR`: bei +16 `FILE`, ab +20 der Name, nullterminiert. Dahinter Reste.
- `SHOC` mit Untertyp `SHDR` (Kopf einer Ressource): +24 Typ, +28 Nummer, +32 Datengröße. Größere Köpfe (bis 104 Byte) tragen die Skripte eines Aktors (siehe Missionslogik), die übrigen Bytes sind offen.
- `SHOC` mit Untertyp `SDAT`: Nutzdaten ab +20. Die `SDAT` folgen ihrem Kopf, aneinandergehängt ergeben sie genau die Datengröße. Dazwischen kann `FILL` liegen.
- Ressourcen werden über (Typ, Nummer) angesprochen. Im Datenteil ist das Paar eindeutig, mit einer Ausnahme: `GlblData` hat zwei `Csfx` mit Nummer 1. In den Strömen wiederholt sich die Nummer je Strom.
- `MSIC`: +16 `MSIC`, +20 `u16` Blockzahl, +22 `u16` Blocknummer, +24 `u32` Frames (12256), ab +28 je Frame 2 Byte.

`fcdump.exe <Datei> [<Ordner>]` listet eine Datei auf und entpackt sie, Ziel immer unter `.local/`.

## Ressourcentypen

Typen und ihre Anzahl je Datei sind belegt, die Bedeutung ist vermutet, soweit nicht unten beschrieben.

| Typ | Inhalt |
|---|---|
| `Cbmp` | Textur |
| `Cobj` | 3D-Modell |
| `Ctil` | Geländestück |
| `Cptc` | Kartenraster |
| `Cact`, `Csac` | Aktoren und Spawner |
| `Cnet` | Wegenetz (gerichteter Graph) |
| `Cfun` | zeitgesteuerte Skripte |
| `RPNS` | Skripte (Bytecode, je Skript mit 0x00 beendet, Stapelmaschine) |
| `Cpyr` | Partikel (nur `GlblData`) |
| `Cfnt` | Schrift (nur `GlblData`) |
| `Cdcs` | Decals |
| `Cshd` | Tontabelle: welcher `Cwav` zu welchem Toncode gehört |
| `Csfx` | Effektdefinitionen (nur `GlblData`) |
| `Ctos` | Tabelle der Funksprüche |
| `Cwav` | Geräusche |
| `snds` | Ton eines Stroms |
| `canm` | Funkbild eines Stroms |
| `Cctr` | unbekannt |

Ressourcen mit Chunks benutzen denselben Aufbau wie der Container: Tag rückwärts, Größe einschließlich Kopf.

## Ton, Bild und Textur

Belegt:

| Was | Format |
|---|---|
| Effekte `Cwav` | fertige RIFF-WAV, PCM mono, 16 Bit, 22050 Hz. Die Größe im RIFF-Kopf ist bei einigen um 2 zu klein |
| Stimme `snds` | `u32` Byteanzahl, dann genau so viele Byte: PCM 8 Bit unsigned mono, 22050 Hz (Format und Rate am Programm abgelesen) |
| Funkbild `canm` | `u32` Bildzahl, 256 Farben zu je 15 Bit (Rot oben), je Bild 3072 Byte für 64 x 48 Punkte |
| Textur `Cbmp` | Chunks `CCB ` (76), `LkUp` (1032), `PX16` (8 + 256x256x2), `PLUT` (532) |
| Menübilder `FCopLAPD/febmp.bin` | `u32` Anzahl (178), dann vollständige BMP-Dateien hintereinander |

Vermutet: `MSIC` ist 8 Bit unsigned stereo mit etwa 14,2 kHz (genaue Rate offen). `PX16` ist ARGB1555, das Alpha setzt das Spiel zur Laufzeit. Die Filme `Video/*.mpg` sind MPEG-1.

## Funkspruch: `snds` und `canm`

Ein Strom ist ein Funkspruch: eine Stimme, bei manchen dazu ein Bild. Leser `engine/data/speech.cpp`, Abspielen `engine/sim/radio.cpp`.

Belegt an allen 16 Dateien (`tests/test_radio.cpp`): 1098 `snds` und 83 `canm` gehen ohne Rest auf, die 35 verschiedenen Bildfolgen sind im Bild sauber.

- **Bildanordnung:** Das Bild liegt so in der Datei, wie es in die Textur geht: 12 Zeilen zu 256 Byte, jede trägt die Bildzeilen y, y+12, y+24 und y+36 nebeneinander. Die Bildzeile y steht also an Zeile `4 * (y % 12) + y / 12` zu je 64 Byte. Am Programm bestätigt.
- **`Ctos`:** Chunk `tTOS`, `u32` 1, `u32` Anzahl, je Strom 12 Byte, die ersten 4 sein Versatz im Teil der Ströme. Die Reihenfolge ist die der Datei. Skripte nennen einen Funkspruch mit dieser Nummer.

Am Programm abgelesen:

- Ein Bild steht 1/10 s. Nach dem letzten verschwindet das Fenster, auch wenn die Stimme noch läuft. Ohne `canm` gibt es kein Fenster.
- Das Fenster ist das Bild in doppelter Größe (128 x 96) ab (508, 380) im Bild von 640 x 480. Im Original nicht im Bild verglichen: ohne Tonausgabe lädt es den Strom nicht.
- Sprüche warten in einer Schlange zu höchstens acht.

Am laufenden Original gesehen: Beim Start von Mission 1 verlangt es Strom 3 (`1_01_04`). Die Engine spielt ihn zum Einsatzbeginn. Die übrigen Sprüche stoßen Skripte an (FUT-5320).

Nicht gefunden: eine Warnung bei wenig Panzerung. Keine der Stimmen der 16 Dateien und kein Geräusch sagt etwas dazu (mit lokaler Spracherkennung durchgesehen, nicht im Test), die Engine spielt dort deshalb keinen Spruch.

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

Vermutet:

- Zeichenart: 12 und 13 addieren Licht, 11 ist mit Textur deckend und ohne halbtransparent, sonst heißt ungerade halbtransparent, ab 14 schwarz. An den Texturflächen einer Kiste (`Cobj` 82) alle 16 Werte im Original durchgeschaltet: 12 und 13 addieren, 14 und 15 sind schwarz, 11 ist deckend. Halbtransparenz ohne Textur ist damit nicht gemessen.
- `AnmD`: Art 0 hält das erste Bild, Ende 0 springt zur nächsten Spur, 1 läuft hin und her, 2 bleibt stehen. Die Engine spielt bei Aktoren die erste Spur, bei den Beinen des Spielers die Spur der Bewegung, jeweils samt den Nachfolgern. Spuren dürfen im Kreis aufeinander folgen (der Lauf des Walkers).
- `3DTA` (UV-Animation): `u32` Anzahl, je 16 Byte: Bildzahl, bei +4 `u16` Dauer (Einheit 0,001652 s), bei +8 Offset der uv-Sätze, bei +12 Offset des `3DTL`-Eintrags + 4. Dahinter je Bild vier uv-Paare.
- Effektflächen (`3DRL`: `u32` 3, Anzahl, Radien als `i16` je Bild): Billboard und Leuchtscheibe stehen an einem Vertex mit zwei Radien zum Betrachter, eine Linie verbindet zwei Vertices. Eine Leuchtscheibe blendet von der Mittenfarbe zur Randfarbe und addiert Licht, beide Farben doppelt und je Kanal gekappt. Scheibe, Linie und Billboard sind im Bild gegen das Original geprüft (unten).
- `3DBB` (Kästen je Animationsbild): `u32` Kästen je Bild, `u32` Anzahl der Einträge, je 16 Byte acht `i16`: Mitte (x, y, z), halbe Größen, Radius, Bodenradius (alle / 512 Zellen). Bei mehreren Kästen umschließt der erste das Ganze, die anderen seine Teile, Kasten k in Bild f steht bei k × Bildzahl + f. Mitte und Radius sind an den Beinen des Walkers am Original gemessen: mit dem Radius berührt er Auslöserboxen, um die Mitte steht die Umbaukamera. Halbe Größen und Bodenradius prüft der Kontakt mit Aktoren (`steuerung.md`).
- `3DMI`-Skalierung ist offen.

### Licht

Im Bild gegen das Original geprüft (Mission 1): Modelle zeigen nur die Vorderseite. Beleuchtete Flächen haben die Helligkeit 32 + max(0, cos) × Grauwert, höchstens 255, mit 128 als unverändert. Das Licht kommt mit (Ost 1, oben 4, Nord -2) / √21.

## Aktoren `Cact` und `Csac`

Belegt an allen 7506 Aktoren (`tests/test_model.cpp`, Leser `engine/data/actors.cpp`):

- Chunk `tACT`: `u32` Nummer (gleich der Ressourcennummer), `u8` Klasse und 3 Nullbytes, `i32` Süden, `i32` Höhe (immer 0), `i32` Osten, danach die Felder der Klasse. Position 16.16, **eine Einheit sind 8 Zellen**, ohne Versatz. Aktoren mit Weg stehen damit auf einem Knoten ihres Netzes (alle bis auf einen).
- Chunk `aRSL`: `u32` Nummer, dann je Steckplatz 4 Byte Typ (rückwärts, `NULL` = leer) und `u32` Nummer. Alle genannten `Cobj` gibt es in ihrer Datei.
- `Csac` hat zusätzlich `tSAC`: `u32` Nummer, `i16` Abstand (Takte = Betrag × 5), `u16` gleichzeitig höchstens, bei +8 `u16` Flags (Bit 0 wartet auf ein Skript), `u16` insgesamt höchstens (Zählweise am Programm abgelesen).

`Cnet`: ein Chunk, bei Inhalt +6 `u16` Knotenzahl, ab +8 je Knoten 12 Byte: `u32` mit drei Nachbarn zu 10 Bit ab Bit 2 (0x3FF = keiner), `u16` vierter Nachbar (ab Bit 6), `i16` Osten, `i16` Süden (beide 1/32 Zelle) und ein `i16` für die Höhe. Dessen untere 4 Bit wählen den Boden, auf dem der Knoten steht (0 oberster, 1 unterster, ab 2 der wievielte von unten), nur bei 5 ist der ganze Wert selbst die Höhe in 1/512 Zelle. Belegt an `M3A` (`path_nodes_of_mission_2_stand_on_the_floors_of_the_map`): als Höhe gelesen lagen die Knoten der fliegenden Kanzel bis zu 21 Zellen unter der Karte. Am Programm abgelesen: Bits 0 und 1 des `u32` sind Knotenflags, Bit 1 sperrt den Knoten (niemand fährt ihn an, bis ein Skript ihn öffnet), und die unteren 4 Bit des vierten `u16` zählen, wer den Knoten gerade belegt. Gesperrte Knoten haben `LAX1`, `LAX2`, `M1A1`, `M2C`, `M3A`, `M3B` und `OV` (in den Dateien gezählt). **Belegt** an `M3B` (`nobody_drives_to_a_node_the_map_file_blocks`): 8 gesperrte Knoten, niemand fährt sie an.

Klassen (Namen vermutet): 1 Spielerwalker, 5 Fahrzeug auf Weg, 6 stehender Aktor, 8 Geschützturm, 9 Flugzeug, 10 Aufzug, 11 Gegenstand, 12 begehbarer Gegenstand, 14 Kontaktauslöser, 16 Fundstück, 20 Turm auf Weg, 25 bewegter Gegenstand, 26 Läufer auf Weg, 27 pendelnder Schütze, 28 Mehrfachturm auf Weg, 29 Teleporter, 30 Turm mit Anbauten, 31 Kraftfeld, 32 Versorgungsstation, 33 dreiteiliger Turm, 34 Videobildschirm, 35 Kartenmarken, 36 neutraler Turm, 37 gegnerisches Führungsflugzeug, 38 angehängte Trefferzone, 87-90 und 92-94 Effektdefinition, 91 Schadenseffekt, 95 Auslöserbox, 96 Szenerie, 97 Decal, 98 Waffe, 99 Spielerwaffe. Jede andere Zahl gilt als unbekannt.

### Trefferpunkte und Waffen

Offsets im Klassenteil von `tACT` (ab Byte 20), Leser `engine/data/actors.cpp`, Regeln in `kampf.md`. "Belegt" heißt an den Dateien geprüft (`tests/test_combat.cpp`), "Programm" heißt am Programmcode abgelesen und nicht am laufenden Original nachgemessen.

### Zeichnen

Offsets wie oben ab Byte 20 von `tACT`. Winkel: 4096 je Umdrehung, erst um die Ostachse, dann um die Südachse, dann um die Senkrechte.

- Bodenwahl (ein `i8`): 0 oberster Boden, 1 unterster, ab 2 der wievielte von unten, negativ keiner. Jede Bodenfläche der Kachel zählt, auch steiler als 45 Grad, nur die senkrechten Wandformen nicht (am Programm abgelesen). In M3B und OV stehen Säulen und Zugbrücken an solchen Böschungen.
- Ein Fahrer auf einem Wegknoten steht auf dem Boden, der der Knotenhöhe am nächsten liegt: unter einem Dach bleibt er unten (am Original an act71 in `M2C` gemessen).
- Decal (97): `u8` Flags (`0x02` halbtransparent, `0x10` addiert Licht und nimmt die Farbe), `u8` Textur-Nummer, ab 2 `i16` Höhe in 1/512 Zelle, Breite, Höhe, drei Winkel, `u8` Bodenwahl, 3 Byte Farbe. `Cdcs`: `u32` Anzahl, je 8 Byte u, v, Breite, Höhe, Seite, 2 offene Byte, Nummer. Belegt im Bild: Lage pixelgenau, additiver Dunst samt Farbreihenfolge.
- Szenerie (96): Gier, Rollen, Nicken, Höhe, `u8` Bodenwahl, `u8` Flags (`0x40` Rollen gehört der Animation), Tempo, ab 11 Größe je Achse in 1/64. Belegt im Bild an den Bäumen beim Start.
- Videobildschirm (34): ab 16 Breite und Höhe in 1/512 Zelle, drei Winkel, Höhe der Mitte, ab 28 Flags (1 beidseitig). Er zeigt das Bild des laufenden Funkspruchs, dasselbe wie das Funkfenster. Ohne laufendes Video ist er nicht zu sehen. Belegt an `M4A1` (`tests/test_model.cpp`): acht Bildschirme, mit Funkbild lesbar und richtig herum (im Bild geprüft). Am Programm abgelesen, nicht am Original gesehen (Mission 1 hat keinen): das Original zeigt ihn nur während eines Videos, mit demselben Einzelbild wie das Fenster. Die Engine hebt ihn um 1/256 Zelle von der Wand ab, sonst flimmern beide ineinander.
- Neigung mit dem Boden (am Programm abgelesen): Türme (8, 33, 36) mit Bit 0 in Offset 48, Aktoren mit Weg (5, 6, 9) mit `0x100` oder `0x200` in Offset 32.

### Vergleich der Modelle und Aktoren mit dem Original

Mission 1, Original (Software-Renderer, 640 × 480) gegen Engine mit derselben Kamera, Bildöffnung 26,4 Grad. Kamerapunkte: Start `141.46,6,-142.42,0,-29`, Platz `122.42,5.39,-149.0,-1.4,-29`, Türme `99.1,6.75,-141.17,-0.7,-29`, Station `102,23.5,-125.4,0,-81.74`.

Behoben:

- Rückseiten der Modelle wurden gezeichnet, Modelle waren unbeleuchtet.
- Decals fehlten, darunter der additive Dunst.
- Szenerie stand ohne Höhe, Größe und Neigung da (Bäume zu hoch).
- Die Leuchtscheibe der Gegenstände (`Cobj` 111) stand in der Engine still auf Türkis, im Original läuft sie zwischen Blau und Violett: `3DAL` wurde nicht gelesen.

Deckungsgleich: Gelände, Decals, Szenerie, die Teile von Turm und Versorgungsstation samt Ausrichtung der Station, Leuchtscheiben, Linien und Billboards. Linien (`Cobj` 15 und 125) und Billboard (`Cobj` 143) stehen in Mission 1 nur an Geschossen; für den Vergleich hingen in einer Kopie der Missionsdatei Szenerie-Aktoren an diesen Modellen.

Bleibende Unterschiede:

- Das Original malt von hinten nach vorn, die Engine hat einen Tiefenpuffer: Dunst und einzelne Figuren liegen dort über Dingen, die hier davor liegen. Eine Linie oder ein Billboard direkt am Boden ist dort ganz zu sehen, hier schneidet der Boden die untere Hälfte ab.
- Auf der Kiste beim Gang zur Station (`Cact` 57) zeigt die Engine links unten 7 Pixel der Leuchtscheibe von `Cobj` 64, die `Cact` 174 durch die Kiste trägt. Das Original malt die Kiste darüber; blendet man die Kiste aus, ist die Scheibe auch dort zu sehen.
- Beleuchtete farbige Flächen (Zeichenarten 6, 7, 10 und 11) verlieren im Software-Renderer den Blauanteil: Grau wird oliv, Blau wird schwarz, Rot bleibt. Die Engine zeigt die Farbe aus den Daten. Eine Stelle in Mission 1, an der man das ohne Eingriff sieht, ist nicht gefunden.

Offen:

- Gegner, die erst ein Skript in die Welt setzt, fehlen.
- Türme zielen im Original auf Gegner, hier stehen sie in ihrer Grundstellung.
- Videobildschirme sind nicht gegen das Original im Bild geprüft: Mission 1 hat keinen, und ohne Ton lädt das Original im Prüfaufbau keinen Sprachstrom, also auch kein Video.

### Felder lebender Aktoren

Jeder Aktor, der in der Welt lebt (nicht Effekte, Auslöser, Szenerie, Decals, Waffen):

| Offset | Typ | Inhalt | Stand |
|---|---|---|---|
| 0 | `u32` | Flags: `0x80` kein direkter Schaden, `0x200080` kein Flächenschaden, `0x20005` kein Ziel, `0x40` hält den Spieler auf, `0x200` Schüsse von Aktoren treffen ihn immer, `0x80000` wirft einen Schatten | Programm |
| 4 | `i16` | Trefferpunkte | Programm |
| 6 | `i16` | Kontaktschaden | Programm |
| 8 | `u8` | Team, der Spieler hat 31, in Precinct Assault 1 (rot) | Programm |
| 9 | `u8` | Gruppe, Zielart 3 der Waffenblöcke fragt danach | Programm |
| 11 | `u8` | Rang als Ziel, das Programm begrenzt ihn auf 15 | Programm |
| 14, 15 | `u8` | Versatz der Textur nach U und V, für alle Flächen des Modells | Programm, belegt im Bild |

Waffen: Klasse 98 ist ein Block von 32 Byte, Klasse 99 hat 68 Byte: `u8` Nummer, `u8` Platz (0 Gun, 1 Heavy, 2 Special), 2 offene Byte, ab 4 der normale Block, ab 36 der verstärkte. Steckplatz 0 nennt das Geschossmodell, bei Klasse 99 Steckplatz 3 das verstärkte (Test `special_weapon_effects_and_models`). Das Mündungsfeuer hängt am Geschoss: beim Spieler aus Bank 1, bei Gegnern aus Bank 0.

- Belegt: die Längen 32 und 68 an allen 15 Karten, `GlblData` hat keine. Jede Karte hat dieselben 15 Spielerwaffen (Nummern 0, 1, 2, 3, 5, 16, 18 bis 21, 32 bis 36), Platz = Nummer / 16.
- Belegt: die Werte der drei Startwaffen (0, 16, 32) und der vier anderen Gun-Waffen (1, 2, 3, 5) Heavy-Waffen (18 bis 21) und Special-Waffen (33 bis 36) sind an allen Karten gleich.

| Offset im Block | Typ | Inhalt | Stand |
|---|---|---|---|
| 0 | `u8` | Art: 10 bis 12 sofort, 13 Schild, 14 Flammen, 4 Bogen, 20 Bogen mit Teilung am höchsten Punkt, 5 Mine, 9 Granate, 15 Druckwelle, 17 Strahl, 21 Drohne, 3 folgt dem Ziel, 2 hält vor und folgt beim Spieler dem erfassten Ziel, bei Aktoren fliegt es geradeaus (`kampf.md`) | Programm |
| 1 | `u8` | Flags (2: Flächenschaden sinkt mit dem Weg, 4: Spezialwaffe nur je Tastendruck, der nächste zündet den Schuss, 8: das Geschoss dreht sich) | Programm |
| 2, 4 | `i16` | Munition zu Beginn und höchstens | Programm |
| 6 | `u8` | Schüsse bis zum Nachladen | Programm |
| 8, 10 | `i16` | Nachladezeit und Abstand: Wert × 4096 / 218 Takte zu 1/300 s, ein negativer Abstand verkürzt das Nachladen | Programm |
| 12 | `i16` | Schaden | Programm |
| 14 | `i16` | Streuradius: Wert × 16, 8192 ist eine Zelle | Programm |
| 16 | `i16` | Art 13: wie weit er je Achse sucht, Wert × 16. Kleiner als der Radius: Radius × 8 / 5. Art 5: wie nah ein Gegner der Mine kommen darf, ebenso | Programm |
| 18 | `i16` | Tempo: Wert / 300 × 16 Positionseinheiten je Takt | Programm |
| 20 | `i16` | Beschleunigung: Wert × 256 / 300 / 16 je Takt und Takt | Programm |
| 22 | `i16` | Reichweite: Wert × 16. Bei Bogenschüssen die Schwerkraft je Sekunde² | Programm |
| 24 | `i16` | Art 5 und 9: Zünder, wie die Zeiten bei +8. Bei den übrigen offen | Programm |
| 26, 27, 28 | `u8` | Trefferwirkung, Mündungswirkung, Ton | vermutet |

Ein Block der Klasse 98 hat denselben Aufbau, nur steht bei +0 die Nummer der Waffe und bei +1 die Art. Munition -1 heißt unbegrenzt.

### Versorgungsstationen und Fundstücke

Leser `station_def` und `item_def`, Regeln in `anzeige.md`. Belegt (`tests/test_supplies.cpp`): Stationen gibt es nur in den Karten von Crime War, Fundstücke (58, alle `Csac`) nur in Precinct Assault, jede Station füllt ganz auf (Menge -1).

| Klasse 32, Offset | Typ | Inhalt | Stand |
|---|---|---|---|
| 22 | `i16` | Öffnungsradius: (Wert + 1024) / 512 Zellen | Programm |
| 24 | `u32` | was sie gibt (Bitmaske) | Werte belegt, Wirkung Programm |
| 30 | `i16` | Sekunden bis wieder bereit, negativ nie | Programm |
| 32 | `i16` | Menge, negativ füllt ganz auf | Programm |

Steckplatz 0 nennt das Modell der Station (Animationen 0 Ruhe, 1 öffnet, 2 offen, 3 schließt), Steckplatz 2 das, was offen darin zu sehen ist.

| Klasse 16, Offset | Typ | Inhalt | Stand |
|---|---|---|---|
| 22, 24, 26 | `i16` | halbe Kanten des Fangquaders (Süd, Höhe, Ost), × 16 | Programm |
| 32 | `u32` | was es gibt | Werte belegt, Wirkung Programm |
| 38 | `i16` | Drehtempo | Programm |

Von "was es gibt" sind `0x40000` die Tarnung (13500 Takte) und `0x80000` der Schild (6000 Takte), am Programm abgelesen.

| Klasse 9, Offset | Typ | Inhalt (Flugzeug, am Programm abgelesen) |
|---|---|---|
| 16 | Waffenblock | die Waffe, schießt nur im Verfolgen |
| 32, 33, 34 | `u8`, `u8`, `i16` | Suchmodus, Zielart und Wert wie im Waffenblock: wen es verfolgt |
| 36 | `u8` | Anfangszustand: 0 verfolgen, sonst umherfliegen |
| 37 | `u8` | 1 beginnt an einem Zufallspunkt, 2 beginnt 16 Zellen höher, 4 startet vom Boden, 8 Lage aus 60 (Osten) und 62 (Süden), je v / 16 Zellen |
| 38 | `i16` | Suchweite, × 16 / 8192 Zellen |
| 40 | `i16` | näher als v / 512 Zellen weicht es aus |
| 42, 44, 46 | `i16` | Höhe über Grund: mindestens, gewünscht, höchstens (v / 512 Zellen) |
| 48 | `i16` | Drehtempo, v × 300 / (8 × 131072) rad/s |
| 50 | `i16` | Tempo, v / 512 Zellen/s |
| 52, 54 | `i16` | Umherfliegen: Punkte bis v / 2048 Zellen südlich und östlich der Heimat |
| 56, 58 | `i16` | Dauer Verfolgen und Umherfliegen, v × 300 / 256 Takte |

| Klasse 29, Offset | Typ | Inhalt (Teleporter) | Stand |
|---|---|---|---|
| 16, 20 | `i32` | Ziel: Osten und Süden, v / 4096 Zellen | am Original gemessen |
| 24 | `i16` | Ziel: Höhe über dem Boden dort, v / 512 Zellen | Programm |
| 26, 27 | `u8` | Boden am Ziel und am Teleporter | Programm |
| 29, 30 | `u8`, `i16` | wer ihn benutzen darf: 1 Aktorklasse, 2 Aktornummer | Programm |
| 32 | `i16` | Radius, v / 512 Zellen | Programm |
| 34 | `i16` | Höhe des Teleporters über seinem Boden, v / 512 Zellen | Programm |

### Radar und Kartenmarken

- Offset 10 (`u8`) jedes lebenden Aktors: Farbe und Form auf Radar und Karte (`anzeige.md`). Programm, in Mission 1 im Bild verglichen.
- Klasse 35: `u8` Spieler bei +16, `u32` bei +20 mit je 3 Bits für 8 Marken (1 Randpfeil, 2 Karte, 4 Radar), 8 Farbbytes ab +24, ab +32 je Marke `i16` Osten und `i16` Süden in 1/16 Zelle. Belegt an `M2C` (eine Marke), Bedeutung Programm.

### Schrift und Anzeigebilder

`GlblData` enthält `Cbmp` 11 (Abzeichen, Waffensymbole, Radarscheibe) und 7 Schriften `Cfnt`. Bei 640 × 480 nimmt das Original `Cfnt` 3. Aufbau: `FNTP`, bei +0x0A `u16` Zeichenzahl, +0x14 `u32` Offset der Tabelle, +0x1C `u32` Offset des Bildes. Je Zeichen 11 Byte: Code, 0, Breite, Höhe, `u16` x, `u16` y, `i8` Vorschub, `i8` x-Versatz, `i8` y-Versatz. Bild: bei +4 `u16` Breite, +6 `u16` Höhe, ab +0x10 4 Bit je Punkt, das obere Halbbyte links. Belegt im Bild: die Munitionszahlen sind deckungsgleich mit dem Original.

### Gegner

Am Programm abgelesen, die Werte an `M2C` geprüft (`tests/test_enemies.cpp`). Waffenblock, 8 × `i16`:

| Offset | Inhalt |
|---|---|
| 0 | Nummer der Waffe (Klasse 98), negativ keine |
| 2 | Flags: `1`/`2`/`4` kein Schuss nach vorn/hinten/zur Seite, `0x800` nur fast genau voraus (`kampf.md`), `0x40` Ziel nach Rang, `0x100` abgeschaltet bis zu einem Skriptbefehl, `0x200` Schüsse treffen jeden Aktor, `0x1000` Flächenschaden nimmt mit dem Weg ab, `0x2000` Drall, `0x4000` sucht vor jedem Schuss neu |
| 4 | `u8` Suchart (3 mit freier Sicht), `u8` Zielart (0 keine, 1 Aktorklasse, 2 Aktornummer, 3 Gruppe, 4 Team, 5 Teams als Bitmaske, 7 Flag) |
| 6 | Ziel dazu |
| 8, 10 | Such- und Haltekegel, 4096 ist rundum |
| 12 | Reichweite: Wert × 16 / 8192 Zellen |
| 14 | Suchabstand: Wert × 4096 / 218 Takte |

- Klassen 5, 6, 8, 9, 20, 26, 27 und 30: ein Block ab Offset 16. Klasse 28: je ein Block ab 16, 64, 80 und 96 für die Türme auf den Steckplätzen 3 bis 6. Das Byte 56 + i sind Flags des Turms: 1 eigene Trefferpunkte (er lässt sich einzeln erfassen und abschießen), 4 ohne Waffe. Belegt an Spawner 65 von `M3A`: vier Waffen, zwei Türme mit eigenen Trefferpunkten (`the_big_tank_of_mission_2_loses_its_guns_one_by_one`).
- Wege (Klassen 5, 20, 26, 28), ab 32: `u16` Flags (1 darf umkehren, 8 bremst nie für andere, `0x10` folgt dem Boden, `0x4000` man kann darauf stehen, `kampf.md`), `i16` Tempo (Einheiten je Takt = (Wert × 256 / 300) / 16, 8192 sind eine Zelle), `i16` Höhe über den Knoten (Wert × 16 / 8192 Zellen). 38 Tempo in Kurven, 40 Zunahme und 42 Abnahme des Tempos je Takt (in der Einheit des Tempos). 8, 38, 40 und 42 am Programm abgelesen, 38 nutzt die Engine nicht.
- Klasse 5, ab 52: 52 die Animationsspur im Leben, 53 Zeichenflags, 54 die Spur der Todesanimation (`u8`, 255 keine), alles nur bei Modellen mit Spuren. Am Programm abgelesen (`PathVehicleHandler` 0x424e60), an `M1A1`, `M3B` und `LAX1` geprüft: jede genannte Spur endet mit Signal 3 (Test `a_shot_vehicle_plays_its_death_track_before_it_is_destroyed`).
- Türme (6, 8, 30): 36 Blickrichtung, 40 Drehgeschwindigkeit (je Takt (Wert × 16 / 218) / 16 von 4096), 44 Flags (`0x10` man kann darauf stehen, `0x20` begrenzt).
- Neutrale Türme (36), ab Offset 16 und 36 wie Klasse 8, dazu je Seite (rot, blau) ein Byte: 52, 53 Team, 54, 55 Radarfarbe, 56, 57 Schritt des Texturversatzes nach U und V (einmal für Rot, zweimal für Blau). 58 `u16` Abstand zum Übernehmen in 1/512 Zelle, zu dem das Programm 1024 addiert.
- Klasse 27: 13 der Ton des Aktors (`u8`, Nummer der Tontabelle), 32 Flags (1 wechselt nur auf ein Skript, 2 versteckt ohne direkten Treffer, 4 dreht sich oben zum Spieler, 8 steht am Ausfahrziel platziert, der Versatz zählt dann rückwärts, `0x10` dreht sich oben um, `0x20` genaue Wartezeiten, `0x40` sein Ton nur, solange er auf- oder abtaucht, `0x80` taucht erst auf, wenn die versteckte Spur auf ihrem letzten Bild steht), 38, 40, 42 Versatz nach Osten, Süden, oben (`i16`, Wert / 512 Zellen), 44 Tempo (`i16`, Wert × 16 / 300 Einheiten je Takt, 8192 sind eine Zelle), 46 und 48 Wartezeit unten und oben (Wert × 4096 / 218 Takte), 50 bis 54 die Animationsspuren versteckt, auftauchen, abtauchen, oben, Schuss (`u8`), 55 Zeichenflags, 56 die Spur der Todesanimation (`u8`, 255 keine). Belegt an `M2C`: die Felder 13 und 46 bis 54, die Tests lassen act202 auf- und abtauchen und act193 schießen. Die Flags 1, `0x10`, `0x80` und die Nachrichten 85 und 86 sind am Programm abgelesen, die Tests setzen sie an act202.

Vermutet, nur im Bild geprüft:

- Drehung: Feld `i16`, 4096 je Umdrehung, 0 blickt nach Osten, ein Viertel weiter nach Süden. Versatz in den Klassenfeldern je Klasse in `engine/data/scene.cpp`. Belegt im Bild nur am Spielerwalker (blickt nach Norden). Klassen ohne Feld mit Weg blicken zum nächsten Knoten.
- Höhe: oberster Boden unter dem Aktor, bei Bodenwahl 1 der unterste, dazu ein `i16`-Versatz (4096 = 8 Zellen).
- Walker: Beine (Steckplatz 0), Cockpit (2) auf deren Anbaupunkt, Geschützgondel (3) an den Knochen 2 und 4 des Cockpits, Lichtleiste (4) und Pilot (5) am dritten Anbaupunkt.
- Spawner mit Flag-Bit 0 erzeugen erst, wenn ein Skript sie einschaltet.

## Effekte, Töne und Wracks

Leser `engine/data/effects.cpp`, Verhalten `engine/sim/effects.cpp`, Tests `tests/test_effects.cpp` (an `GlblData` und `M2C`). Alle Zahlen little endian.

### `Cpyr`: Partikelbilder

Belegt: eine Ressource in `GlblData` mit drei Chunks.

| Chunk | Inhalt |
|---|---|
| `PYDT` | `u32` Anzahl der Arten (8), je Art `u8` Nummer, `u8` 0, `u8` Bildzahl, `u8` offen, dann je Bild 8 Byte: u, v, 2 offen, Breite, Höhe, Seite, 1 offen |
| `PYPL` | je Art `u32` (Nummer × 65536) und 256 Farben zu je 15 Bit, Rot in den oberen Bits |
| `PIX8` | zwei Seiten zu 256 × 256 Farbindizes |

Die Arten sind 1, 3, 5, 6, 7, 8, 10 und 11, jede mit einem Bild. Vermutet: Bit 15 einer Farbe markiert mischende Punkte, die Engine addiert alle Bilder wie Licht.

### `Cshd`: Tontabelle

Belegt an den Dateien: kein Chunk-Kopf. `u16` Version 4, `u16` Zahl der Gruppen, je Gruppe `u16` Schlüssel, `u16` Zahl der Einträge, `u16` Offset ab Anfang. Ein Eintrag hat 12 Bytes:

| Offset | Inhalt |
|---|---|
| 0 | `u16` Platz zur Laufzeit |
| 2 | `u16` Nummer des `Cwav` |
| 4 | `u8` vermutet Lautstärke (7 oder 9) |
| 5 | `u8` wie oft gleichzeitig (auf 1 bis 4 begrenzt) |
| 6 | `u8` offen |
| 7 | `u8` 1: der Ton der Spielerseite, sonst der Ton der Welt. Am Programm abgelesen: die erste Tabelle gilt für Töne mit Ort (Dauertöne von Walker und Aktoren), die zweite für einmalige |
| 8 | 4 × `u8` Toncodes, 0 keiner |

Waffen und Effekte nennen nur den Toncode. Die Tabelle aus `GlblData` gilt überall, die einer Mission ergänzt sie (`M2C`: die Codes ihrer Gegner, `Cwav` ab 128). Vermutet: stehen mehrere Einträge zu einem Code, nimmt die Engine immer den ersten.

`Cwav` sind 94 Geräusche in `GlblData` und 33 in `M2C`, alle PCM mono, 16 Bit, 22050 Hz.

### `Csfx`: Effektdefinitionen

Belegt: zwei Ressourcen in `GlblData`, jede eine Folge von `tACT`-Chunks wie bei Aktoren. Der erste Satz ist von der Klasse 86, sein erstes Byte nennt die Bank (0 oder 1). Die übrigen sind Definitionen der Klassen 87 bis 94. Bank 1 sind die Mündungsfeuer, Bank 0 Treffer und Explosionen. Die Effektaktoren einer Mission kommen zur Bank 0.

Gemeinsame Felder, Offsets im Klassenteil von `tACT` (ab Byte 20): 0 `u8` Nummer, 1 `u8` Folgeeffekt, 2 `u8` Toncode, 4 und 6 `i16` Winkel und 8 `i16` Abstand eines Versatzes (512 je Zelle, 6 = 1024 heißt nach oben), 16 `i32` Verzögerung des Folgeeffekts (65536 je Sekunde), 20 `i8` Wiederholungen (0 endlos, negativ keine), 22 `i16` deren Abstand, 30 `u16` Flags (`0x800`: der Folgeeffekt kommt erst nach der letzten Wiederholung, nach endlosen also nie; `0x1000`: die Wiederholungen enden mit dem Besitzer).

**Wiederholungen** (Felder 20 und 22), am Programm abgelesen (`StepEffectInstance`): jede ist derselbe Effekt noch einmal, mit Ton, ohne Folgeeffekt und ohne eigene Wiederholungen. Nur der Punktschauer (94) wirft in derselben Instanz neu, ohne Ton. Endlose hören mit dem auf, woran sie entstanden. An einem festen Ort zeigt die Engine sie einmal. Test: `an_effect_made_at_a_place_repeats_by_its_definition`.

**Angehängte Effekte** (Schadenstabelle Byte 4, Nachricht 100): einmal erzeugt, bleiben sie, bis der Aktor weg ist oder Nachricht 101 kommt. **Belegt** an den Daten (`an_effect_that_hangs_on_an_actor_repeats_until_it_is_taken_down`, `the_idol_of_mission_3_stands_in_rings_of_light`, `effects_from_the_start_show_on_the_actors_whose_table_names_one`). Sie bleiben, während der Aktor umfällt. Effekt 234 von `M3A` (Klasse 89, Dauer 0) sprüht nicht: er ist eine dauernde blaue Scheibe um jeden der vier Generatoren, mit dem laufenden Original verglichen (`the_generators_of_mission_2_stand_in_blue_discs`).

**Größen vom Besitzer:** ein Wert 0 steht für den Radius seines Modells (3DBB, erstes Bild), ein negativer für Wert / 4096 mal diesen. Das Original hält ihn beim Aktor bei `+0x68` (8192 je Zelle), an drei Aktoren im laufenden Programm abgelesen (`effect_sizes_count_from_the_radius_of_the_model`). Ohne Modell 0,5 Zellen.

**Versatz** (Felder 4 bis 8): der Effekt steht um den Abstand in Richtung der Winkel neben seinem Ort. Die Engine baut nur den senkrechten Anteil, ein zufälliger Winkel (unter 0) gilt als keiner.

| Klasse | Effekt | Felder |
|---|---|---|
| 87 | Leuchten in drei Farbstufen: am Geschoss ein Schweif, an einem Trümmerstück eine Flamme | 12 `i32` wie lange es auf einem Trümmerstück brennt (1/65536 s), 32 `i16` Größe, 34 `i16` Zuwachs, 36, 39, 42 Farben, 46, 48, 50 `i16` Dauern (1/4800 s), 52 `i16` Abstand der Schweifpunkte, 58 `i16` Tempo (Wert × 300 / 131072 Zellen je s), 62 `i16` Beschleunigung nach oben (Wert × 90000 / 2^25 Zellen je s²), 66 `u16` Flags (2: auf jedem Punkt ein Flammenbild, Bild 10 aus `Cpyr`; 4: das Band ist ohne Textur) |
| 88 | Strahl: zackige Linien von einer Mitte zu zufälligen Punkten darum | 12 `i32` Dauer (65536 je Sekunde, 0: so lange wie der Besitzer), 20 `i8` Wiederholungen (negativ: keine), 22 `i16` deren Abstand, 30 `u16` Flags, 32 `i16` Reichweite, 34 `i16` Stücke je Linie, 36 `i16` Linien, 39 Farbe, 42 `i16` Verblassen (4800 je Sekunde), 44 `i16` Streuung je Stück (65536 je Zelle), 46 `i16` Drift, 48 `i16` Takte bis zum nächsten Einschlag, 52 `i16` halbe Breite, 54 `u16` Flags. Siehe unten |
| 89 | Lichtscheibe (`docs/kampf.md`) | 32 `i16` Radius in 1/512 Zelle (0 und negativ: vom Besitzer), 34 Ecken, 36 `i16` Wachstum, 38, 40 `i16` Dauern der Farbwechsel, 42, 45 Mitte, 48, 51 Rand |
| 90 | Trümmer: die Flächen des zerbrochenen Modells (`kampf.md`, "Debris") | 12 `i32` Dauer (1/65536 s, 0 bis zum Boden), 32 `u8` Effekt am Landepunkt, 33 `u8` Effekt, den Stücke mitziehen, 34 `i8` wie viele von ihnen (-1 alle), 36, 38 `i16` Tempo (von 38 bis 38 + (38 - 36)), 40, 42 `i16` Aufschlag von bis, 44, 46 `i16` dessen Richtung (ringsum, über der Waagrechten, 4096 je Umdrehung), 48, 50 `i16` Drall von bis, 52 `i8` Schwerkraft in Prozent, 53 `i8` Anzahl Flächen (0 alle, höchstens 50), 54 `u8` Flags (4: kein Tempo nach oben oder unten, 8: das Modell fliegt am Stück) |
| 91 | Schadenstabelle, siehe unten | |
| 87 als Flamme einer Waffe | wächst im Flug | 32 `i16` Radius am Anfang, 34 `i16` Zuwachs über die ganze Dauer, 46 bis 50 drei Dauern, 52 `i16` Abstand zur nächsten, 58 `i16` Tempo |
| 92 | wachsender Ring | 20 `i8` Wiederholungen, 22 `i16` deren Abstand, 26 `i16` Schaden (eine Waffe setzt ihren ein), 32 `i16` Tempo (Wert × 300 / 256 je Sekunde), 36 `i16` Endradius, 38 `i16` Breite, 46 Farbe, 49 zweite Farbe, 52 `i16` Dauer des Verblassens, 40 und 42 `i16` Winkel um die Senkrechte und Kippung (4096 je Umdrehung, 1024 liegt flach), 56 `i16` Anfangsradius (negativ: Wert / 4096 mal den Modellradius des Besitzers), 58 und 60 `i16` Zuwachs der beiden Winkel je Takt in 1/256, 62 `u16` Flags (`0x40` Kugel statt Ring, `0x80` nur ihre obere Hälfte) |
| 93 | ein Bild aus `Cpyr`, zum Auge gedreht | 12 `i32` Dauer (1/65536 s), 32 `u8` Bild, 34 `i16` halbe Breite in 1/512 Zelle, mindestens 40 (negativ: Wert / 4096 mal den Modellradius des Besitzers, 0: dieser), 38 `i16` Steilheit des Flugs (vermutet, 4096 je Umdrehung), 40 `i16` Tempo (Wert × 300 / 131072 Zellen je s), 42 `i16` Beschleunigung nach oben (wie bei 87), 45 Farbe, 49 Endfarbe, 52 `i16` Farbwechsel (4800 je Sekunde), 54 `i16` Wachstum, 62 `i16` Drehung, 66 `u16` Flags (`0x20` ohne `0x10`: zieht Farbe ab, dunkler Rauch) |
| 94 | Schauer aus Punkten, siehe unten | 12 `i32` Dauer (1/65536 s, 0: bis zum Boden), 32 `i16` Anzahl, 36, 38 `i16` kleinstes und größtes Tempo (1/512 Zelle je s), 40 `i16` Schwerkraft (Wert × 0,08 Zellen je s²), 42, 44, 46 Richtung und Betrag des Drifts, 48, 50 `i16` Zug zum Drift und Masse (Verhältnis je s), 56, 58 `i16` flachster und steilster Abflug (4096 je Umdrehung), 60 `i8` Punktgröße in Bildpunkten bei 640x480 (negativ: 1 bis so viel), 61 Farbe, 64 Endfarbe, 68 `i16` Dauer des Farbverlaufs (1/4096 s), 70 `u8` Farbart (1: die Farbe läuft als Summe aus, Blau zuerst; 2: hin und her), 71 `u8` Mischart, 72 `i16` Radius des Starts (negativ: bis so viel), 74, 75 `u8` Streuung von Tempo und Ort in Bit |

**Flammen auf Wracks.** Effekt 59 (Klasse 90) lässt zwei der zehn Trümmerstücke den Effekt 117 (Klasse 87) mitziehen. Liegt ein Stück, entsteht jedes Mal ein neuer Punkt, sobald der letzte um den Abstand gestiegen ist: fünf Sekunden lang eine Flamme. Am Original gemessen (Turm 60 von `M3A`), die Felder im Test (`a_broken_turret_burns_where_its_pieces_land`). Tempo und Richtung sind am Programm abgelesen. Vermutet: dass alle Stücke den Boden unter dem Zerbrochenen nehmen.

**Schleifen.** Ketten, die auf sich zurückführen (21 und 22, 150 und 151), enden im Programm mit dem, was sie gemacht hat. Ein Treffer zeigt von ihnen nichts (das Geschoss ist weg), die der Schadensstufen enden mit der nächsten Stufe und mit dem Tod. **Belegt** im Test (`a_smoke_that_loops_ends_with_what_made_it`) und in Aufnahmen des Originals.

**Strahl (88)**, am Programm abgelesen, die Felder an allen 15 Strahlen aus `GlblData` im Test:

- Jede Linie läuft von der Mitte zu einem zufälligen Punkt auf einer Kugel mit der Reichweite als Radius. Negativ: Wert / 4096 mal den Modellradius des Besitzers, 0: dieser, ohne Besitzer 0,5 Zellen. Die Punkte dazwischen irren je Stück um bis zu die Streuung zur Seite, zum fernen Ende hin immer weniger.
- Drift: Wert / 4096 mal ein Sechzehntel der Abweichung je Schritt, bei -4096 zieht sich die Linie also gerade.
- Ist die Zeit bis zum nächsten Einschlag um (0: in jedem Schritt), schlägt jede Linie mit der halben Wahrscheinlichkeit neu ein, wieder in voller Farbe.
- Flags in Feld 54: 2 erst neu, wenn die Linie schwarz ist, 8 am fernen Ende spitz. Flags in Feld 30: `0x100` hängt am Besitzer, `0x1000` endet mit ihm, `0x800` der Folgeeffekt kommt erst nach der letzten Wiederholung.
- Breite: in der Mitte hell, an beiden Rändern schwarz, nie schmaler als 3/4 Bildpunkt bei 640.
- Feld 30 `0x80`: jede Linie beginnt beim Einschlag an einem zufälligen Vertex des Besitzers (`LAX1` 251, `Un` 235 und 236).
- Flag `0x20` in Feld 54: das ferne Ende liegt senkrecht unter dem Anfang auf dem obersten oder dem untersten Boden der Karte, ohne Boden auf Höhe 0 (`Un` 235 und 236).
- Flag 4 in Feld 54: jede zweite Linie geht zum Spieler, wenn er näher ist als zweimal Reichweite plus seine halbe Höhe (`GlblData` 211, `LAX1` 251). Mit Flag `0x40` ohne das Zweimal, keine Definition hat es. Test für diese drei Flags: `beams_start_at_the_owner_and_end_on_the_floor_or_at_the_player`.
- Keine Definition nutzt, die Engine lässt es weg: Flag 1 ohne `0x20` (ein Punkt auf dem Boden innerhalb der Reichweite) und den Schaden in Feld 26, der in allen Strahlen 0 ist.
- Vermutet: die Länge, die beim Spieler zählt (im Programm sein Wert bei `0x6e`), ist die halbe Höhe des Walkers, und die Linie zielt auf seine Mitte. Der Vertex bewegt sich mit dem Ort des Besitzers, nicht mit dessen Drehung oder Animation.

**Schatten** (Aktorflag `0x80000`: Walker, Fahrzeuge, Türme, Palmen), am Programm abgelesen und am Original gemessen: ein Achteck auf dem Boden unter dem Aktor, um die Mitte des `3DBB`-Kastens, 1,25 mal dessen halbe Breiten. Es zieht in der Mitte `0x60` je Farbe ab, am Rand nichts, und verblasst bis acht Zellen Höhe.

Farben sind drei Bytes, 128 ist vermutet neutral. Vermutet ist auch, was die Engine daraus macht: Dauern zu 4096 je Sekunde, Längen zu 512 je Zelle, Farbfolge Rot, Grün, Blau, Zahl und Bahn der Punkte, Größe von Funken.

### Waffen, Schadenstabellen, Wracks

- Waffenblock (Klassen 98 und 99): Byte 26 Effekt beim Treffer, 27 Mündungsfeuer, 28 Toncode des Schusses, 31 Schadensart (Mini-Gun 1, Laser und Flamme 2, Mörser 4, Elektrowaffe und Schild 8). Belegt an `M2C`: der Test nennt für jede Waffe ihren `Cwav`. Die Gegnerwaffen 3, 5 und 7 haben den Code 0, sind also stumm.
- Aktor, Klassenfeld 12 (`u8`): Nummer seiner Schadenstabelle. Mit Aktorflag `0x40000` ist es stattdessen die Nummer eines Effekts, der beim Tod kommt (13 Türme in `M1A1` mit 91). Klasse 91, am Programm abgelesen und an den Dateien geprüft (Test `damage_tables_are_read_as_the_program_does`):
  - Byte 0 Nummer, 1 Effekt beim Umfallen, 4 Effekt von Anfang an: er hängt am Aktor, bis der stirbt oder ein Skript ihn mit Nachricht 101 abnimmt (`M3B`: die Ringe um das Idol 346 und 17 Fackeln, `M3A`: 9 Aktoren), 5 Effekt eines zerrissenen Fußsoldaten.
  - Ab Byte 8 fünf Gruppen zu 4 Effekten: Tod, unter 3/4, unter 1/2, höchstens 1/4 der Trefferpunkte. Gruppe 0 gilt für jeden Schaden, Gruppe n für die Schadensart 2 hoch n (2 Laser und Flamme, 4, 8 Strom, 16).
  - Ist Bit 0 von Byte 2 leer, zeigt Gruppe 0 beim Tod in der Hälfte der Fälle den Effekt aus Byte 1.
- `aRSL`: hinter jedem Modell steht sein Rest, `NULL` keiner. Belegt im Bild an `Cobj` 24, 45, 51 und 56 (Blutlache, Brandfleck, Ruine, ausgebranntes Gerippe). Bei Türmen (8, 33, 36) auch die Paare in den Slots 2/3 und 4/5.

## Missionslogik: `RPNS`, `SHDR`, `Cfun`, `Ctos`

Leser `engine/data/scripts.cpp`, Stapelmaschine `engine/sim/script.cpp`, Auslöser `engine/sim/triggers.cpp`, Tests `tests/test_script.cpp`.

### Wo der Code steht

Belegt an allen 16 Dateien: 3658 Skripte lassen sich ohne unbekanntes Byte auflisten.

- **`RPNS`:** eine Ressource je Datei, reiner Bytecode. Jedes Skript endet mit 0x00, ein Skript, das mit 0x00 beginnt, ist leer.
- **`SHDR` eines Aktors** (Offsets ab Byte 20 des Chunks): bei 16, 20 und 24 je ein `u32` Offset in `RPNS` (Skripte 0, 1 und 2). Bei 28 und 32 die Längen zweier eingebetteter Skripte, ab 36 die Bedingung, direkt danach die Aktion.
- **`Cfun`:** Chunk `tFUN` mit `u32` 1 und Sätzen zu 20 Byte (`i32` Wiederholungen, `i32` Abstand, `i32` Zähler, `u32` Bedingung, `u32` Aktion), Chunk `tEXT` mit `u32` 1 und dem Code, auf den die beiden Offsets zeigen.
- **`Ctos`:** Chunk `tTOS` mit `u32` 1, `u32` Anzahl und je 12 Byte, das erste `u32` der Abstand eines `SWVR` vom ersten. Belegt an allen 15 Missionen: Spruch Nummer n ist der n-te Strom. In `M2C` sind es 57, Nummer 3 ist der erste Spruch der Mission.

### Stapelmaschine

Am Programm abgelesen. Der Stapel beginnt mit einer 1, bei manchen Auslösern liegt darüber die Nummer des anderen Aktors. Ergebnis ist der oberste Wert am Ende. Ein Byte mit gesetztem obersten Bit legt seine unteren 7 Bit ab (`push`). In der Schreibweise unten ist `b` der oberste Wert, `a` der darunter.

| Code | Name | Wirkung |
|---|---|---|
| `00` | end | Ende |
| `01 n` | push negative | legt -n-1 ab |
| `02 n` | push byte | legt n+128 ab |
| `03 h l` | push word | legt 16 Bit ab, hohes Byte zuerst |
| `04 ....` | push long | legt 32 Bit ab, hohes Byte zuerst |
| `05` | push argument | legt das Argument des Auslösers ab |
| `08 n` | jump | springt n Byte ab der Stelle von n |
| `09` | not | |
| `0B` | random | b < 0: Zufall 0 bis -b-1, sonst die feste Zufallszahl b & 31 |
| `0C` | radio | Funkspruch b anstellen |
| `0D` | radio first | Funkspruch b vor die wartenden stellen |
| `0E` | radio if idle | nur wenn nichts läuft oder wartet, legt 1 oder 0 ab |
| `0F` | radio now | wie `0D`, legt 1 ab |
| `10` | variable | Variable b lesen |
| `11` | pointed variable | Zeigervariable b lesen |
| `12` | timer | Timer b lesen (durch 5) |
| `13` | flag | Flag b lesen |
| `14 n` | jump if zero | b = 0: springt wie `08`, sonst weiter |
| `15` bis `18` | increment variable, pointed variable, timer, flag | um 1 (Timer um 5), der Index bleibt liegen |
| `19` bis `1C` | decrement ... | ebenso abwärts |
| `1D`, `1E`, `1F`, `20` | set variable, pointed variable, timer, flag | Ziel b = a (Timer a × 5) |
| `21`, `22` | equal, not equal | |
| `23`, `24` | greater, greater or equal | a > b, a >= b |
| `25`, `26` | less, less or equal | a < b, a <= b |
| `27` bis `2B` | add, subtract, multiply, divide, modulo | a + b, a - b, ... |
| `2C`, `2D` | and, or | logisch |
| `2E` | return unless | a = 0: Ende mit b |
| `2F` | property | Eigenschaft b von Aktor a (0 der eigene). Die Dateien fragen nur Eigenschaft 0, die Trefferpunkte |
| `30` bis `33` | add to variable, pointed variable, timer, flag | Ziel b um a erhöhen (Timer a × 5), der Index bleibt liegen |
| `34` bis `37` | subtract from ... | ebenso abwärts |
| `38` | message | Nachricht a mit Wert b an einen Aktor (der unterste von drei Werten, 0 der eigene) |
| `39`, `3A` | message to group, message to team | an alle mit Feld 9 beziehungsweise Team gleich diesem Wert |
| `3B` | path node | Knoten eines Netzes an oder aus (Netz, an/aus, Knoten) |
| `3C`, `3D` | spawner, spawner group | Nachricht an einen Spawner oder eine Gruppe (Feld 9) |
| `3E` | map mark | Marke auf Karte und Radar |

Die Vergleiche und Rechnungen lesen in Schreibreihenfolge. In den Dateien kommen 05, 09, 29, 2A, 2B, 2E, 31, 32, 35, 36 und 37 nicht vor, die Maschine kennt sie trotzdem. Jedes andere Byte meldet sie mit Nummer und bricht das Skript ab.

**Speicher:** 57 Variablen, 4 Zeigervariablen (im Original Zeiger auf Werte des Spiels), 100 Flags, 32 Timer. Ein neues Spiel setzt `var 0` = 3, `var 4` = 4, `var 6` bis `9` zufällig unter 1000, `var 11`, `12`, `14`, `15` = 16, 32, 16, 32 (die gewählten Spielerwaffen). Alles andere ist 0, die Timer -10. Ein positiver Timer läuft in 1/300 s ab und bleibt bei 0.

**`var 3`, die Zahl der Spieler**, setzt die Engine in jeder Mission auf 1. In jeder Kampagnenmission lädt der zweite Läufer (Klasse 1) nur bei 2. Er kann vor dem ersten in der Liste stehen (`M4A1`: Aktor 288 vor Aktor 1), die Engine stellt ihn beim Laden ans Ende der Liste, damit überall der erste Läufer der spielende ist. Am Original verglichen: nur dieser ist blau. In LAX1 und LAX2 gehen manche Meldungen nur bei 2 auch an ihn. In Mission 3 (M3B) zählen zwei Zonenpaare (Flags 16 und 17), wer durch ist: bei 1 reicht die erste Zone allein, dann verschwinden nach höchstens 5 s die Gegner am Ufer (Gruppen 5, 11, 15, 19, 20, mit Entfernungsskript) und die Zone auf dem Steg nimmt nach höchstens 25 s die Gruppe 91 im Westen und Norden weg (ohne Entfernungsskript). Eine dritte Zone spielt nur bei 1 die Funkmeldung 4. Belegt an den Skripten aller Missionsdateien, die Ufer-Zone im Test.

### Wann ein Skript läuft

Am Programm abgelesen.

| Skript | Läuft | Argument, anderer Aktor |
|---|---|---|
| Bedingung eines `Cact` | beim Laden, 0 lässt den Aktor weg | |
| Aktion eines `Cact` | beim Laden, wenn er bleibt | |
| Bedingung eines `Csac` | vor jedem Erzeugen, 0 verhindert es | |
| Aktion eines `Csac` | nach dem Erzeugen, für den neuen Aktor | |
| Skript 0 | Aktor nimmt Schaden | 1 bei tödlichem Treffer, der Spieler |
| Skript 0 | Auslöserbox wird betreten | 0, wer sie betritt |
| Skript 1 | Aktor ist weg (außer Flag `0x8000000`) | 1 zerstört, 0 von einer Box entfernt |
| Skript 2 | Versorgungsstation bedient, Aktor feuert (beides nicht mit Flag `0x100000`) | 0, der Spieler |
| Skript 2 | Aktor mit Flag `0x100000`, von allein jede Sekunde | 1 bei Trefferpunkten unter 0, keiner |
| Skript 0 | bleibender Kontaktauslöser wird berührt | 0, wer ihn berührt |
| Skript 1 | einmaliger Kontaktauslöser wird berührt | 1, keiner |
| Skript 2 | Nachricht schaltet einen Kontaktauslöser mit Flag `20` ein | 0, keiner |
| `Cfun` | alle "Abstand" Takte: Bedingung, dann Aktion | 0 |

- **Auslöserbox (Klasse 95):** Klassenfelder 0, 2, 4 halbe Größe nach Osten, Süden und oben (Wert / 1024 Zellen), 6 die Bodenebene ihrer Mitte (0 oberste, 1 unterste, sonst n-2), 7 Flags (`01` entfernt, wer nicht der Spieler ist, `02` bleibt und feuert jeden Schritt, `04` der Spieler löst nur in dem Schritt aus, in dem die Aktionstaste nach unten geht, sonst bleibt die Box bestehen, `10` aus bis zur Nachricht 124, `40` Kamerabereich: solange die Box noch da ist, egal ob an, und der Spieler waagrecht darin steht, gelten die Zonenkameras), 8 wen sie meint (-1 den Spieler, sonst die Aktoren dieser Nummer). Berührt ist sie, wenn der Abstand auf allen Achsen kleiner als halbe Größe plus Radius ist. Die Mitte nach Osten und Süden merkt sich das Spiel abgeschnitten auf 1/32 Zelle (im Speicher des laufenden Spiels gesehen).
- **Kontaktauslöser (Klasse 14):** die Klassenfelder beginnen wie bei jedem Aktor mit 16 Byte Flags, Trefferpunkte und Team, dann 16 Radius (Wert / 512 Zellen, auf allen Achsen), 18 die Bodenebene (wie Feld 6 der Box), 20 Flags, 21 woran er sein Gegenüber erkennt (1 Aktorklasse, 2 Aktornummer), 22 der Wert dazu. Flags: `01` entfernt das Gegenüber, `02` bleibt und führt bei jeder Berührung Skript 0 aus (ohne `02` verschwindet er bei der ersten und führt nur Skript 1 aus), `04` nur im Schritt der Aktionstaste, `08` bremst, `10` aus, `20` führt beim Einschalten Skript 2 aus. **Belegt** (`tests/test_script.cpp`): 150 Kontaktauslöser in den Dateien, keiner mit `01` oder `08`. `M1A1` Aktor 68 wartet auf den Spieler und die Aktionstaste.
- **Angehängte Trefferboxen (Klasse 38):** ein Kontaktauslöser, der auf einem Teil eines anderen Aktors mitfährt. Wie Klasse 14, dazu 24 `i16` der Träger, 26 `u8` das Teil + 1 (0 der Ursprung), 28, 30, 32 `i16` die ganze Größe nach oben und entlang der beiden waagrechten Achsen des Trägers (Wert / 512 Zellen). Feld 6 ist der Schaden je Schritt der Berührung. Nur `M3B` hat welche, 9 Stück: 453, 455 bis 462 an den Trägern 330, 331, 329, 39, 41, 43, 42, 44 und 45, darunter die Stampfer im Tunnel. Alle Skripte sind leer, der Schaden ist 10, bei 462 ist er 25. Sie sind aus, bis der Schalter 172 (Aktionstaste) und die Box 193 die Nachricht 122 an ihre Gruppe schicken. **Belegt:** `hit_boxes_of_mission_3_ride_on_actors`, `the_riding_hit_boxes_of_mission_3_hurt`.
- **Von allein laufende Skripte (Flag `0x100000`):** alle 300 Takte, zuerst im ersten Schritt, führt von den lebenden Aktoren mit diesem Flag der nächste am Spieler Skript 2 aus, sofern er näher als 17 Zellen ist (waagrecht, längere Achse plus halbe kürzere). Die neutralen Türme (Klasse 36) sind ausgenommen, bei ihnen läuft Skript 2 bei der Übernahme (`precinct-assault.md`). In `M4A1` sind das unter anderem die Bildschirme (34).
- **`Cfun`:** Abstand = Betrag × 5 Takte, Wiederholungen -1 heißt immer. Bei negativem Abstand kommt der erste Durchlauf nach einer ganzen Runde, sonst nach einem zufälligen Teil.
- **Nachrichten:** stehen im nächsten Abschnitt.

Vermutet oder noch nicht nachgebaut:

- Die erste Zeigervariable ist die Uhr des Spiels, die Engine lässt sie mitlaufen. Die zweite ist der Countdown des Endes (unten). Die vierte ist ein Ton, den ein Skript einmal hören will: das Programm spielt ihre Nummer und setzt sie auf 0 (am Programm abgelesen, `M4A1`, Test `a_box_of_mission_8_asks_for_a_sound_once`). Was die dritte ist, ist offen.
- Vermutet: die Berührung eines Kontaktauslösers ist wie bei der Box gerechnet. Das Original meldet sie beim Zusammenstoß bewegter Körper, ein stehender Körper löst dort womöglich nicht erneut aus.
- Offen: ein Kontaktauslöser kann auch nach Byte, Team oder Teammaske warten (Feld 21 = 3 bis 8), keine Datei nutzt das, die Engine kennt nur 1 und 2.
- Meint eine Box eine Aktornummer, nimmt die Engine jeden lebenden Aktor mit ihr, das Original den nächsten und wählt nur gelegentlich neu.

### Nachrichten

Am Programm abgelesen, nicht am laufenden Original nachgemessen. Belegt an `M2C` (`tests/test_movers.cpp`): die Mission sendet 7, 19, 30, 46, 50, 60, 61, 62, 63, 64, 65, 75, 80, 82, 97, 100 und 124, und jede davon hat unten eine Wirkung oder steht als offen da.

Eine Nachricht (0x38) geht an jeden lebenden Aktor mit der Nummer, bei Spawnern an ihre Ableger, 0x39 an alle mit der Gruppe (Klassenfeld 9), 0x3A an alle mit dem Team, auch an den Spieler. Die Engine stellt am Ende des Schritts zu, das Original im Schritt des Empfängers. Die neue Kameraansicht (97) gilt wie im Original erst im folgenden Schritt. 105, 124 und 126 und die Nachrichten an Spawner wirken sofort.

| Nummer | Empfänger | Wirkung |
|---|---|---|
| 2 | Aktor auf Weg | 1: er hängt dem Walker nach, an jeder Kreuzung der Nachbar, der am weitesten zu ihm zeigt, bis eine 7 ihm wieder einen Knoten gibt. Das Programm kennt auch 2 bis 6 (Klasse, Nummer, Gruppe, Team, Teammaske v), die Dateien senden nur 1. `M4A1`: Aktor 66 schickt bei seinem Tod 250 los (Test `a_vehicle_of_mission_8_comes_after_the_walker`). **Vermutet:** Sichtweite und zufälliges Übersehen des Programms sind nicht nachgebaut |
| 7 | Aktor auf Weg | fährt zum Knoten v seines Netzes: an jeder Kreuzung der Nachbar, der am weitesten dorthin zeigt |
| 19 | Aktor auf Weg | 0 anhalten, sonst losfahren. Mit Bit `0x40` im Wegfeld 32 wartet er von Anfang an |
| 22 | Aktor auf Weg | Tempo: (v × 10496 / 300) / 16 Einheiten je Takt |
| 30 | Aktor mit Waffen | 0 Waffen aus, sonst an (Waffenflag `0x100`) |
| 31 bis 35 | Aktor mit Waffen | wen die Waffen suchen: Klasse, Aktornummer, Gruppe (Feld 9), Team oder Teammaske v, wie die Zielart im Waffenblock |
| 38 | Aktor mit Waffen | seine Waffen werden zur Waffe v. `M3B`: der Boss bekommt unter 1100 Trefferpunkten die 13 |
| 45 | Türme (6, 8, 30) | 0 hält die Drehung an, sonst läuft sie. `M3B`: das Wasserrad 55 |
| 46 | Aktor der Klasse 30 | Körper wird zum Modell aus Slot 0, 2, 3 oder 4 (v 0 bis 3): Schadensstufen, keine Anbauteile. `M2C`: Schildblätter 155, `Cobj` 112 bis 115 |
| 50 | alle mit Modell | spielt Animationsspur v ihres Modells. `M2C`: Kuppel 115 (0 zu, 1 öffnet, 2 offen) |
| 51, 52 | alle mit Modell | 51 lässt die Animation ab Bild v weiterlaufen, 52 hält sie auf Bild v an |
| 56 | alle mit Körper | Trefferpunkte v × 100, auch die der einzelnen Türme. `M3A` stellt damit die Panzer nach dem Schwierigkeitsgrad ein |
| 57 | alle | Toncode v des Aktors. Es wird sein Dauerton, 0 schaltet ihn ab |
| 58 | alle | Kontaktschaden v |
| 59 | alle | 0 nicht mehr zu berühren (Aktorflag 4), sonst wieder |
| 60 | alle | Flags `0x1000000` und `0x80` weg, dann Schaden v; 0 und 1 zerstören. Skript 1 läuft mit 1. An den Spieler geschickt ist es dessen Tod: `OV` tut das über sein Team an Wasserkanten und Zäunen |
| 61 | alle | Aktor weg ohne Wrack, Skript 1 mit 0, bei v = 1 ohne Skript |
| 62 | alle | Radarbyte v |
| 63, 64 | alle mit Körper | 0 löscht, sonst setzt die Flags für unverwundbar (`0x1000080`) und kein Ziel (`0x20000`) |
| 65 | alle mit Körper | Trefferpunkte v |
| 68 | alle mit Modell | verschiebt die Textur des Modells um v nach unten (V). Precinct Assault: die Lampen der Außenposten in der Farbe ihrer Seite |
| 69 | alle | 0 unsichtbar (Aktorflag `0x20`), sonst wieder zu sehen |
| 70 | Ableger eines Spawners | keine. An den Spawner selbst geht sie mit 0x3C und 0x3D |
| 75 | Kartenmarken (35) | Marke v / 8 bekommt die drei Flags v % 8 |
| 76 | Kartenmarken (35) | Marke v / 32 bekommt die Farbe v % 32 (die oberen 3 Bits des Farbbytes bleiben) |
| 80 | bewegter Gegenstand (25) | 1 zur zweiten Lage, 0 zurück |
| 82 | Aufzug (10) | 0 sofort los, 1 bis 10 zum Halt v - 1 (nur wenn er wartet und woanders steht), ab 11 Sprung zum Halt v - 11 |
| 83 | Aufzug (10) | 0 hält ihn an, sonst fährt er wieder (Flag 2). `M3B`: der Lift 250 |
| 85 | Schütze (27) | 0 abtauchen, sonst auftauchen. `M3B`, `M4A1` |
| 86 | Schütze (27) | Tempo der Spuren unten und oben in Sechzehnteln, 0 normal. `M3B` |
| 97 | Spieler | wählt die Kameraansicht v (0 standard bis 6 zone north, `steuerung.md`). `M2C`: 5, die Zonenkamera |
| 100, 101 | alle | hängt die Effektdefinition v an den Aktor, 101 nimmt sie ab. `M2C`: 23 und 26 an der Untertasse, `M3B`: 232, die Ringe um das Idol |
| 103 | | im Programm ohne Wirkung auf Klasse 11, nur an die schickt `M3B` sie |
| 105 | | keine |
| 110 | Kraftfeld (31) | 0 aus, sonst an. `M3A`: der Magnet 284 |
| 120, 121 | Kontaktauslöser | ändert den Wert (Feld 22) oder die Art (Feld 21), an der er sein Gegenüber erkennt |
| 122 | Kontaktauslöser | 0 aus, sonst an (mit Flag `20` läuft dabei Skript 2) |
| 124 | Box | 1 an, 0 aus, sonst weg |
| 126 | `Cfun` | Wiederholungen des Satzes a |

Die Skriptoperation 0x3B (Netz, 1 oder 0, Knoten) sperrt oder öffnet einen Knoten. Das Netz ist seine Stelle in der Datei, ab 0 gezählt, nicht die Nummer der Ressource (am Programm abgelesen; belegt an `M3A` und `M2C`: nur so gibt es jeden genannten Knoten). Wer nirgends weiter kann, hält an und braucht 19.

Spawner der Klassen 10 (Aufzug) und 32 (Station) warten mit ihrem einen Exemplar, bis Nachricht 70 kommt. **Belegt** an `OV`: der Lift 467 und die Station 94.

**Kulissen (Klasse 96)** sind im Original keine Aktoren und haben die eigene Skriptoperation 0x3E (Nummer, Nachricht, Wert), am Programm abgelesen. Sie gilt nur für die erste Kulisse mit der Nummer: 25 Lebensdauer (0 sofort weg, über 0 nach Wert x 300 Takten, unter 0 nie), 26 Tempo der Animation, 27 verstecken (0) oder zeigen. Die Engine kennt 27 und die 25 mit 0, mehr sendet `OV` nicht. Klassenfeld 9 sind Flags: 1 und 2 Zeichenart, 4 hin und zurück, 8 still, `0x10` von Anfang an versteckt (**belegt** an `OV` 534 bis 543), `0x20` flackert zufällig, `0x40` behält die Neigung.

`OV` schickt die Nachricht 70 auch an acht Nummern, die in der Karte kein Spawner sind (Kulissen 189, 277, 364, 365, 465 und 466, Aufkleber 473, Gegenstand 442). Die Ausgabe sagt dazu `no such spawner`. Sie haben auch im Original keinen Empfänger.

Offen, die Engine schreibt jede einmal in die Ausgabe (`unhandled ...`):

| Nummer | In `M2C` | Grund |
|---|---|---|
| 80 | Gegenstand (11) 115 | im Programm liest nur Klasse 25 die 80: ohne Wirkung auch im Original |
| 19 | Szenerie 255 | ohne Weg: ohne Wirkung auch im Original |
| 30 | Turm 358 | die Waffe des Sockels zielt nicht auf den Spieler, die Engine legt sie deshalb nicht an |

Ebenfalls offen: `M1A1` schickt die 91 an den Wärter, einen Läufer (Klasse 26). Am Programm abgelesen: der Wert 0 ändert Flags des Läufers und startet seine Animation neu, andere Werte löschen ein Flag. Die Engine hat diese Animation nicht und schreibt `unhandled ...` (`every_message_of_mission_5_has_an_effect_or_is_listed_as_open`).

Hat eine Nachricht keinen lebenden Empfänger mehr, steht `nobody there` in der Ausgabe.
`M3A` sendet nur Nachrichten mit einer Wirkung (`every_message_of_mission_2_has_an_effect`), und im Lauf des Autopiloten bleibt keine Zeile `unknown ...` oder `unhandled ...` (`the_autopilot_wins_mission_2`). Für `M3B` gilt dasselbe (`every_message_of_mission_3_has_an_effect`, `the_autopilot_wins_mission_3`) und für `OV` (`every_message_of_mission_4_has_an_effect`, `the_autopilot_wins_mission_4`). Dort geht die 19 auch an Gegenstände (11), Böden (12) und Boxen (95), die keinen Weg haben: ohne Wirkung.

### Ende des Einsatzes

Am Programm abgelesen. Die zweite Zeigervariable ist der Countdown des Endes in 1/300 s. Läuft er auf 0, ist der Einsatz vorbei: gewonnen, wenn `var 16` gleich `var 17` ist. `var 23` = 1 heißt Precinct Assault: dort geht das Programm in einen anderen Zustand (den Endbildschirm der zwei Seiten), am Vergleich ändert das nichts. **Belegt** an `M2C` (`tests/test_movers.cpp`): Aktion des Spieler-Aktors setzt `var 17` = 1, die Kanone 358 bei ihrem Tod `var 16` = 1 und den Countdown auf 1800 (6 s). Nach dem Sieg spielt die Engine den Abschlussfilm der Karte und geht ins Menü, verloren beginnt der Einsatz von vorn.

### Aufzüge und bewegte Gegenstände

Code in `engine/sim/movers.cpp`. Offsets im Klassenteil wie bei den Waffen, am Programm abgelesen.

| Klasse | Offset | Inhalt |
|---|---|---|
| 10 | 16, 17 | `u8` Zahl der Halte, Starthalt + 1 |
| 10 | 18, 24 | drei `i16` Höhen über Grund (1/512 Zelle), drei `i16` Wartezeiten (Takte = Wert × 256 / 218) |
| 10 | 30, 32 | `i16` Tempo auf und ab (Positionen je Takt = Wert × 16 / 300) |
| 10 | 36 | `u8` Flags: 1 wartet auf die Aktionstaste des Spielers darauf, 4 fährt nur auf Nachricht 82, 2 steht still |
| 25 | 16, 17 | `u8` Art (0 schwenkt um die Senkrechte, 1, 2 schiebt entlang der eigenen Achsen, 3 senkrecht, 4 und 5 kippen), Flags: 1 beginnt in der zweiten Lage, 2 kehrt an den Enden um, 4 ist ein Boden, 8 fährt gleich los |
| 25 | 18, 20, 22 | Boden, `i16` Höhe darüber, `i16` Drehung |
| 25 | 24, 28 | `i32` Weg (8192 je Zelle), `i32` Tempo (Positionen je Takt = Wert / 300). Bei Art 0, 4 und 5 ein Winkel: Weg / 65536 von 4096 je Umdrehung, Tempo ebenso |
| 31 | 36, 38 | `i16` Radius (1/512 Zelle), `i16` Stärke (Positionen je Takt = Wert × 256 / 300 / 16), positiv zieht zur Mitte, negativ schiebt weg |
| 31 | 40, 42 | `i16` Dauer an und aus (Takte = Wert × 300 / 256), 0 dauernd |
| 31 | 44, 45 | `u8` Abfall mit dem Abstand (0 keiner, 1 schwächer zum Rand, 2 dasselbe im Quadrat, 3 schwächer zur Mitte, 4 im Quadrat), `u8` Form (1 rund, 2 nur nach Norden und Süden, 3 nur nach Osten und Westen) |
| 31 | 46 | `u8` Flags: 1 an, 2 wirkt auch senkrecht, 4 nur auf den Hover |

Die Arten 4 und 5 kippen um die erste und die dritte eigene Achse des Modells, ihr Quader legt sich mit. **Belegt** an der Wand 26 von `M3B` (`a_wall_of_mission_3_tips_over`).

**Wasserrad** (`M3B`, Aktor 55): ein Turm der Klasse 30 ohne eingeschaltete Waffen, der sich stetig dreht, 2 von 4096 je Takt. Das Skript zum Start hält ihn an, Nachricht 45 lässt ihn laufen (`the_water_wheel_of_mission_3_turns`). Damit man zwischen seinen Schaufeln stehen kann, zählen die Quader der einzelnen Teile: `3DBB` hat je Bild erst den des ganzen Modells, dann die der Teile, wenn es welche hat.

Mit Flag 4 (am Programm abgelesen, die Zugbrücken von OV) trägt ein Gegenstand der Klasse 25 den Spieler, sein Boden geht mit jeder Bewegung mit. Vermutet: Flächen steiler als etwa 45 Grad tragen dabei nicht.

Ein Gegenstand der Klasse 25 mit Aktorflag `0x40` steht dem Spieler im Weg und nimmt seinen Quader mit.

Belegt an `M2C`: Tor 68 schiebt sich um 0,8 Zellen auf, Aufzug 61 kommt aus 2 Zellen herunter, Aufzug 658 trägt den Spieler 1 Zelle hoch. Belegt an `M3A`: die Torhälften 22 und 23 schwenken auf, wenn der Generator 91 fällt, und der Magnet 284 zieht erst nach Nachricht 110 zur Mitte. Code der Kraftfelder: `engine/sim/force_field.cpp`.

Wann ein Aufzug losfährt (am Programm abgelesen, die Fälle in `tests/test_movers.cpp`):

- **Flag 1:** wenn der Spieler darauf steht und die Aktionstaste in diesem Schritt nach unten geht. Stehen allein oder die gehaltene Taste reicht nicht, und nach der Fahrt bleibt er stehen, bis wieder jemand drückt. So sind alle Aufzüge in `M2C`.
- **Ohne Flag 1 und 4:** von selbst nach der Wartezeit des Halts. Ist sie 0, wartet er dort wie mit Flag 1 (so in `JOKE`, `Slim` und `ConFt`, jeweils am ersten Halt).
- **Flag 4:** nie durch den Spieler, nur durch die Nachricht 82.
- Die Nachricht 82 braucht weder den Spieler noch die Taste.

Vermutet oder noch nicht nachgebaut:

- Auf einem Aufzug steht, wer höchstens 0,6 Zellen über seinem Boden ist, auch schwebend.

## Offen

Die meisten übrigen Felder der Aktorklassen, die offenen Felder im `SHDR`, die mit "offen" markierten Bytes in `Cpyr` und `Cshd`, `LkUp` und die Kopffelder von `CCB `, Spielstand, Netzprotokoll, Menüdefinition.

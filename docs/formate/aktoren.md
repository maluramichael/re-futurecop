# Aktoren

Teil von [formate.md](../formate.md).

## Aktoren `Cact` und `Csac`

Belegt an allen 7506 Aktoren (`tests/test_model.cpp`, Leser `engine/data/actors.cpp`):

- Chunk `tACT`: `u32` Nummer (gleich der Ressourcennummer), `u8` Klasse und 3 Nullbytes, `i32` Süden, `i32` Höhe (immer 0), `i32` Osten, danach die Felder der Klasse. Position 16.16, **eine Einheit sind 8 Zellen**, ohne Versatz. Aktoren mit Weg stehen damit auf einem Knoten ihres Netzes (alle bis auf einen).
- Chunk `aRSL`: `u32` Nummer, dann je Steckplatz 4 Byte Typ (rückwärts, `NULL` = leer) und `u32` Nummer. Alle genannten `Cobj` gibt es in ihrer Datei.
- `Csac` hat zusätzlich `tSAC`: `u32` Nummer, `i16` Abstand (Takte = Betrag × 5, negativ: der erste wartet den ganzen Abstand, sonst einen zufälligen Teil, [gegner.md](../kampf/gegner.md)), `u16` gleichzeitig höchstens, bei +8 `u16` Flags (Bit 0 wartet auf ein Skript), `u16` insgesamt höchstens (Zählweise am Programm abgelesen).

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
- Walker: Beine (Steckplatz 0), Cockpit (2) auf deren Anbaupunkt, Geschützgondel (3) an den Knochen 2 und 4 des Cockpits, Lichtleiste (4) am dritten Anbaupunkt.
- Pilot (Steckplatz 5), am Programm abgelesen und am laufenden Original gesehen: `DrawTurret` (`0x447ba0`) zeichnet Cockpit, Gondeln und Lichtleiste, ihn nie. Zu sehen ist er nur, wenn der Walker stirbt (`KillWalker` `0x447610`): dann fliegt er heraus ([gegner.md](../kampf/gegner.md#berührung-und-tod)).
- Spawner mit Flag-Bit 0 erzeugen erst, wenn ein Skript sie einschaltet.

# Effekte, Töne und Wracks

Teil von [formate.md](../formate.md).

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

Gemeinsame Felder, Offsets im Klassenteil von `tACT` (ab Byte 20): 0 `u8` Nummer, 1 `u8` Folgeeffekt, 2 `u8` Toncode, 4 `i16` Winkel um die Senkrechte (4096 je Umdrehung, 0 nach +Z, 1024 nach +X), 6 `i16` Neigung (0 waagrecht, 1024 nach oben, 4096 je Umdrehung), 8 `i16` Abstand (512 je Zelle), 16 `i32` Verzögerung des Folgeeffekts (65536 je Sekunde), 20 `i8` Wiederholungen (0 endlos, negativ keine), 22 `i16` deren Abstand, 30 `u16` Flags (`0x800`: der Folgeeffekt kommt erst nach der letzten Wiederholung, nach endlosen also nie; `0x1000`: die Wiederholungen enden mit dem Besitzer). Am Programm abgelesen (`ComputeEffectPlacement`, `FCopLAPD.exe` 0x42c850): bei Abstand ungleich 0 baut `BuildRotationMatrix` aus beiden Winkeln die Richtung des Versatzes; ein Winkel unter 0 wird bei jedem Placement durch `Random() % -Winkel` ersetzt.

**Wiederholungen** (Felder 20 und 22), am Programm abgelesen (`StepEffectInstance`): jede ist derselbe Effekt noch einmal, mit Ton, ohne Folgeeffekt und ohne eigene Wiederholungen. Nur der Punktschauer (94) wirft in derselben Instanz neu, ohne Ton. Endlose hören mit dem auf, woran sie entstanden. An einem festen Ort zeigt die Engine sie einmal. Test: `an_effect_made_at_a_place_repeats_by_its_definition`.

**Angehängte Effekte** (Schadenstabelle Byte 4, Nachricht 100): einmal erzeugt, bleiben sie, bis der Aktor weg ist oder Nachricht 101 kommt. **Belegt** an den Daten (`an_effect_that_hangs_on_an_actor_repeats_until_it_is_taken_down`, `the_idol_of_mission_3_stands_in_rings_of_light`, `effects_from_the_start_show_on_the_actors_whose_table_names_one`). Sie bleiben, während der Aktor umfällt. Effekt 234 von `M3A` (Klasse 89, Dauer 0) sprüht nicht: er ist eine dauernde blaue Scheibe um jeden der vier Generatoren, mit dem laufenden Original verglichen (`the_generators_of_mission_2_stand_in_blue_discs`).

**Größen vom Besitzer:** ein Wert 0 steht für den Radius seines Modells (3DBB, erstes Bild), ein negativer für Wert / 4096 mal diesen. Das Original hält ihn beim Aktor bei `+0x68` (8192 je Zelle), an drei Aktoren im laufenden Programm abgelesen (`effect_sizes_count_from_the_radius_of_the_model`). Ohne Modell 0,5 Zellen.

**Versatz** (Felder 4 bis 8): der Effekt steht um den Abstand in Richtung beider Winkel neben seinem Ort. Zufallswinkel werden bei jedem Placement aus dem Effekt-RNG gezogen. Definitionen mit seitlichem oder zufälligem Versatz in den Spieldaten: Bank 0: 33 `(2048, 0, 0.115234)`, 211 `(1024, 500, 0.794922)`, 240 `(600, 3800, 0.361328)`; Bank 1: 16 `(2028, 0, 0.398438)`, 192 `(2048, 400, 0.798828)`. Werte in Klammern sind Winkel 4, Winkel 6 und Abstand in Zellen.

| Klasse | Effekt | Felder |
|---|---|---|
| 87 | Leuchten in drei Farbstufen: am Geschoss ein Schweif, an einem Trümmerstück eine Flamme | 12 `i32` wie lange es auf einem Trümmerstück brennt (1/65536 s), 32 `i16` Größe, 34 `i16` Zuwachs, 36, 39, 42 Farben, 46, 48, 50 `i16` Dauern (1/4800 s), 52 `i16` Abstand der Schweifpunkte, 58 `i16` Tempo (Wert × 300 / 131072 Zellen je s), 62 `i16` Beschleunigung nach oben (Wert × 90000 / 2^25 Zellen je s²), 66 `u16` Flags (2: auf jedem Punkt ein Flammenbild, Bild 10 aus `Cpyr`; 4: das Band ist ohne Textur) |
| 88 | Strahl: zackige Linien von einer Mitte zu zufälligen Punkten darum | 12 `i32` Dauer (65536 je Sekunde, 0: so lange wie der Besitzer), 20 `i8` Wiederholungen (negativ: keine), 22 `i16` deren Abstand, 30 `u16` Flags, 32 `i16` Reichweite, 34 `i16` Stücke je Linie, 36 `i16` Linien, 39 Farbe, 42 `i16` Verblassen (4800 je Sekunde), 44 `i16` Streuung je Stück (65536 je Zelle), 46 `i16` Drift, 48 `i16` Takte bis zum nächsten Einschlag, 52 `i16` halbe Breite, 54 `u16` Flags. Siehe unten |
| 89 | Lichtscheibe (`docs/kampf.md`) | 32 `i16` Radius in 1/512 Zelle (0 und negativ: vom Besitzer), 34 Ecken, 36 `i16` Wachstum, 38, 40 `i16` Dauern der Farbwechsel, 42, 45 Mitte, 48, 51 Rand |
| 90 | Trümmer: die Flächen des zerbrochenen Modells (`kampf.md`, "Debris") | 12 `i32` Dauer (1/65536 s, 0 bis zum Boden), 32 `u8` Effekt am Landepunkt, 33 `u8` Effekt, den Stücke mitziehen, 34 `i8` wie viele von ihnen (-1 alle), 36, 38 `i16` Tempo (von 38 bis 38 + (38 - 36)), 40, 42 `i16` Aufschlag von bis, 44, 46 `i16` dessen Richtung (ringsum, über der Waagrechten, 4096 je Umdrehung), 48, 50 `i16` Drall von bis, 52 `i8` Schwerkraft in Prozent, 53 `i8` Anzahl Flächen (0 alle, höchstens 50), 54 `u8` Flags (4: kein Tempo nach oben oder unten, 8: das Modell fliegt am Stück, 16: ein Modell mit Skelett Glied für Glied) |
| 91 | Schadenstabelle, siehe unten | |
| 87 als Flamme einer Waffe | wächst im Flug | 32 `i16` Radius am Anfang, 34 `i16` Zuwachs über die ganze Dauer, 46 bis 50 drei Dauern, 52 `i16` Abstand zur nächsten, 58 `i16` Tempo |
| 92 | wachsender Ring | 20 `i8` Wiederholungen, 22 `i16` deren Abstand, 26 `i16` Schaden (eine Waffe setzt ihren ein), 32 `i16` Tempo (Wert × 300 / 256 je Sekunde), 36 `i16` Endradius, 38 `i16` Breite, 46 Farbe, 49 zweite Farbe, 52 `i16` Dauer des Verblassens, 40 und 42 `i16` Winkel um die Senkrechte und Kippung (4096 je Umdrehung, 1024 liegt flach), 56 `i16` Anfangsradius (negativ: Wert / 4096 mal den Modellradius des Besitzers), 58 und 60 `i16` Zuwachs der beiden Winkel je Takt in 1/256, 62 `u16` Flags (`0x40` Kugel statt Ring, `0x80` nur ihre obere Hälfte) |
| 93 | ein Bild aus `Cpyr`, zum Auge gedreht, ohne Flag 4 waagrecht in der Welt | 12 `i32` Dauer (1/65536 s), 32 `u8` Bild, 34 `i16` halbe Breite in 1/512 Zelle, mindestens 40 (negativ: Wert / 4096 mal den Modellradius des Besitzers, 0: dieser), 38 `i16` Steilheit des Flugs (vermutet, 4096 je Umdrehung), 40 `i16` Tempo (Wert × 300 / 131072 Zellen je s), 42 `i16` Beschleunigung nach oben (wie bei 87), 45 Farbe, 49 Endfarbe, 52 `i16` Farbwechsel (4800 je Sekunde), 54 `i16` Wachstum, 58 `i16` Winkel am Anfang (negativ: zufällig bis dahin), 62 `i16` Drehung, 66 `u16` Flags (`0x20` ohne `0x10`: zieht Farbe ab, dunkler Rauch) |
| 94 | Schauer aus Punkten, siehe unten | 12 `i32` Dauer (1/65536 s, 0: bis zum Boden), 32 `i16` Anzahl, 36, 38 `i16` kleinstes und größtes Tempo (1/512 Zelle je s), 40 `i16` gravity (value × 0.08 cells per s²; with bit 1 of byte 71 a pull instead: value / 100 of the way to the middle, per s²), 42, 44, 46 Richtung und Betrag des Drifts, 48, 50 `i16` Zug zum Drift und Masse (Verhältnis je s), 52, 54 `i16` axis: turned about the vertical and tipped (1024 straight up, below 0 random up to that), 56, 58 `i16` angle off that axis from, to (4096 a turn: 0 straight up, 1024 level), 60 `i8` Punktgröße in Bildpunkten bei 640x480 (negativ: 1 bis so viel), 61 Farbe, 64 Endfarbe, 68 `i16` Dauer des Farbverlaufs (1/4096 s), 70 `u8` Farbart (1: die Farbe läuft als Summe aus, Blau zuerst; 2: hin und her), 71 `u8` how it mixes and moves (1: drawn to the middle, 0x10, 0x20: adds its colour), 72 `i16` Radius des Starts (negativ: bis so viel), 74, 75 `u8` Streuung von Tempo und Ort in Bit |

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

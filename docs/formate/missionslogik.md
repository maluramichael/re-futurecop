# Missionslogik

Teil von [formate.md](../formate.md).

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

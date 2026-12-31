# X1-Alpha: Bewegung, Kamera, Steuerung

Code in `engine/sim` (Simulation) und `engine/platform/controls.cpp` (Tasten). Die Zahlen sind am Programmcode von `FCopLAPD.exe` abgelesen, nicht geschätzt. Bewegung und Kamera sind außerdem am laufenden Original nachgemessen (Einsatz `M2C`, feste Eingaben, Ort und Blick je Schritt), der Stand je Zahl steht unter "Abgleich mit dem Original". `tests/test_sim.cpp` prüft, dass die Engine sich danach verhält.

## Takt und Einheiten

- Ein Schritt sind 8 Takte zu 1/300 s, also 37,5 Schritte je Sekunde. Die Engine rechnet immer in ganzen Schritten, gleich wie schnell gezeichnet wird.
- Tempo zählt wie im Original: 2097152 ist eine Zelle je Schritt. Ein voller Kreis hat 4096 Einheiten, 0 zeigt nach Osten.

## Walker

| Vorgang | Wert |
|---|---|
| Laufen | 4,7 Zellen/s |
| Langsam gehen (mit Aktion) | 2,0 Zellen/s |
| Drehen im Stand | 105 Grad/s, im vollen Lauf 79 Grad/s |
| Seitlich ausweichen | kurz mit Aktion, lang ohne |
| Stufen | bis 0,46 Zellen ohne Sprung |
| Sprung aus dem Stand | 8 Schritte Anlauf, dann Satz nach vorn, 0,88 Zellen hoch |
| Sprung vor etwas Höherem | 15 Schritte Anlauf, 1,37 Zellen hoch, dann nach vorn |
| Sprung aus dem Lauf | ab dem Schritt nach dem Drücken, 0,93 Zellen hoch |
| Ducken | Aktion und Sprung halten |
| Langsam gehen an der Kante | fällt nicht hinunter |

- In der Luft gibt es kein Lenken.
- Harte Landung ab etwa 0,7 Zellen Fallhöhe: kurzer Stillstand (nur der Walker; im Hover schreibt das Original den Zustand in `MoveHover`, 0x442644, jeden Schritt neu, er kann also gleich wieder umbauen; Test `a_hover_that_lands_hard_can_still_transform`). Ab etwa 2,2 Zellen kostet sie Gesundheit, beim größten Falltempo 80 Prozent (Schwierigkeit "normal").

## Hover und Umbau

- Der Umbau dauert 52 Schritte (1,4 s), solange zählt keine Eingabe außer der Kamera.
- Ein Einsatz beginnt als Hover, wenn die Blickrichtung des Spieler-Aktors negativ ist (am Programm abgelesen). Belegt an `M3A` (`mission_2_begins_as_a_hover_with_the_picked_weapons`).
- Der Hover schwebt eine halbe Zelle über dem Boden, fährt bis 9,4 Zellen/s, dreht träge an (bis 158 Grad/s) und gleitet nach. Nach etwa 6 s ohne Richtung bremst er stärker. Die Sprungtaste bremst.
- Am Hang zeigt der Antrieb entlang des Bodens, die Geschwindigkeit hat dann einen Anteil nach oben: hinter einer Kuppe fliegt der Hover ein Stück.
- Die Umbautasten wirken, solange sie gehalten werden: wer sie nicht loslässt, baut gleich wieder zurück.
- Fällt der Walker ins Wasser, wird er zum Hover, auf der Stufe schwer ertrinkt er (`kampf.md`, Schwierigkeit). Über Wasser geht kein Rückbau.

## Boden und Kollision

- Jede Fläche des Geländes wählt mit zwei Bits eine von vier Bodenarten ihres Stücks (`formate.md`). An `M2C` kommen vor: 1 Wasser, 4 rutschig. Die Zuordnung 2 tödlich, 3 bis 5 rutschig stammt aus dem Programmcode.
- Wandflächen halten auf, wo sie die Höhe der Ecken des Körpers kreuzen, auch nicht gezeichnete.
- Der Körper ist ein Kasten aus vier Ecken in Blickrichtung. Walker: seitlich 0,26, vorn 0,35, hinten 0,29 Zellen, geprüft 0,34 Zellen über den Füßen. Hover: seitlich 0,32, vorn 0,67, hinten 0,65 Zellen, geprüft 0,04 Zellen über ihm. Beim Umbau wächst der Kasten mit.
- Nach jedem Schritt werden der Weg jeder Ecke und die vier Seiten gegen die Wände geprüft. Die Position wird nicht korrigiert: die Ecke steckt einen Schritt in der Wand, im nächsten Schritt kommt der Rückstoß.
- Rückstoß: das Tempo entlang der Stoßrichtung fällt weg, vom Rest bleiben 7/8, dazu kommen je Achse 0x24000 von der Wand weg (1 Zelle/Schritt = 0x200000). Beim Hover, auf rutschigem Boden und in der Luft jeweils die Hälfte.
- Wer eine Wand berührt, dreht sich im nächsten Schritt um bis zu 8 von 4096 auf die Richtung der Wand zu. Die Reibung des Hovers ist in diesem Schritt 0x6000 statt 0xCCC (von 0x10000).
- Die Position rechnet wie das Original auf 1/8192 Zelle genau, abgerundet auf dessen Achsen (Osten, Süden).

## Kontakt mit Aktoren

Belegt im Original-Programm und mit Aufzeichnungen in `M2C` (Walker und Hover gegen Generator 57, Turm 217 und ein geparktes Fahrzeug), Tests in `tests/test_sim.cpp`, die Aufzeichnungen auf unter 0,1 Zellen.

- Nur Aktoren mit dem Flag `0x40` halten auf, gleich welcher Klasse. Ohne das Flag läuft man hindurch und nimmt nur den Kontaktschaden: die meisten Türme und die geparkten Fahrzeuge in `M2C`.
- Geprüft wird zuerst grob: der Abstand am Boden gegen die Summe der Bodenradien, die Höhe gegen die Summe der halben Höhen. Dann Kasten gegen Kasten, jeder im Raum des anderen. Die Kästen des Aktors stehen in seinem Modell (`3DBB`), bei mehreren zählen die Teilkästen, nicht der erste.
- Jeder getroffene Kasten stößt entlang der Achsen des Aktors mit 0x24000 je Achse (Flag `0x400`: 0x40000) von seiner Mitte weg. Auf Höhe des Kastens nur seitlich: die Achse, auf der die Körpermitte außerhalb liegt, liegt sie innerhalb beider, beide zur Hälfte. Darüber oder darunter zählen beide voll. Nur die waagrechten Anteile wirken.
- Solange ein Aktor berührt wird, stoßen Wände doppelt so stark. Die Summe aus Wand und Aktoren wird in der Luft halbiert und noch einmal für den Hover oder auf rutschigem Boden.
- Ohne Wandberührung dreht sich der Körper im nächsten Schritt um bis zu 8 von 4096 Richtung 0 (Osten).
- Vortest und Stoß rechnen von der Mitte des Beinkastens im aktuellen Bild (beim Hover tiefer und 0,33 Zellen nach hinten), und zwar von der Stelle vor der Bewegung des Schritts. Der Kastentest nimmt die neue Stelle.
- Je Aktor zählt ein Körper, sein erstes Objekt: beim Turm 217 der Sockel, nicht das Geschütz.
- Höhen gelten auf 1/512 Zellen: die Gegenstände 34 und 37 in `M2C` enden genau unter dem Hover und berühren ihn nicht.
- Die Prüfung nimmt die Kästen des ersten Animationsbildes (Vereinfachung der Engine).

## Schritt zu Ende laufen

- Ändert der Walker seine Bewegung (vorwärts, rückwärts, ausweichen, gehen), läuft die alte weiter, bis die Beinanimation an einer Stelle ist, an der er stehen kann. Das gilt auch beim Losfahren aus dem Drehen auf der Stelle. Ein Lauf braucht dafür bis etwa 30 Schritte.
- Die Animationsspuren dafür stehen in den Spieldaten: jede Spur nennt neben der folgenden auch die, die beim Anhalten folgt (`formate.md`).
- Sofort gilt die neue Eingabe, wenn alles losgelassen wird (auch Drehen) oder der Walker eine Wand oder einen Aktor berührt.
- Begehbare Aufbauten und Lifte zählen mit ihren Oberseiten als Boden.
- Jede Karte hat rundum einen Streifen, den man sieht, aber nicht betreten kann (Breite in Kacheln zu 16 Zellen im Kopf von `Cptc`, an allen Einsätzen 4 oder 5). Davor bleibt eine Viertelzelle Abstand.

## Kamera

Bildöffnung senkrecht 26,4 Grad, in jeder Ansicht gleich: das Programm projiziert mit einer Brennweite von 1024 Pixeln auf 480 Zeilen. Am Start und an einer Versorgungsstation von Einsatz 1 zeigt die Engine damit denselben Ausschnitt wie das Original.

Die Kameratasten gehen der Reihe nach durch die Ansichten. Die beiden Zonenkameras gibt es nur, solange der Walker in einem Kamerabereich steht, sonst folgt auf sky wieder standard:

| Ansicht | Lage |
|---|---|
| standard | hinter dem Walker, 29 Grad nach unten, 6,75 Zellen hoch |
| near | wie standard, näher heran |
| north | feste Blickrichtung nach Norden |
| north near | wie north, näher heran |
| sky | 38 Grad, 11,6 Zellen hoch |
| zone | 22 Grad, 2,7 Zellen hoch, 3,8 Zellen hinter dem Walker |
| zone north | wie zone, feste Blickrichtung nach Norden |

- Gier und Nick nähern sich dem Ziel viermal je Schritt um 1/32 des Rests, höchstens 32 bzw. 16 Einheiten je Schritt. Der Punkt, auf den die Kamera schaut, wandert mit fester Geschwindigkeit.
- Die Höhe folgt wie eine ungedämpfte Feder, die mit der dritten Potenz des Abstands zieht. Unter 1/32 Zelle je Schritt bewegt sie sich nicht, kleine Höhenunterschiede bleiben stehen.
- Beim Hover liegt der Blickpunkt 0,66 Zellen tiefer, die Kamera steht dadurch weiter hinten.

Verdeckt das Gelände den Walker, steigt die Kamera nach einer halben Sekunde auf 47 oder 82 Grad und kommt zurück, sobald die Sicht frei ist. Die Sicht wird von der Mitte des Modells (0,37 Zellen über den Füßen) zum Auge geprüft, gegen Bodenflächen und gegen Wände (Höhe zwischen Unter- und Oberkante). Nach einem Wechsel der Ansicht zählt der Schritt mit der Taste nicht mit: der Anstieg beginnt im 16. Schritt danach. Belegt in `M2C` (Ansicht north near, Walker am Südrand des Parkplatzes, Wand dahinter): 480 Schritte gegen eine Aufzeichnung des Originals, höchstens 0,02 Zellen Abweichung, Test `camera_climbs_over_a_wall_of_the_first_mission`. Vermutet, nicht geprüft: Das Original kürzt den Strahl bei hohem Auge und lässt Treffer auf manchen Oberflächen durch. Beides ist nicht umgesetzt und in dieser Aufzeichnung ohne Wirkung.

### Versorgungsstation

Solange eine Station bedient, schneidet die Kamera in jeder Ansicht auf eine feste Lage: hinter dem Walker, 45 Grad nach unten, 5,5 Zellen und die halbe Höhe der Modellmitte hoch. Danach fährt sie von dort in die gewählte Ansicht zurück. Am Programm abgelesen (Kameralage 17 in `UpdateWalkerCamera`) und an Station 478 in `M2C` mit dem laufenden Original verglichen: Auge auf 1/1000 Zelle und Blickwinkel gleich, Test `camera_comes_close_while_a_station_serves`.

### Seitenansichten

Die Tasten führen zu keiner Ansicht von der Seite. Fest ausgerichtet sind nur north und north near (die dritte und vierte der fünf). Die Kameratabelle des Programms enthält je Ansicht zusätzlich eine um eine Vierteldrehung versetzte Lage. Im Programmcode wählt die Kamera sie nie an, und in den Aufzeichnungen kam sie nicht vor. Vermutet: Wer von Seitenansichten spricht, meint die Nordansichten, die beim Lauf nach Osten oder Westen von der Seite zeigen.

### Zonenkameras

Bestimmte Auslöserboxen (Flag `0x40`, `formate.md`) sind Kamerabereiche, in Einsatz 1 der Parkplatz nördlich vom Start. Beim Betreten schickt das Skript der Box die Nachricht 97 und wählt damit die Zonenkamera. Sie steigt nicht, wenn das Gelände den Walker verdeckt. Wer den Bereich verlässt, landet bei standard. In Einsatz 1 ist die Box nach dem Feuern weg: beim zweiten Betreten schaltet nichts um, die Kameratasten erreichen die Zonenansichten aber wieder, weil eine zweite Box (für den zweiten Spieler) den Bereich offen hält.

### Umbau

Während des Umbaus steht die Kamera an einem von acht Plätzen rund um den Walker (schräg in 45 Grad Abstand, 45 Grad nach unten in 5,5 Zellen Höhe oder 67,5 Grad in 4,5 Zellen). Das Spiel würfelt den ersten und nimmt von dort an den ersten, von dem aus das Gelände den Walker nicht verdeckt. Die Kamera springt ohne Fahrt dorthin und gleitet nach dem Umbau zurück. Gemessen wird von der Mitte des Modells im jeweiligen Animationsbild (`3DBB`).

## Abgleich mit dem Original

| Zahl | Stand |
|---|---|
| Laufen: Tempo, Anlauf, Auslauf | stimmt überein |
| Langsam gehen, Ausweichen lang und kurz | stimmt überein |
| Drehen im Stand und im Lauf | stimmt überein |
| Anlauf der Sprünge (8 und 15 Schritte), Schub nach 9 Schritten, Hochsprung | stimmt überein |
| Sprung aus dem Stand | korrigiert: im Absprung zieht noch keine Schwerkraft |
| Sprung aus dem Lauf | korrigiert: hebt einen Schritt nach dem Drücken ab |
| Aufsetzen nach dem Sprung | korrigiert: gelandet wird erst im Schritt danach |
| Harte Landung, 17 Schritte Stillstand | stimmt überein |
| Umbau: Dauer | stimmt überein |
| Umbau: gehaltene Tasten | korrigiert: lösen ihn erneut aus |
| Hover: Drehen, Bremsen, Ausweichen, Schwebehöhe | stimmt überein |
| Hover: Reibung und Antrieb | korrigiert: Reibung auf das alte Tempo, dann der Antrieb |
| Hover am Hang und über Kuppen | korrigiert, Rest bis 0,08 Zellen |
| Rand der Karte | korrigiert |
| Tempo der Laufanimation | korrigiert: folgt dem Tempo, je Bewegung mit eigenem Mindestwert |
| Fünf Ansichten: Reihenfolge, Lagen, Startbild | stimmt überein |
| Schwenken der Kamera | korrigiert |
| Nachführen der Kamerahöhe | korrigiert (Feder) |
| Kamera beim Hover | korrigiert |
| Zonenkameras: Betreten, Lage, Nordblick, Verlassen | stimmt überein, bis 0,03 Zellen |
| Kamera beim Umbau | stimmt überein, bis 0,003 Zellen (beim gleichen Platz) |
| Steigen der Kamera bei verdecktem Walker | stimmt überein: höchstens 0,02 Zellen an einer Wand in `M2C` (Wände zählen, Sicht von der Modellmitte) |
| Kasten des Körpers, Wandkontakt | stimmt überein: höchstens 0,05 Zellen Abweichung, an einer Stelle für einen Schritt 0,11 |
| Kontakt mit Aktoren | stimmt überein: unter 0,1 Zellen an Generator 57, Turm 217 und einem geparkten Fahrzeug, zu Fuß und als Hover |
| Schritt zu Ende laufen | stimmt überein |

Nicht nachgemessen: Stufenhöhe, Fallschaden, Ducken, Halt an der Kante.

## Tasten

`controls=modern` (Vorgabe) oder `controls=original` in `futurecop.ini`, auch als Schalter `-controls`.

| Aktion | modern | original |
|---|---|---|
| vor, zurück | W, S oder Pfeile | Ziffernblock 8, 5 |
| drehen | A, D oder Pfeile, linke Maustaste ziehen | Ziffernblock 4, 6, linke Maustaste ziehen |
| ausweichen | Q, E | Ziffernblock 7, 9 |
| springen, bremsen | Leertaste | Z |
| Aktion | Shift | Ziffernblock 2 |
| umwandeln | F | Aktion und Ziffernblock 0 (Ziel wechseln) |
| Kamera | V | Tab |
| Gun | Strg oder J | Leertaste |
| Heavy | Alt oder K | Alt |
| Special | C oder L | Strg |
| Ziel wechseln | R | Ziffernblock 0 |
| Karte | M | M |

Die Cheats der PC-Fassung: F10 halten, die Folge auf F1 bis F4 tippen, mit F5 anwenden, F6 verwirft (`spielablauf.md`, 4.3 und 4.5). Am Mac liegen die Tasten je nach Einstellung hinter fn.

Die Spalte "original" ist die erste der mitgelieferten Tastaturbelegungen. Gamepad: linker Stick und Steuerkreuz bewegen. Belegung "modern" für ein Xbox-Pad: A springen, B Aktion, Y umwandeln, LB und RB ausweichen, Back Kamera. "original" nimmt die Tastennummern der ersten Pad-Belegung des Spiels (`FCopLAPD.exe 0x48b030`), auch für die Waffen, den Zielwechsel und die Karte. Zum Kämpfen: "modern" rechter Trigger Gun, linker Trigger Heavy, X Special, rechten Stick drücken Ziel wechseln. Karte: "modern" Start, "original" Taste 9; "original" die Tasten 1, 2, 3 für die Waffen und 6 für den Zielwechsel.

Gelesen wird das erste angeschlossene Pad über anvil (`Window::gamepad`): unter Windows XInput, sonst SDL, nur wenn das Fenster den Fokus hat. Ein Pad, das unter Windows nur `winmm` kennt (kein XInput), wird seit 0.6.0 nicht mehr gelesen. `raw_from_gamepad` (`engine/platform/controls.cpp`) rechnet in die Achsen und Tastennummern von `winmm` um, in denen die Belegungen zählen (`PadInput` in `engine/platform/bindings.h`).

### Eigene Belegung

Jede der 15 Aktionen hat in `futurecop.ini` zwei Schlüssel, `key_...` und `pad_...` (Liste in `kActionSettings`, `engine/core/settings.h`; Werte in [switches.md](switches.md#own-keys-and-gamepad-buttons)). Leer heißt: wie die gewählte Belegung. Dasselbe steht im Launcher unter "Controls" und im F10-Menü auf den Seiten "Keys" und "Gamepad", eine Änderung dort gilt sofort. `bindings_of` legt die eigene Wahl über die Belegung:

- Eine Aktion mit eigener Taste verliert die Tasten der Belegung.
- Eine Taste, die eine eigene Aktion bekommen hat, tut nichts anderes mehr: mit `key_jump=F` wandelt F nicht mehr um, bis `key_transform` eine Taste hat.
- In "original" wandeln Aktion und Ziel wechseln zusammen um, auch auf eigenen Tasten. Mit eigenem `key_transform` oder `pad_transform` gilt nur noch das.
- Der linke Stick bewegt immer.
- Nicht belegbar sind Esc, F10 und die Cheattasten F1 bis F6. Unbekannte Namen zählen nicht.
- Belegt durch `own_bindings_replace_the_layout`, `settings_hold_the_bindings`, `launcher_writes_the_bindings_the_game_reads` und `menu_captures_a_binding`.

### controls.txt des Originals

Dort speichert das Original, was die Spieler im Dialog "Controls" gewählt haben. Mit `controls=original` liest die Engine die Datei beim Start aus dem Ordner von `FCopLAPD.exe` und schreibt sie nie (`engine/platform/controls_file.cpp`). Am Programm abgelesen (`FCopLAPD.exe`: Lesen 0x417aa0, eine Zeile 0x417870, Schreiben 0x417bc0, Auswertung 0x416120):

- 28 Zeilen, 14 je Spieler: vor, zurück, rechts drehen, links drehen, Gun, Aktion, Special, springen, Karte, Kamera, ausweichen links, ausweichen rechts, Heavy, Ziel wechseln. Die Belegungen im Programm haben einen 15. Platz, der immer leer ist und nicht in der Datei steht.
- Eine Zeile ist `<Gerät>: <Taste>`, das Gerät `Keyboard` oder `Joystick`, Groß- und Kleinschreibung zählt. Das Zeichen nach dem Doppelpunkt wird ungeprüft übersprungen. `Mouse` steht in der Tabelle der Geräte (0x48b488), wird aber abgelehnt.
- Tasten haben Namen (0x48b2e8), zum Beispiel `NumPad8`, `LCtrl`, `Page Up`. Was nicht in der Tabelle steht, zählt mit seinem ersten Zeichen als Tastencode: `A` ist A, ein kleines `a` aber die 1 des Ziffernblocks. Die Namen von `[` und `]` sind vertauscht, es gilt der Code.
- Am Joystick gibt es `Left`, `Right`, `Up`, `Down` und `Button0` bis `Button16` (0x48b498), alles andere wird abgelehnt.
- Eine schlechte oder fehlende Zeile, auch bei Spieler 2, verwirft die ganze Datei. Dann gilt für beide die mitgelieferte Belegung.
- Gibt es die Datei, gilt sie im Original immer, eine Auswahl davor gibt es nicht.

Die Engine nimmt nur Spieler 1, prüft aber wie das Original alle 28 Zeilen. Eine schlechte Datei lässt die Belegung "original", wie sie ist, und steht mit Namen und Zeile im Log. `futurecop.ini` geht vor. Eigene Wahl der Engine:

- Ein Gerät, das die Datei für Spieler 1 gar nicht nennt, behält die Belegung "original": eine Datei nur für die Tastatur schaltet das Pad nicht ab.
- Tasten des Ziffernblocks gelten auch ohne Num Lock, solange die Datei die andere Bedeutung nicht selbst vergibt.
- Esc und F10 bleiben den Menüs, `Button10` bis `Button16` hat ein Pad nicht: die Aktion hat dann keine Taste.
- Die Datei darf höchstens 16 KB groß sein, eine Zeile höchstens 78 Zeichen lang.

Belegt durch `controls_txt_becomes_bindings`, `broken_controls_txt_is_refused` und `left_and_right_shift_and_ctrl_are_told_apart`, mit ausgedachten Dateien. Am laufenden Original nachgemessen (Einsatz 1, Tasten über das Oracle): mit einer guten Datei läuft der Walker auf W und springt mit einem kleinen `a` auf der 1 des Ziffernblocks, mit einer schlechten letzten Zeile bei Spieler 2 läuft er wieder auf der 8 und W tut nichts.

In den Menüs: A ist Enter, B ist Esc. A und B überspringen so Rechtshinweis und Filme, B fragt im Hauptmenü nach dem Beenden; Knöpfe wählt dort nur die Maus. Im offenen F10-Menü bewegt das Steuerkreuz die Auswahl, LB und RB blättern die Seiten. Eine Taste, die beim Schließen noch gedrückt ist, zählt im Spiel erst nach dem Loslassen. Mit einem echten Pad ist das nicht ausprobiert.

## Boden, der schadet

Die unteren sechs Bits der Oberfläche einer Bodenkachel, Trefferpunkte je Schritt, am Programm abgelesen. Es gilt nur, wer darauf steht oder dicht darüber schwebt. **Belegt** an `M3B` (`the_ground_of_mission_3_burns`): die Blutkanäle schaden dem Walker, dem Hover nicht.

| Oberfläche | Walker | Hover |
|---|---|---|
| 6 | 16 | 16 |
| 7 | 32 | 32 |
| 8 | 16 | 8 |
| 9 | 32 | 16 |
| 10 | tödlich | 8 |
| 11 | tödlich | 16 |
| 12 | 8 | 0 |
| 13 | 16 | 0 |
| 14, 15 | 1 | 1 |

14 gilt nur dem ersten Spieler, 15 nur dem zweiten.

## Offen

- Tore öffnen nicht, Rammen schadet niemandem (S7, S8).
- Förderbänder wirken nicht (kommen in `M2C` nicht vor).

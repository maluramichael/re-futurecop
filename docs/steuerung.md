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
- Harte Landung ab etwa 0,7 Zellen Fallhöhe: kurzer Stillstand. Ab etwa 2,2 Zellen kostet sie Gesundheit, beim größten Falltempo 80 Prozent (Schwierigkeit "normal").

## Hover und Umbau

- Der Umbau dauert 52 Schritte (1,4 s), solange zählt keine Eingabe außer der Kamera.
- Der Hover schwebt eine halbe Zelle über dem Boden, fährt bis 9,4 Zellen/s, dreht träge an (bis 158 Grad/s) und gleitet nach. Nach etwa 6 s ohne Richtung bremst er stärker. Die Sprungtaste bremst.
- Am Hang zeigt der Antrieb entlang des Bodens, die Geschwindigkeit hat dann einen Anteil nach oben: hinter einer Kuppe fliegt der Hover ein Stück.
- Die Umbautasten wirken, solange sie gehalten werden: wer sie nicht loslässt, baut gleich wieder zurück.
- Fällt der Walker ins Wasser, wird er zum Hover. Über Wasser geht kein Rückbau.

## Boden und Kollision

- Jede Fläche des Geländes wählt mit zwei Bits eine von vier Bodenarten ihres Stücks (`formate.md`). An `M2C` kommen vor: 1 Wasser, 4 rutschig. Die Zuordnung 2 tödlich, 3 bis 5 rutschig stammt aus dem Programmcode.
- Wandflächen halten auf, wenn sie höher als eine Stufe sind, auch nicht gezeichnete.
- Stehende Aktoren (Türme, Figuren, Kisten, Tore) sind Quader um ihr Modell. Begehbare Aufbauten und Lifte zählen mit ihren Oberseiten als Boden.
- Jede Karte hat rundum einen Streifen, den man sieht, aber nicht betreten kann (Breite in Kacheln zu 16 Zellen im Kopf von `Cptc`, an allen Einsätzen 4 oder 5). Davor bleibt eine Viertelzelle Abstand.

## Kamera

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

Verdeckt das Gelände den Walker, steigt die Kamera nach einer halben Sekunde auf 47 oder 82 Grad und kommt zurück, sobald die Sicht frei ist.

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
| Steigen der Kamera bei verdecktem Walker | weicht an einer Wand stark ab, offen |
| Körperradius | angenähert: das Original rechnet mit einem Rechteck aus vier Ecken (Walker seitlich 0,26, vorn 0,35, hinten 0,29 Zellen; Hover 0,27 / 0,42 / 0,31), die Engine bleibt beim Kreis mit 0,3 bzw. 0,4 |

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

Die Spalte "original" ist die erste der mitgelieferten Tastaturbelegungen. Gamepad (über `winmm`, das erste Gerät): linker Stick und Steuerkreuz bewegen. Belegung "modern" für ein Xbox-Pad: A springen, B Aktion, Y umwandeln, LB und RB ausweichen, Back Kamera. "original" nimmt die Tastennummern der ersten Pad-Belegung des Spiels. Zum Kämpfen (vermutet): "modern" rechter Trigger Gun, linker Trigger Heavy, X Special, rechten Stick drücken Ziel wechseln. Karte: "modern" Start, "original" Taste 9; "original" die Tasten 1, 2, 3 für die Waffen und 6 für den Zielwechsel.

## Offen

- Verdeckt eine Wand den Walker, steigt die Kamera anders als im Original: an einer Stelle in `M2C` (Ansicht north near, Walker etwa bei x 134,85, z -126,7) bis 15 Zellen Abstand über rund 220 Schritte. Vermutet: der Sichttest der Engine ist gröber.
- `controls.txt` des Spiels wird nicht gelesen.
- Fahrzeuge, fahrende Plattformen und bewegte Aktoren stehen still bzw. halten nicht auf, Lifte fahren nicht (S8).
- Tore öffnen nicht, Rammen schadet niemandem (S7, S8).
- Schadenszonen und Förderbänder wirken nicht (kommen in `M2C` nicht vor).
- Die Schwierigkeit aus dem Menü wirkt noch nicht: es gilt "normal". Im Original ertrinkt der Walker auf der Stufe mit vollem Schaden.
- Streift der Hover eine Wand, dreht das Original ihn mit; die Engine bremst nur. An der gemessenen Stelle hielt das Original 0,3 Zellen früher.
- Lässt man im Lauf vorwärts los und dreht dabei weiter, läuft das Original noch den Schritt zu Ende (bis etwa 10 Schritte); die Engine bremst sofort.

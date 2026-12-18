# X1-Alpha: Bewegung, Kamera, Steuerung

Code in `engine/sim` (Simulation) und `engine/platform/controls.cpp` (Tasten). Die Zahlen sind am Programmcode von `FCopLAPD.exe` abgelesen, nicht geschätzt. Sie sind **nicht** am laufenden Original nachgemessen. `tests/test_sim.cpp` prüft, dass die Engine sich nach diesen Zahlen verhält.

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
| Sprung aus dem Stand | 8 Schritte Anlauf, dann Satz nach vorn, 0,71 Zellen hoch |
| Sprung vor etwas Höherem | 15 Schritte Anlauf, 1,37 Zellen hoch, dann nach vorn |
| Sprung aus dem Lauf | sofort, 0,93 Zellen hoch |
| Ducken | Aktion und Sprung halten |
| Langsam gehen an der Kante | fällt nicht hinunter |

- In der Luft gibt es kein Lenken.
- Harte Landung ab etwa 0,7 Zellen Fallhöhe: kurzer Stillstand. Ab etwa 2,2 Zellen kostet sie Gesundheit, beim größten Falltempo 80 Prozent (Schwierigkeit "normal").

## Hover und Umbau

- Der Umbau dauert 52 Schritte (1,4 s), solange zählt keine Eingabe außer der Kamera.
- Der Hover schwebt eine halbe Zelle über dem Boden, fährt bis 9,4 Zellen/s, dreht träge an (bis 158 Grad/s) und gleitet nach. Nach etwa 6 s ohne Richtung bremst er stärker. Die Sprungtaste bremst.
- Fällt der Walker ins Wasser, wird er zum Hover. Über Wasser geht kein Rückbau.

## Boden und Kollision

- Jede Fläche des Geländes wählt mit zwei Bits eine von vier Bodenarten ihres Stücks (`formate.md`). An `M2C` kommen vor: 1 Wasser, 4 rutschig. Die Zuordnung 2 tödlich, 3 bis 5 rutschig stammt aus dem Programmcode.
- Wandflächen halten auf, wenn sie höher als eine Stufe sind, auch nicht gezeichnete.
- Stehende Aktoren (Türme, Figuren, Kisten, Tore) sind Quader um ihr Modell. Begehbare Aufbauten und Lifte zählen mit ihren Oberseiten als Boden.

## Kamera

Die Kameratasten gehen der Reihe nach durch fünf Ansichten:

| Ansicht | Lage |
|---|---|
| standard | hinter dem Walker, 29 Grad nach unten, 6,75 Zellen hoch |
| near | wie standard, näher heran |
| north | feste Blickrichtung nach Norden |
| north near | wie north, näher heran |
| sky | 38 Grad, 11,6 Zellen hoch |

Verdeckt das Gelände den Walker, steigt die Kamera nach einer halben Sekunde auf 47 oder 82 Grad und kommt zurück, sobald die Sicht frei ist. Vermutet: Berichte nennen die Ansichten mit fester Richtung "Seite".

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

Die Spalte "original" ist die erste der mitgelieferten Tastaturbelegungen. Gamepad (über `winmm`, das erste Gerät): linker Stick und Steuerkreuz bewegen. Belegung "modern" für ein Xbox-Pad: A springen, B Aktion, Y umwandeln, LB und RB ausweichen, Back Kamera. "original" nimmt die Tastennummern der ersten Pad-Belegung des Spiels. Zum Kämpfen (vermutet): "modern" rechter Trigger Gun, linker Trigger Heavy, X Special, rechten Stick drücken Ziel wechseln; "original" die Tasten 1, 2, 3 für die Waffen und 6 für den Zielwechsel.

## Offen

- `controls.txt` des Spiels wird nicht gelesen.
- Fahrzeuge, fahrende Plattformen und bewegte Aktoren stehen still bzw. halten nicht auf, Lifte fahren nicht (S8).
- Tore öffnen nicht, Rammen schadet niemandem (S7, S8).
- Schadenszonen und Förderbänder wirken nicht (kommen in `M2C` nicht vor).
- Die Schwierigkeit aus dem Menü wirkt noch nicht: es gilt "normal". Im Original ertrinkt der Walker auf der Stufe mit vollem Schaden.
- Vermutet, nicht abgelesen: Tempo der Laufanimation, Nachführen der Kamerahöhe, Körperradius (aus der Modellgröße).

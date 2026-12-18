# Kampf: Waffen, Ziele, Schaden

Code in `engine/sim/combat.cpp` (Regeln) und `engine/data/actors.cpp` (Felder). Die Regeln sind am Programmcode von `FCopLAPD.exe` abgelesen, die Werte stehen in den Missionsdateien. Sie sind **nicht** am laufenden Original nachgemessen. `tests/test_combat.cpp` prüft das Verhalten an einem künstlichen Schießstand und die Werte an allen Karten. Felder und Offsets: `formate.md`.

## Die drei Startwaffen

| | Mini-Gun (`gun`) | Hellfire (`heavy`) | Mörser (`special`) | Quelle |
|---|---|---|---|---|
| Art | trifft sofort | Rakete, folgt dem Ziel | Bogenschuss | Block +0 |
| Munition in den Daten | 6000 | 145 | 25 | Block +2 |
| Munition auf "normal" | 7500 | 181 | 31 | Programm: ein Viertel mehr |
| Schaden | 1 | 25 | 200 | Block +12 |
| Streuradius | keiner | keiner | 3,2 Zellen | Block +14 |
| Nachladen | jeder Schritt | alle 19 Schritte (0,5 s) | alle 76 Schritte (2 s) | Block +8, Programm |
| Tempo | | 2 bis 15,8 Zellen/s | 7,6 Zellen/s | Block +18, +20 |
| Reichweite | 12 Zellen | 16 Zellen | Wurfbogen, Schwerkraft 6 Zellen/s² | Block +22 |

- Feuern, solange die Taste gehalten wird. Ein Schritt sind 8 Takte zu 1/300 s.
- Die Waffen sind die Definitionen der Klasse 99 mit den Nummern 0, 16 und 32. Die Geschossmodelle werden noch nicht gezeichnet, kleine Rauten markieren Geschosse, Treffer und das Ziel.

## Zielerfassung

- Ohne Ziel sucht der Walker in jedem Schritt den nächsten Aktor, der höchstens 12 Zellen entfernt und höchstens 12,5 Grad neben der Blickrichtung steht.
- Ein erfasstes Ziel bleibt bis 25 Grad. Die Taste "Ziel wechseln" nimmt ein anderes.
- Kein Ziel sind das eigene Team und Aktoren mit einem der Flags `0x20005` (Kisten, Aufbauten, Lifte).
- Gelände verdeckt die Erfassung nicht, nur den Schuss.

## Treffer und Schaden

- Die Mini-Gun prüft nur, ob Boden oder Wand zwischen Walker und erfasstem Ziel liegen. Ohne Ziel richtet sie nichts an.
- Raketen und Granaten enden am ersten Körper, an Boden, Wand oder am Ende ihrer Reichweite.
- Flächenschaden fällt linear bis zum Radius auf null, ganzzahlig abgerundet. Er trifft jeden, auch den Spieler selbst.
- Ein Aktor mit dem Flag `0x80` nimmt keinen direkten Schaden, mit `0x200080` auch keinen Flächenschaden.
- Zerstört ist ein Aktor erst **unter** null Trefferpunkten. Er verschwindet aus der Szene und hält niemanden mehr auf.
- Der Spieler hat die 5000 Trefferpunkte seines Aktors und auf "normal" ein Viertel mehr.

## Vermutet

- Die Schüsse beginnen 0,6 Zellen über den Füßen und 0,3 Zellen vor dem Walker.
- Ohne Ziel wirft der Mörser 6 Zellen weit.
- Körper eines Aktors ist der Quader um sein Modell, der Flächenschaden misst zu dessen Mitte. Körper haben die Klassen 5, 6, 8, 9, 11, 20, 25 bis 28, 30 bis 33, 36 und 37.
- Eine Rakete endet spätestens nach 5 s. Das Original bremst sie ab dann.
- Die Gamepad-Tasten zum Feuern (`steuerung.md`).

## Offen

- Gegner schießen nicht und bewegen sich nicht (S7).
- Keine Explosionen, Wracks, Geschossmodelle, Töne und Anzeige (S7).
- Die verstärkten Werte der Waffen werden gelesen, aber erst mit den Nachladestationen gebraucht (S7).
- Die anderen zwölf Spielerwaffen und die Waffenwahl des Menüs wirken noch nicht (S7).
- Die Streuung der Mini-Gun und die Grenze freier Geschosse sind nicht nachgebaut.

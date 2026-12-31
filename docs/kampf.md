# Kampf: Waffen, Ziele, Schaden, Gegner

Code in `engine/sim/combat.cpp` (Waffen, Geschosse, Schaden, Berührung), `engine/sim/combat_guns.cpp` (Flamme, Kettenblitz, Schild), `engine/sim/combat_heavy.cpp` (Strahl, Drohne), `engine/sim/combat_special.cpp` (Mine, Granate, Druckwelle), `engine/sim/gun_view.cpp` (deren Aussehen), `engine/sim/enemies.cpp` (Gegner) und `engine/data/actors.cpp` (Felder). Die Regeln sind am Programmcode von `FCopLAPD.exe` abgelesen, die Werte stehen in den Missionsdateien. Sie sind **nicht** am laufenden Original nachgemessen. `tests/test_combat.cpp` prüft das Verhalten an einem künstlichen Schießstand und die Werte an allen Karten, `tests/test_enemies.cpp` stellt je Gegnerklasse einen Aktor aus `M2C` auf eine ebene Fläche. Felder und Offsets: `formate.md`.

## Teile

| Datei | Inhalt |
|---|---|
| [waffen.md](kampf/waffen.md) | Die zwölf Gun-, Heavy- und Special-Waffen, Waffenwahl, Zielerfassung, Treffer und Schaden, Schwierigkeit |
| [effekte.md](kampf/effekte.md) | Geschosse im Bild, Effekte ohne Bild, Debris (Klasse 90, auch der zerrissene Soldat Glied für Glied), Effekte, Töne und Wracks |
| [gegner.md](kampf/gegner.md) | Zielwahl, Schießen, Gegnerklassen (mit Flugzeugen und Bremsen hintereinander), Schild, Teleporter, Berührung und Tod |
| [einsaetze.md](kampf/einsaetze.md) | Bosse von Mission 1, Zuma Beach, La Brea Tar Pits, Venice Beach, LAX Spaceport |
| [floors.md](kampf/floors.md) | Lifts, bridges, walkways and decks: which actors are floors, how high the walker and the hover stand on them (`3DBB`), original against engine |

## Musik

Code in `app/mission_music.cpp`. Am Programmcode von `FCopLAPD.exe` abgelesen, nicht am laufenden Original gehört (das Orakel läuft ohne Ton):

- Sie beginnt mit dem ersten Block, sobald die Mission geladen ist (`0x4062d0`, `0x417590`), und nach dem letzten Block wieder mit dem ersten (`0x4176e0`).
- Karte und Spielmenü halten sie an (`0x407360`, `0x407d70`). Danach geht es mit dem ersten Block weiter, den das Programm noch nicht gelesen hatte.
- Das Ende einer Mission beendet sie (`0x406630`), eine neu begonnene Mission fängt vorn an (`0x417350`). Hinter der Ergebnistafel von Precinct Assault spielt sie weiter.
- Ein Funkspruch unterbricht sie nicht. Sie hat einen eigenen Regler mit derselben Kurve (`0x4318e0`) und derselben Vorgabe (63 von 127) wie die Effekte, ist also so laut wie ein Effekt direkt am Walker.

Vermutet: Der Puffer des Programms (9 Blöcke, `0x432660`) ist bei der Pause voll, die Engine überspringt deshalb die 8 Blöcke nach dem gerade gehörten.

## Lautstärke

Code in `engine/platform/volume.cpp`. Am Programmcode von `FCopLAPD.exe` abgelesen, nicht am laufenden Original gehört:

- Das Original hat drei Regler von 0 bis 127 (Dialog „Audio“, `0x402930`), in der Registry als `SfxVolume`, `MusicVolume` und `MovieVolume`. Fehlt ein Wert, gilt 63 (`0x408de0`). Einen Regler für alles hat es nicht.
- Ein Wert w wird zu `-(10000 - w * 10000 / 127) / 6` Hundertstel Dezibel (`0x4318e0`): 127 ist volle Lautstärke, 63 sind -8,4 dB, 0 sind -16,7 dB.
- `MovieVolume` gilt für Filme (`0x408800`) und Funksprüche. Der Funk nimmt das Anderthalbfache, höchstens 127 (`0x4328c0`), bei 63 also 94 oder -4,3 dB.
- Bei 0 bleiben Filme stumm, Funksprüche und Musik fangen nicht an (`0x416f10`, `0x417590`). Effekte sind dann noch mit -16,7 dB zu hören.
- Die Klicks des Menüs spielt `PlaySoundA` ohne Regler.

Die Engine rechnet mit derselben Kurve, ihre Regler gehen von 0 bis 100, 50 ist die 63 des Originals. Anders als dort: Funk und Filme haben je einen eigenen Regler, 0 ist auch bei den Effekten stumm, und `master_volume` ist ein gerader Faktor auf alles außer den Klicks des Menüs. Aufnahmen (`-showcase-record`) laufen ohne die Regler.

## Vermutet

- Die Schüsse der Gun- und Special-Waffen beginnen 0,6 Zellen über den Füßen und 0,3 Zellen vor dem Walker. Gegner zielen auf die Mitte des Beinmodells (Walker 0,369 Zellen über den Füßen, Hover 0,172 darüber und 0,328 dahinter, `Player::model_middle`).
- Ohne Ziel werfen Mörser, Flare und Granate 6 Zellen weit.
- Der Radius, mit dem ein Aktor die Mine auslöst, ist der des Quaders um sein Modell. Boden bis eine halbe Zelle über Mine oder Granate gilt als der, auf dem sie rollen.
- Von den beiden Farben der Druckwelle liegt die erste oben. Das Licht, das mit der Flare fliegt, hat 0,25 Zellen Radius. Die gesprungene Mine dreht sich um die Hochachse.
- Flamme und Schild berühren einen Aktor, wenn sie seinen Quader erreichen. Das Original rechnet mit einem Radius je Aktor.
- Die K-9 Drone bezahlt mit den Trefferpunkten vor dem Biss. Im Original hängt das an der Reihenfolge der Aktoren. Das nächste Ziel sucht sie nur vor dem Walker.
- Der Strahl trifft, wer mit seinem Quader so nah an ihm steht, wie er am fernen Ende dick ist. Das Original rechnet mit einem Radius je Aktor. Seine Helligkeit ist an einer Aufnahme gemessen.
- Die Schläge des Schilds enden in der Mitte des Gegners, im Original an einem zufälligen Punkt seines Modells. Ein vom Schild gestopptes Geschoss zeigt seinen Treffereffekt.
- Ein Treffereffekt, dessen Bild es in den Daten nicht gibt (Nummer 2), ist ein runder Lichtfleck.
- Körper eines Aktors ist der Quader um sein Modell, der Flächenschaden misst zu dessen Mitte. Körper haben die Klassen 5, 6, 8, 9, 11, 20, 25 bis 28, 30 bis 33, 36 und 37.
- Der Spieler ist für Treffer und Berührung ein Quader von 0,6 mal 1 Zelle.
- Gebremst wird überall. Im Original zählt als Hindernis nur, was im Bild ist oder das Flag `0x100` trägt; in der Engine soll die Kamera nicht ändern, wo jemand fährt.
- Ein fallender Fußsoldat zählt für seinen Erzeuger noch als lebend, der Ersatz kommt also erst danach.
- Beim Auftauchen bleibt der Körper der Klasse 27 der Quader um das erste Bild der Animation.
- Wo die Daten keine Drehgeschwindigkeit nennen (20, 28), 80 Grad je Sekunde. Fahrzeuge und Läufer zielen sofort.
- Beim Vorhalten auf den Walker zählt nur sein waagerechtes Tempo. Gemessen ist das Original nur auf ebenem Boden.
- Suchart 0 nimmt im Original das erste, Suchart 2 irgendein Ziel, die Engine immer das nächste. In den angesehenen Karten kommen beide nicht vor.
- Ein Erzeuger, den ein Skript einschaltet, setzt seine erste Kopie sofort.
- Ein Erzeuger wartet vor der ersten Kopie ein volles Intervall (das Original würfelt bei positivem Intervall).
- Eine Rakete endet spätestens nach 5 s. Das Original bremst sie ab dann.
- Die Gamepad-Tasten zum Feuern (`steuerung.md`).

## Offen

- Mit dem Wegflag `0x1000` dreht sich der Körper im Original nie (`0x4402a0`, `0x440920`), in der Engine zeigt er in Fahrtrichtung. Biegungen fährt das Original als Bogen, die Engine als Ecke.
- Anzeige, Nachladen und die verstärkten Waffen: `anzeige.md`.
- Während eines Funkspruchs stellt das Original Musik und Effekte auf den halben Reglerwert (`0x432ab0`, `0x4345d0`), die Engine nicht.
- Sprache gibt es nur bei den Funksprüchen.
- Special-Waffen: nicht am laufenden Original gemessen. Aufnahmen der Flare und der Druckwelle im Einsatz fehlen noch, Mine und Granate zeigen in Aufnahmen Feuerball und breiten Ring beziehungsweise einen grünen Blitz, seit den Formen der Klassen 89 und 92 nicht neu verglichen. Die Funken der Granate bleiben an der Mündung, statt mitzufliegen. Beim Auslösen spielt die Mine ihren eigenen Effekt noch nicht. Minen von Gegnern (Art 5) fliegen noch geradeaus.
- Heavy-Waffen: Raketen und Strahl zielen nicht vor. Der Strahl zerstört keine Aktoren, die kein Körper sind.
- Gun-Waffen: die Folgeeffekte der Flamme (41, 46) und der Ton in Effekt 50 fehlen.
- Sofortschüsse der Gegner hält der Schild nicht auf.
- `goto` und `kill` feuern den Schild wie eine gewöhnliche Waffe und schalten ihn dabei ein und aus.
- Die Streuung der Mini-Gun und die Grenze freier Geschosse sind nicht nachgebaut.
- Gegner weichen nicht aus, fliehen nicht und verfolgen nicht.

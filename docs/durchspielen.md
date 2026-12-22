# Durchspielen: der Autopilot

Der Autopilot spielt die ersten beiden Einsätze (`M2C` und `M3A`) vom Start bis zum Sieg, nur mit dem, was ein Spieler hat: Tasten und die Drehung von Maus oder Stick. Kein `place`, keine Unverwundbarkeit, kein gesetzter Zustand. **Hilfen: 0.**

## Aufruf

```
pwsh -File tools/build.ps1 -Filter the_autopilot_wins
```

Oder mit dem fertigen Programm, mit den Spieldaten im Ordner aus `-data`:

```
futurecop.exe -data <Ordner> -level M2C -play -script tests/playthrough/01_griffith_park.route
futurecop.exe -data <Ordner> -level M3A -play -script tests/playthrough/02_zuma_beach.route
```

Die Tests laufen im Release-Build und unter AddressSanitizer (je Einsatz etwa 45 s bzw. 2 min), nicht in der Leckprüfung: deren Debug-Build braucht für einen über fünf Minuten.

Beides läuft unsichtbar, ohne Ton und ohne Echtzeit. Das Programm endet mit 0, wenn der Einsatz gewonnen ist, sonst mit 2 und der Zeile, die nicht ging. Gleiche Eingaben geben den gleichen Lauf.

Bilder für ein Video: eine Zeile `film <Schritte> <Ordner>` vor die Route setzen, dann liegt alle so viele Schritte ein BMP im Ordner. Aufnahmen sind Spieldaten und gehören nicht ins Repo.

## Die Routen

Die Dateien in `tests/playthrough` werden zur Laufzeit gelesen, Änderungen brauchen keinen Neubau. Sie kennen nur vier Befehle, ein Test ohne Spieldaten weist alles andere ab:

| Befehl | Was der Autopilot tut |
|---|---|
| `goto <x> <z>` | sucht mit der echten Bewegung einen Weg aus Gehen und Springen und läuft ihn; was unterwegs erfasst wird, bekommt die Mini-Gun, ab 40 Trefferpunkten und 3 Zellen Abstand auch Raketen. Findet er keinen Weg, etwa weil ein Fahrzeug davorsteht, wartet er und tritt zur Seite, höchstens fünfmal |
| `kill <Aktor>` | dreht sich hin, wechselt das Ziel, schießt mit Mini-Gun und Mörser, mit Raketen, wenn die Gun leer ist oder das Ziel zäh ist. Ist das Ziel über 12 Zellen weg, schießt er solange auf den nächsten bewaffneten Gegner in Sicht. In einem Kraftfeld läuft er dagegen an |
| `hold <Tasten> <Schritte>` | hält Tasten, etwa die Aktionstaste an einer Station |
| `won` | scheitert, wenn der Einsatz nicht gewonnen ist |

## Weg durch Griffith Park

Alles **belegt** durch den Test (die Route läuft durch), die Bedeutung der Aktoren ist aus ihren Skripten gelesen.

| Abschnitt | Was nötig ist |
|---|---|
| Start im Süden | Sperre 92 zerschießen |
| Westen | Generator 166 zerstören, seine Kette aus Skripten räumt die Sperre nach Norden (14, 17) |
| Unterwegs | Reparaturstationen 421 und 104 (die 721 steht auf dem Dach); die erste vor dem Generator, sonst reicht die Panzerung nicht |
| Vor der Sternwarte | dort zu stehen (Auslöser 634) nimmt den Türmen 345 und 110 den Schutz |
| Türme | 345 vom Auslöser aus, 110 von Westen |
| Boss | Kanone 358 von der Kante nördlich der Senke, sechs Sekunden nach ihrem Tod ist der Einsatz gewonnen |

Die Kanone lässt sich erfassen wie im Original (`kampf.md`), ihre Schildblätter nicht. Aus der Senke verdeckt eine Kante die Schusslinie, deshalb steht der Walker oben (am Original nachgemessen: dort trifft die Mini-Gun, aus der Senke nicht).

## Weg durch Zuma Beach

Alles **belegt** durch den Test, er prüft auch, dass kein unbekanntes Skriptbyte und keine Nachricht ohne Wirkung in der Ausgabe steht. Waffen: die der Voreinstellung (Mini-Gun, Hellfire, Mörser).

| Abschnitt | Was nötig ist |
|---|---|
| Highway | der Einsatz beginnt als Hover, der Autopilot baut zum Walker um |
| Tor | Generator 91 zerstören, die Torhälften 22 und 23 schwenken auf |
| Panzerzone | die Panzer 182, 183 und 251 vom Tor aus, danach Panzerung |
| Arena | die vier Anlagen 58, 140, 69 und 70 schalten den Magneten ab |
| Lockdown | die Schalter 222, 224, 298 und 153 öffnen die Türen nach Osten |
| Fahrzeugzone | die Flieger 85, 36 und 40, dann die Panzer; Munition, verstärkte Raketen und Panzerung von den Stationen |
| Öfen | Schalter 248 stellt die Flammen ab |
| Unterboss | der Riesenpanzer; der Gitterboden bricht mit ihm weg, der Spieler fällt in den Tunnel |
| Turm | Schild 198, Schaft 199 von der oberen Ebene, dann die fliegende Kanzel 288 |

Am Ende bleiben etwa 11 Prozent Panzerung: Änderungen an Schaden, Wegen oder Gegnern können die Route brechen. Jede Versorgungsstation dient hier nur einmal.

## Was die Route durch Griffith Park auslässt

Der Ablauf in `spielablauf.md` führt über Unterboss, roten, blauen und grünen Schalter. Die Route braucht nichts davon und auch keinen Aufzug und kein Hover: mit zwei Sprüngen bei (111, -77) kommt der Walker auf Höhe 2 und weiter nach Süden. **Diese Abkürzung gibt es im Original auch** (am laufenden Original gemessen): ein Sprung aus dem Stand führt aus dem Gang auf den Block der Höhe 1, der zweite Sprung auf das Sims der Höhe 2 läuft Schritt für Schritt wie in der Engine, und vom Sims geht es nach Südwesten hinab. Die Engine weicht hier nicht ab. Nach `spielablauf.md`, Abschnitt 5, sind Abkürzungen für den Autopiloten tabu: die Route über die Schalter und Aufzüge zu führen, ist eine eigene Aufgabe.

## Grenzen des Autopiloten

- Er plant keine Aufzugfahrten und keinen Weg als Hover.
- Stürze mit Schaden, Wasser und tödlicher Boden gelten als kein Weg.
- Er weicht Schüssen nicht aus. Die Route hält, weil Reparaturstationen am Weg liegen.

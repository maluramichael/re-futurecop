# Durchspielen: der Autopilot

Der Autopilot spielt den ersten Einsatz (`M2C`) vom Start bis zum Sieg, nur mit dem, was ein Spieler hat: Tasten und die Drehung von Maus oder Stick. Kein `place`, keine Unverwundbarkeit, kein gesetzter Zustand. **Hilfen: 0.**

## Aufruf

```
pwsh -File tools/build.ps1 -Filter the_autopilot_wins_mission_1
```

Oder mit dem fertigen Programm, mit den Spieldaten im Ordner aus `-data`:

```
futurecop.exe -data <Ordner> -level M2C -play -script tests/playthrough/01_griffith_park.route
```

Der Test läuft im Release-Build und unter AddressSanitizer (etwa 45 s bzw. 2 min), nicht in der Leckprüfung: deren Debug-Build braucht für ihn über fünf Minuten.

Beides läuft unsichtbar, ohne Ton und ohne Echtzeit. Das Programm endet mit 0, wenn der Einsatz gewonnen ist, sonst mit 2 und der Zeile, die nicht ging. Gleiche Eingaben geben den gleichen Lauf.

Bilder für ein Video: eine Zeile `film <Schritte> <Ordner>` vor die Route setzen, dann liegt alle so viele Schritte ein BMP im Ordner. Aufnahmen sind Spieldaten und gehören nicht ins Repo.

## Die Route

`tests/playthrough/01_griffith_park.route` wird zur Laufzeit gelesen, Änderungen brauchen keinen Neubau. Sie kennt nur vier Befehle, ein Test ohne Spieldaten weist alles andere ab:

| Befehl | Was der Autopilot tut |
|---|---|
| `goto <x> <z>` | sucht mit der echten Bewegung einen Weg aus Gehen und Springen und läuft ihn; was unterwegs erfasst wird, bekommt die Mini-Gun |
| `kill <Aktor>` | dreht sich hin, wechselt das Ziel, schießt mit Mini-Gun und Mörser; was sich nicht erfassen lässt, mit Raketen bei freier Schusslinie, sonst aus dem Sprung |
| `hold <Tasten> <Schritte>` | hält Tasten, etwa die Aktionstaste an einer Station |
| `won` | scheitert, wenn der Einsatz nicht gewonnen ist |

## Weg durch den Einsatz

Alles **belegt** durch den Test (die Route läuft durch), die Bedeutung der Aktoren ist aus ihren Skripten gelesen.

| Abschnitt | Was nötig ist |
|---|---|
| Start im Süden | Sperre 92 zerschießen |
| Westen | Generator 166 zerstören, seine Kette aus Skripten räumt die Sperre nach Norden (14, 17) |
| Unterwegs | Reparaturstationen 421, 721 und 104 |
| Vor der Sternwarte | dort zu stehen (Auslöser 634) nimmt den Türmen 345 und 110 den Schutz |
| Türme | 345 vom Auslöser aus, 110 von Westen |
| Boss | Kanone 358 aus der Senke westlich, sechs Sekunden nach ihrem Tod ist der Einsatz gewonnen |

Die Kanone und ihre Schildblätter lassen sich nicht erfassen (Flag 1), Flächenschaden trifft die Kanone nicht (Flag `0x200000`). Es bleiben die Raketen, und die fliegen aus der Senke zu tief: der Walker schießt aus dem Sprung. **Vermutet**, dass das im Original anders geht (nicht nachgemessen).

## Was die Route auslässt

Der Ablauf in `spielablauf.md` führt über Unterboss, roten, blauen und grünen Schalter. Die Route braucht nichts davon und auch keinen Aufzug und kein Hover: mit zwei Sprüngen bei (111, -77) kommt der Walker auf Höhe 2 und weiter nach Süden. **Vermutet**, dass das Original diese Abkürzung nicht hat. Das zu prüfen und die Route dann über Schalter und Aufzüge zu führen, ist eine eigene Aufgabe.

## Grenzen des Autopiloten

- Er plant keine Aufzugfahrten und keinen Weg als Hover.
- Stürze mit Schaden, Wasser und tödlicher Boden gelten als kein Weg.
- Er weicht Schüssen nicht aus. Die Route hält, weil Reparaturstationen am Weg liegen.

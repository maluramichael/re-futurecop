# Cheats und Freischaltbares

Teil von [spielablauf.md](../spielablauf.md).

## 4. Cheats und Freischaltbares

### 4.1 Freischaltbares

| Was | Wie |
|---|---|
| Grenade Launcher | M2: Flamingos, siehe dort |
| K-9 Drone | M4: Weg in den Nebel, siehe dort |
| Riot Shield | M6: Schalter und Werbetafel, siehe dort |
| Bug Hunt | alle Karten auf Stufe 10 |
| Videoarchive | Crime War durchspielen bzw. Precinct-Assault-Siege |

Geheimwaffen bleiben im Spielstand erhalten.

### 4.2 Cheat-Eingabe PS1
Spiel pausieren, in den Optionen auf die Effekt-Lautstärke (manche Quellen: dabei Select halten), Code eingeben, dann „Quit“ wählen und bestätigen. Wurde der Code angenommen, beendet das Spiel nicht (bzw. der Bildschirm flackert). Die Quellen beschreiben die Eingabe unterschiedlich.

Legende: Q Quadrat, O Kreis, X Kreuz, S Select.

| Effekt | Code | Lage |
|---|---|---|
| Mission überspringen | Q O Q O X S X S | einig |
| Unverwundbar | O O S S O S X Q | einig |
| Gun nachladen | Q O S X S X O Q | einig |
| Heavy nachladen | O X S Q O X S Q | Widerspruch: eine Seite Q Q Q O X O X |
| Special nachladen | Q S Q O Q S X | Widerspruch: auch Q O Q S X Q O |
| Gun-Power-up | O O O X X X O S | einig |
| Heavy-Power-up | Q Q Q O X O X | Widerspruch: auch Q Q O X O X |
| Special-Power-up | Q O Q S O X Q O | Widerspruch: auch Q O Q S X Q O |
| Panzerung auffüllen | Q S O X | Widerspruch: auch Q O S O X |
| Maximale Panzerung | X X S O O S Q Q S | unbestätigt |
| Supersprung | O O O O Q X S Q X S O | Widerspruch: auch ohne das vorletzte S |
| Spielerfarbe Blau wird Schwarz | Q S O X X O S Q | Wirkung strittig (Farbtausch oder Schwarzweiß) |
| +200 Punkte (Precinct Assault) | O Q O X S Q X | einig |

Ein weiterer Trick für 2 Spieler (viele Türme: O O O O O X bzw. O X X O O X, Q halten, zur Basis, drei Chopper kaufen, Leben verlieren) ist verstümmelt überliefert und unbestätigt.

### 4.3 Cheats PC
F10 halten, Folge eingeben, dann (F10 weiter halten) F5 zum Aktivieren. F6 verwirft nur das Getippte, abschalten lässt sich damit nichts (am Programm belegt, siehe 4.5). Alle dreizehn Folgen unten stimmen mit den Konstanten des Programms überein.

| Effekt | F-Tasten |
|---|---|
| Panzerung auffüllen (doppelt belegt) | 2 1 4 3 |
| Special nachladen (doppelt belegt) | 2 1 2 4 2 1 3 |
| Gun nachladen | 2 4 1 3 1 3 4 2 |
| Heavy nachladen | 4 3 1 2 4 3 1 2 |
| Nächste Mission | 2 4 2 4 3 1 3 1 |
| Unverwundbar | 4 4 1 1 4 1 3 2 |
| +200 Punkte | 4 2 4 3 1 2 3 |
| Supersprung | 4 4 4 4 2 3 1 2 3 1 4 |
| Maximale Panzerung | 3 3 1 4 4 1 2 2 1 |
| Power-up Gun | 4 4 4 3 3 3 4 1 |
| Power-up Heavy | 2 2 2 4 3 4 3 |
| Power-up Special | 2 4 2 1 3 2 4 |
| Blauer Spieler schwarz | 2 1 4 3 3 4 1 2 |

Außerdem gemeldet, unbestätigt: Spielstand in `save.cfg` per Hex-Editor ändern (Bytes 00 00 00 0B 00 zu 04 FF FF FF FF) und Missionsdateien umbenennen.

### 4.4 Passwörter

**Crime War** (Eingabe im Passwortfeld der Zonenwahl)

| Ziel | Passwort | Abweichende Angaben |
|---|---|---|
| ab M2 | TAFRGYBLRR | |
| ab M3 | CRGRGYBLRY | |
| ab M4 | FUMRGYBLRL | auch FUMRGYBRLR |
| ab M5 | SICUGYBLLI | auch SIFUGOBLLR |
| ab M6 | TAFUGYBLLR | auch TAGUGOBLLY |
| ab M7 | CRGUGYBLLY | auch CRMUGOBLLL, CRGUGYBLLR |
| ab M8 | FUMUGYBLLL | auch FUMUGYBLLR, FEMUGOBYSL |
| Kampagne beendet | SIFYGYBISR | |

Abweichende Varianten stammen vermutlich von anderer Schwierigkeit oder anderem Spielstand (Vermutung).

**Sonderpasswörter**

| Passwort | Wirkung |
|---|---|
| DISYFISLFY | alle Missionen geschafft |
| DITIFISLFL | alle geschafft und abgeschlossen |
| DYPYFASRHR | alle geschafft plus alle Geheimwaffen |
| DYSIFASRHY | wie oben, abgeschlossen |
| DYTIFASUHL | wie oben, Unverwundbarkeit erlaubt |
| SYMRGOBRRL | keine Mission geschafft, alle Waffen |
| SIFRGYBERR | keine Mission, Unverwundbarkeit erlaubt |

Eine Cheat-Seite benennt SYMRGOBRRL, DYSIFASRHY und DYPYFASRHR anders (Widerspruch).

**Precinct Assault**

| Karte | Stufe 5 | Stufe 10 |
|---|---|---|
| Urban Jungle | FUCUGYBIMI | SUHUGYBIDR |
| Proving Grounds | SICRRYBLLI | TIFRNYBLSR |
| Hollywood Keys | SICRGYDLLI | TIFRGYPLSR |
| Venice Beach | SICRGLBLLI | MIFRGIBLSR |

### 4.5 Am Programm und an den Daten belegt (FUT-5542)
Steht über den Angaben oben, wo sie sich widersprechen. In der Engine nachgebaut und getestet.

**Geheimwaffen.** Eine Station (Klasse 32) setzt beim Benutzen eine Skriptvariable: 35 Riot Shield, 36 K-9 Drone, 37 Grenade Launcher. Das Programm trägt sie nach jedem Einsatz in den Spielstand ein, ob gewonnen oder verloren, und das Menü führt die fünfte Waffe eines Platzes nur mit gesetzter Variable, in Crime War und in Precinct Assault.

| Waffe | Einsatz | Weg nach den Skripten |
|---|---|---|
| Grenade Launcher | M2 | beide Flamingos zerstören (kein Zielerfassen, der Mörser trifft), dann den hintersten der sechs Türme unter dem Gitterboden (Osten 127, Süden 69, Aktor 171). An seiner Stelle erscheint die Station unter dem Gitter, erreichbar, sobald das Gitter spät im Einsatz nachgibt |
| K-9 Drone | M4 | die Station steht von Anfang an im Kanal hinter dem Nebel am Kartenrand, als Hover hinfahren |
| Riot Shield | M6 | den Schalter (Auslöserbox 286) mit der Aktionstaste drücken, dann eine der beiden Tafeln (Aktoren 137, 173) zerstören. Die Station erscheint |

Der Test `the_secret_weapons_are_found_and_the_saved_game_keeps_them` findet alle drei mit Spielereingaben (auf den Umwegen unverwundbar durch den PC-Cheat). In M6 wird die Figur vor jede der drei Stellen gesetzt, weil es für diesen Einsatz noch keine Route gibt.

**Bug Hunt.** Freigeschaltet, wenn Sky Captain auf **fünf** Karten (auch La Cantina) bis Stufe 10 besiegt ist, nicht auf vier. Der Spielstand hält das fest.

**Cheats PC.** Die Tasten F1 bis F4 werden als Ziffern einer Zahl gelesen, F5 wendet sie an. Ein bekannter Code bleibt stehen (F5 wirkt noch einmal), vor dem nächsten braucht es F6. Ein unbekannter Code wird verworfen. Wirkung: Panzerung, Munition und Verstärkungen wie beschrieben, "Unverwundbar" heißt auch, dass keine Munition verbraucht wird, "Nächste Mission" gewinnt den Einsatz bzw. das Match, der Supersprung hebt alle Sprünge um ein Drittel, "schwarz" verschiebt die Textur des Walkers. Alle Wirkungen enden mit dem Einsatz. Nur ein Spieler, nicht im Netzspiel.

---

# Durchspielen: der Autopilot

Der Autopilot spielt alle acht Einsätze (`M2C`, `M3A`, `M3B`, `OV`, `M1A1`, `Un`, `LAX1` mit `LAX2` und `M4A1`) vom Start bis zum Sieg, nur mit dem, was ein Spieler hat: Tasten und die Drehung von Maus oder Stick. Kein `place`, kein gesetzter Zustand. **Ohne Hilfen:** alle Routen. Der Walker nimmt Schaden, Aktoren sind fest, ein Tod zählt als Fehlschlag. Die Stufe ist normal, nur Einsatz 5 läuft auf leicht (Grund im Abschnitt Hell's Gate Prison). Die Kontaktregeln selbst prüft `tests/test_sim.cpp`.

## Aufruf

```
uv run --no-project python -I tools/build.py --filter the_autopilot_wins
```

Oder mit dem fertigen Programm, mit den Spieldaten im Ordner aus `-data`:

```
futurecop.exe -data <Ordner> -level M2C -play -script tests/playthrough/01_griffith_park.route
futurecop.exe -data <Ordner> -level M3A -play -script tests/playthrough/02_zuma_beach.route
futurecop.exe -data <Ordner> -level M3B -play -weapons 0 3 0 -script tests/playthrough/03_la_brea_tar_pits.route
futurecop.exe -data <Ordner> -level OV -play -weapons 0 2 2 -script tests/playthrough/04_venice_beach.route
futurecop.exe -data <Ordner> -level M1A1 -play -difficulty 2 -weapons 2 0 0 -script tests/playthrough/05_hells_gate_prison.route
futurecop.exe -data <Ordner> -level Un -play -script tests/playthrough/06_studio_city.route
futurecop.exe -data <Ordner> -level LAX1 -play -script tests/playthrough/07_lax_spaceport_1.route
futurecop.exe -data <Ordner> -level LAX2 -play -script tests/playthrough/07_lax_spaceport_2.route
futurecop.exe -data <Ordner> -level M4A1 -play -script tests/playthrough/08_long_beach.route
```

Die Tests laufen im Release-Build und unter AddressSanitizer (je Einsatz etwa 45 s bzw. 2 bis 4 min), nicht in der Leckprüfung: deren Debug-Build braucht für einen über fünf Minuten.

Beides läuft unsichtbar, ohne Ton und ohne Echtzeit. Das Programm endet mit 0, wenn der Einsatz gewonnen ist, sonst mit 2 und der Zeile, die nicht ging. Gleiche Eingaben geben den gleichen Lauf.

Bilder für ein Video: eine Zeile `film <Schritte> <Ordner>` vor die Route setzen, dann liegt alle so viele Schritte ein BMP im Ordner. Aufnahmen sind Spieldaten und gehören nicht ins Repo.

## Die Routen

Die Dateien in `tests/playthrough` werden zur Laufzeit gelesen, Änderungen brauchen keinen Neubau. Sie kennen nur diese Befehle, ein Test ohne Spieldaten weist alles andere ab:

| Befehl | Was der Autopilot tut |
|---|---|
| `goto <x> <z>` | sucht mit der echten Bewegung einen Weg aus Gehen und Springen und läuft ihn; was unterwegs erfasst wird, bekommt die Mini-Gun, ab 40 Trefferpunkten und 3 Zellen Abstand auch Raketen. Findet er keinen Weg, etwa weil ein Fahrzeug davorsteht, wartet er und tritt zur Seite, höchstens fünfmal |
| `kill <Aktor>` | dreht sich hin, wechselt das Ziel, schießt mit Mini-Gun und Mörser, mit Raketen, wenn die Gun leer ist oder das Ziel zäh ist. Ist das Ziel über 12 Zellen weg, schießt er solange auf den nächsten bewaffneten Gegner in Sicht. In einem Kraftfeld läuft er dagegen an. Nach 12000 Schritten gibt er auf: ein Boss, der taucht, ist lange nicht zu treffen |
| `drive <x> <z>` | fährt als Hover geradeaus dorthin und baut vorher um, wenn nötig. Er sucht keinen Weg, die Route nennt die Kurven |
| `blast <Aktor>` | wie `kill`, aber immer auch mit der Heavy-Waffe |
| `clear <Schritte>` | kämpft mit allen Waffen gegen den nächsten Gegner in Sicht und weicht dabei seitlich aus, bis so viele Schritte lang keiner mehr zu sehen ist |
| `thrift` | ab hier schießt er nur noch, wenn die Schusslinie zum Ziel frei ist |
| `save` | ab hier hebt er die Munition der Heavy-Waffe für `blast` auf |
| `hold <Tasten> <Schritte>` | hält Tasten, etwa die Aktionstaste an einer Station |
| `cheat <1 bis 4 ...>` | tippt den PC-Cheat mit F10 und diesen F-Tasten (erst F6, am Ende F5); scheitert bei unbekanntem Code |
| `tough` | ab hier nimmt der Walker keinen Kampfschaden mehr und kein Aktor hält ihn auf. Zum Messen, keine Route nutzt es |
| `won` | scheitert, wenn der Einsatz nicht gewonnen ist |

## Weg durch Griffith Park

Alles **belegt** durch den Test (die Route läuft durch, er prüft auch die vier Meldungen zu Mauer und Schaltern), die Bedeutung der Aktoren ist aus ihren Skripten gelesen. Die Farben der Strahlen sind an Bildern der Engine abgelesen.

| Abschnitt | Was nötig ist |
|---|---|
| Start im Süden | Sperre 92 zerschießen |
| Westen | Generator 166 zerstören, seine Kette aus Skripten räumt die Sperre nach Norden (14, 17) |
| Unterboss | Auslöser 159 weckt die Panzer des Spawners 117. Der dritte zerstörte bringt nach 5 s die Untertasse (Spawner 462). Unter halber Panzerung schützt sie sich und stürzt ins Tor: die Mauer 178 fällt |
| Nordweg | die Laser im Graben nördlich der Geschütze halten den Walker auf: durch den Hof und über die Dächer zur Panzerung an der Westmauer (Station 220) |
| Hof | durch das Tor, das Gunship 81, Reparatur an Station 104 |
| Roter Schalter | Box 576 ruft den Aufzug 518, oben Auslöser 97 mit dem Schalter 435: die roten Strahlen 429, 433 und 436 gehen aus |
| Blauer Schalter | hinter dem Tor Aufzug 484 (Ruftaste 552) aufs Dach, über die Dächer nach Osten zu Auslöser 190 mit dem Schalter 448: die blauen Strahlen 246, 417 und 472 gehen aus |
| Grüner Schalter | Auslöser 449 mit dem Schalter 475 im Nordosten: die grünen Strahlen 502 und 507 gehen aus |
| Vor der Sternwarte | dort zu stehen (Auslöser 634) nimmt den Türmen 345 und 110 den Schutz |
| Türme | 345 vom Auslöser aus, 110 von Westen |
| Boss | Kanone 358 von der Kante nördlich der Senke, sechs Sekunden nach ihrem Tod ist der Einsatz gewonnen |

Alle Schalter und Aufzüge nehmen die Aktionstaste (`hold action 1`). Die Route nimmt Panzerung an den Stationen 421, 220, 104 und 637 (bei der Sternwarte). Turm 110 fällt durch den Mörser, den der Unterboss übrig lässt, dann füllt ihn die Station 743 (nur einmal) für Turm 345. Am tiefsten steht die Panzerung bei etwa 27 Prozent, am Ende sind es etwa 58.

Die Kanone lässt sich erfassen wie im Original (`kampf.md`), ihre Schildblätter nicht. Aus der Senke verdeckt eine Kante die Schusslinie, deshalb steht der Walker oben (am Original nachgemessen: dort trifft die Mini-Gun, aus der Senke nicht).

**Abkürzung, die die Route nicht nimmt:** mit zwei Sprüngen bei (111, -77) kommt der Walker am Unterboss vorbei in den Hof. **Die gibt es im Original auch** (am laufenden Original gemessen): ein Sprung aus dem Stand führt aus dem Gang auf den Block der Höhe 1, der zweite auf das Sims der Höhe 2 läuft Schritt für Schritt wie in der Engine. Die Engine weicht hier nicht ab. Nach `spielablauf.md`, Abschnitt 5, sind Abkürzungen für den Autopiloten tabu.

## Weg durch Zuma Beach

Alles **belegt** durch den Test, er prüft auch, dass kein unbekanntes Skriptbyte und keine Nachricht ohne Wirkung in der Ausgabe steht. Waffen: die der Voreinstellung (Mini-Gun, Hellfire, Mörser).

| Abschnitt | Was nötig ist |
|---|---|
| Highway | der Einsatz beginnt als Hover, der Autopilot baut zum Walker um |
| Tor | Generator 91 zerstören, die Torhälften 22 und 23 schwenken auf |
| Panzerzone | die Panzer 182, 183 und 251 vom Tor aus, danach Panzerung |
| Arena | die vier Anlagen 58, 140, 69 und 70 schalten den Magneten ab |
| Lockdown | die Schalter 222, 224, 298 und 153 öffnen die Türen nach Osten |
| Fahrzeugzone | die Flieger 85, 36 und 40, dann die Panzer; das Tor zur Panzerung öffnet, wenn alle sechs der Gruppe 57 gefallen sind; Munition, verstärkte Raketen und Panzerung von den Stationen |
| Öfen | Schalter 248 stellt die Flammen ab |
| Unterboss | der Riesenpanzer; der Gitterboden bricht mit ihm weg, der Spieler fällt in den Tunnel |
| Turm | Schild 198, Schaft 199 von der oberen Ebene, dann die fliegende Kanzel 288 |

Die Stationen sind fest und stehen in einem Graben: der Walker läuft von der Seite heran und drückt, bis sie dient. Panzerung von 117, 176 und 150, die Mini-Gun von 305 und 229, Raketen von 306, 297 und 201. Am tiefsten steht die Panzerung am Ende, bei etwa 21 Prozent: Änderungen an Schaden, Wegen oder Gegnern können die Route brechen. Jede Versorgungsstation dient hier nur einmal.

## Weg durch La Brea Tar Pits

Alles **belegt** durch den Test, er prüft auch die Ausgabe auf unbekannte Skriptbytes und Nachrichten ohne Wirkung. Waffen: Mini-Gun, Fusion Torpedo, Mörser (`-weapons 0 3 0`), wie sie ein Spieler im Menü wählt.

| Abschnitt | Was nötig ist |
|---|---|
| Ufer | Wächter 325, 13 und 14, dann der Schalter am Tor |
| Strand | 102, 93 und 132, Panzerung |
| Torprüfung | als Hover in einem Zug durch sechs Tore. Jedes (Auslöser 122, 117, 147, 227, 238, 235) bleibt nur 15 s offen, alle müssen zugleich offen sein, der Autopilot braucht 377 Schritte. Danach zu Fuß zum Schalter am Aufzug |
| Obere Hallen | Schalter vor der breiten Brücke, der Panzer 119 von oben |
| Pumpen und Stampfer | sie sind fest und schieben abwechselnd in den Gang, der Autopilot wartet und geht von Lücke zu Lücke |
| Südhalle | 293 einzeln; Box 287 ruft 286, 290, 291 und 296 auf einmal, sie werden von der Hallenmitte aus beschossen |
| Wasserrad | es trägt den Walker in den Südhof |
| Tempel | vier Statuen (228, 248, 414, 410) und ihre Schalter, dazwischen als Hover über die Rampen |
| Schrein | vorab die Wächterstatue 322 von der Seite; die Statue 346 davor muss gefallen sein, dann ist der Weg zum Lift frei. Der Schalter gibt den Lift 250 frei, er fährt auf die Aktionstaste |
| Laufsteg | als Hover mit Anlauf über das Ende |
| Boss | Panzerung oben, die Gegner am Fuß der Rampe, dann die Priesterin 84 von der Tür aus |

Panzerung von den Stationen 381, 267, 82 und 355, Spezial von 53, Torpedos von 354. Am tiefsten steht die Panzerung am Ende, bei etwa 22 Prozent, und es sind nur noch Schüsse der Mini-Gun übrig.

## Weg durch Venice Beach

Alles **belegt** durch den Test, er prüft auch die Ausgabe auf unbekannte Skriptbytes und Nachrichten ohne Wirkung. Waffen: Mini-Gun, Hypervelocity Rockets, Plasma Flare (`-weapons 0 2 2`), die neuen dieses Einsatzes.

| Abschnitt | Was nötig ist |
|---|---|
| Startkanal | als Hover zu den drei Schaltern in den Käfigen; vor dem zweiten und dritten liegt eine Sperre (65, 67), die der vorige Schalter langsam versenkt |
| Erste Insel | zu Fuß die Schalter 173, 174 und 171, dann öffnet das Kanaltor |
| Zweite Insel | Schalter 177 auf dem Dach, danach hebt der Autopilot die Raketen für den Boss auf (`save`) |
| Kanal im Westen | Schalter 239 und 244 legen die Brücken um, das Eisentor 472 wird zerschossen |
| Strand | als Hover an den Minen vorbei zum Steg, zu Fuß über die Trennmauer |
| Seitentor | Schalter 608, dann 437: der erste Elektrozaun ist aus |
| Zugbrücke | Schalter 359 senkt sie, der Walker geht darüber, dahinter der Lift 354, er fährt auf die Aktionstaste |
| Dächer | mit einem Sprung über den Kanal zum Schalter 361, dann 448: der letzte Zaun ist aus |
| Kasino | Wächter 66, 432, 310, 306 und 311, Panzerung an beiden Enden des Gangs |
| Boss | Schalter 116 weckt ihn; vorher die Verstärkungen am Kai (504 und 299). Er zieht Runden um das offene Wasser, der Autopilot steht als Hover in deren Mitte bei (88, -137) |

Panzerung von den Stationen 266 (am letzten Zaun) und 184 (Ende des Gangs), dazu die Verstärkungen 504 und 299 am Kai. Am Ende bleiben etwa 28 Prozent Panzerung. Munition gibt es auf dieser Karte an keiner Station, nur Verstärkungen. Die Yacht, der Hubschrauber und die geheime Drohne bleiben aus.

## Weg durch Hell's Gate Prison

Alles **belegt** durch den Test, er prüft auch die Ausgabe auf unbekannte Skriptbytes und Nachrichten ohne Wirkung (offen ist nur die 91 an den Wärter). Waffen: Gatling-Laser, Hellfire, Mörser (`-weapons 2 0 0`), Stufe **leicht** (`-difficulty 2`).

| Abschnitt | Was nötig ist |
|---|---|
| Start im Süden | als Hover nach Westen zum Gefängnis, dann zu Fuß |
| Verladeplattform | Lift 67 hoch, die drei Schalter, nach dem letzten fährt das Shuttle 144 los und öffnet die Tore |
| Sporthof | ausweichend räumen (`clear`), auch die vier Figuren um den Wärter, er läuft an seinen Platz und gibt Lift 63 frei |
| Zurück zur Plattform | Panzerung an Station 107, über Lift 67 zur Verstärkung der Gatling an Station 54 |
| Obere Ebene | Box 330 gibt Lift 249 frei, bei Box 266 kommen die zwei Flugzeuge |
| Dach | Lift 98 hoch, das Flugzeug 53 nimmt das Kraftfeld weg, dann Panzerung an Station 90 |
| Dachrunde | die Trupps 96, 218, 220, 221 und 38 aus der Distanz, um den Südwesten und an der Nordwand nach Osten |
| Vor dem Boss | die Trupps 203 und 321 von der Ecke (145, -91) aus, danach Panzerung an Station 132 |
| Boss | bei (124, -144) kommen die drei Gunships, das erste abzuschießen bringt die anderen in Reichweite |

Am tiefsten steht die Panzerung vor Station 132, bei etwa 8 Prozent, am Ende bleiben etwa 21 Prozent. Die Stationen geben erst etwas, wenn der Walker gerade auf sie zugeht. Lift 98 fährt nur einmal: wer von den Dächern auf die Ebene von Station 104 fällt, findet keinen Weg zurück (so lief es beim Autopiloten).

**Warum nicht normal:** dort haben die Gunships 1000 statt 800 Trefferpunkte, und Station 104 und die Munition 293 fehlen. Eine auf normal abgestimmte Fassung der Route brachte den Walker mit etwa 80 Prozent Panzerung zum Boss. Der Kampf kostet einen stehenden Walker dort an jedem versuchten Platz mehr als 100 Prozent (gemessen mit `tough`), und beim Ausweichen mit `clear` stirbt er. Der Autopilot schafft es dort noch nicht, für einen Spieler sagt das nichts.

## Weg durch Studio City

Alles **belegt** durch den Test, er prüft auch die Ausgabe auf unbekannte Skriptbytes und Nachrichten ohne Wirkung. Waffen: die der Voreinstellung, Stufe normal. Der Walker verliert unterwegs Panzerung und füllt sie an vier Stationen auf, am Ende bleiben ihm über 90 Prozent.

| Abschnitt | Was nötig ist |
|---|---|
| Start | die vier Kontrolltürme 56, 341, 338 und 340 |
| Kanalisation | die zwei Lifte, Panzerung an Station 44, dann der Schalter des Haupttors |
| Pilzmeer | in kurzen Schritten am Strahl bei x 157,8 vorbei, Panzerung an Station 124, Golem 243 von einem Platz aus, an dem er den Walker nicht trifft |
| Lava | Schalter auf Türmen über Lifte und Teleporter, dann lädt der Haupt-Teleporter. Auf seine Platte geht es mit einem Sprung über den Graben |
| Vier Eckschalter | vorher Mörser an Station 245, die Wartezeiten sind auf die Runde der fahrenden Plattformen eingestellt |
| Schloss | Munition an Station 560, der Schalter 291 neben dem Tor öffnet es. Zu den drei Schaltern als Hover: die Pfosten daneben sind unzerstörbar, treffen ihn aber nicht. In der Mitte der Halle steht etwas Festes, der Weg geht außen herum |
| Vor der Insel | die drei Schalter öffnen die Lasersperre 82 und 160 im Westen des Hofs, dahinter Panzerung an Station 109, stärkere Raketen an Station 108 |
| Insel | Golem 461 von Westen, neben der Panzerungsstation 70, die für danach aufgehoben wird. Von Osten tötet er den Walker. Der Generator 151 fällt dabei mit |
| Boss | als Hover nach Westen, ohne unterwegs zu schießen, dann mit Raketen |

## Weg durch LAX Spaceport

Der Einsatz hat zwei Karten, jede hat ihre Route und beginnt am eigenen Start. Alles **belegt** durch den Test `the_autopilot_wins_mission_7`, er prüft auch die Ausgabe auf unbekannte Skriptbytes und Nachrichten ohne Wirkung. Waffen: die der Voreinstellung, Stufe normal.

| Abschnitt | Was nötig ist |
|---|---|
| Teil 1, Höfe | die Schalter in den zwei Höfen in der Reihenfolge, in der sie aufleuchten (181, 52, 218, 214, 337, 336, 333, 39): jeder schaltet Laser vor dem nächsten ab. Danach Panzerung (Station 16) |
| Teil 1, Mauer | die vier Generatoren 91, 119, 134 und 57, erst die Geschütze an den Gruben im Osten, dann die Sperre 128 in der Lücke der Mauer und Panzerung (Station 103). Am Ende des Teils bleiben etwa 73 Prozent |
| Teil 1, Insel | die Rampe hinauf, von der Insel in die Lücke springen, die zwei Schalter, die zählen, der dritte vor dem Katapult |
| Teil 1, Katapult | als Hover in das Feld: die Box 6 gewinnt den Teil, Teil 2 lädt |
| Teil 2, Wasser | als Hover den Träger 134 im Kanal abschießen, Panzerung an Station 125, dann um die Mauern nach Osten auf die Box der Schleuse, die sich füllt (300 Schritte warten) |
| Teil 2, Norden | auf dem gehobenen Wasser an der Sperre vorbei (Aktor 38), im Norden nach Westen |
| Teil 2, Dächer | als Walker mit dem Lift 222 hinauf und über die Brücke. Dahinter versperrt die Kiste 178 den Gang nach Westen, also zurück nach Osten: an der Mauer entlang zur Box 425, die den Lift 405 in Gang setzt, über den Lift 268 zur Box 46 für den Lift 143, dabei Panzerung an Station 126 |
| Teil 2, Hangar | über die Stege und den Jet nach Süden, die Brücke nach Westen, die Türme 314 und 163 |
| Teil 2, Arena | die Kisten 172, 185 und 85 zerschießen: darunter liegen Panzerung (Stationen 208 und 207) und Raketen (Station 48). Dann die Box 177, die den Boss weckt |
| Teil 2, Boss | das fliegende Restaurant, Aktor 255, 5000 Trefferpunkte. Ausweichend kämpfen (`clear`), bis es außer Sicht ist, dann an die Stationen, zuletzt `blast`. Am Ende bleiben etwa 36 Prozent Panzerung |

Teil 1 endet im Spiel mit dem Sieg über die Box, Teil 2 mit dem Boss. Erst der zweite Sieg zeigt den Film der Zone (Test `winning_mission_7_goes_on_to_its_second_part`). Mit `-level LAX1` schaltet die Engine nach dem Sieg selbst auf `LAX2` um, die Zeile `won` am Ende der Route gilt dann für diesen Wechsel.

## Weg durch Long Beach

Alles **belegt** durch den Test `the_autopilot_wins_mission_8`, er prüft auch die Ausgabe auf unbekannte Skriptbytes und Nachrichten ohne Wirkung. Waffen: die der Voreinstellung, Stufe normal. Der Einsatz beginnt als Hover im Wasser. Am Ende bleiben etwa 65 Prozent Panzerung, 13 Raketen und keine Schüsse der Mini-Gun.

| Abschnitt | Was nötig ist |
|---|---|
| Ufer | über das Wasser zur Rampe, der Schalter am Lift und der obere Schalter |
| Lockdown | alle Fässer im Kessel, auch die, die die Lader nachlegen |
| Kanal | Munition an der Station im Osten, als Hover zum Turm im Wasser (Aktor 399) |
| Brücke | mit dem Lift aus dem Wasser hinauf, der Schalter auf der Brücke |
| Silos | die vier Satelliten durch die Fenster |
| Zentrum 1 und 2 | die Schalter, die Kegel der Straßen verschwinden |
| Cyborg-Zone | 40 Cyborgs, dann die Königin (162), über den Pier zum Zentrum 3 |
| Cyborg-Fabrik | auf den Bändern unter den Balken 476 und 279 ducken, über 308 und 477 springen. Zwei Lifte hinauf, unter den Pressen durch, dann an den sechs Stampfern in einem Zug vorbei: die Wartezeiten sind auf ihre Takte eingestellt |
| Zentren 4 und 5 | die Schalter. Die drei Stationen östlich (Mörser 64, Raketen 61, Panzerung 9) füllen nur einmal und bleiben für den Boss stehen |
| Dynamos | 473 und 270 von außen über die Mauer. Der dritte (429) steht in einer Nische außerhalb des Hofs, offen nur nach Norden: am Kanal um den Hof herum und zurück |
| Treppe | fällt 429, heben sich südlich des Hofs drei Platten zu Stufen. Vorher an die drei Stationen, dann hinauf, auf die Mauer springen und in den Hof. Das Tor 418 ist von außen zu |
| Boss | Box 401 öffnet das Tor und weckt die Konsole 203, danach kommen 412 und 400. Vor der letzten durch das Tor hinaus zur Panzerung an Station 19 |

Der Platz vor jeder Konsole entscheidet: 412 kostet von `86 -84` etwa 40 Prozent Panzerung, von `88 -79.3` überlebt der Walker sie nicht. Die Raketen gehen nur auf die Konsolen (`save`, dann `blast`), sonst verbrauchen die kleinen Flieger sie und für die dritte bleibt zu wenig. Mit `tough` ging der Walker durch das geschlossene Tor in den Hof, die Treppe brauchte er deshalb nicht.

## Grenzen des Autopiloten

- Er plant keine Aufzugfahrten und keinen Weg als Hover: `drive` fährt nur geradeaus.
- Stürze mit Schaden, Wasser und tödlicher Boden gelten als kein Weg.
- Bewegungen fester Aktoren kennt die Wegsuche nicht, und ein Ziel in einem festen Aktor erreicht sie nie: die Route nennt Punkte daneben. Findet sie keinen Weg, sucht sie minutenlang.
- Er weicht Schüssen nicht aus. Die Route hält, weil Reparaturstationen am Weg liegen.

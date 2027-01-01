# Crime War, Missionen 5 bis 8

Teil von [spielablauf.md](../spielablauf.md).

### M5: Hell's Gate Prison
- **Lage und Auftrag:** Ein Profikiller sitzt im Hochsicherheitsgefängnis in der Wüste. Seine Terrorgruppe „Apocalypse“ hat das Gefängnis übernommen, um ihn zu befreien. Er darf nicht entkommen.
- **Neu:** Gatling Laser. Empfohlen: Concussion Beam, Mörser oder Flare. Farbstimmung Wüstenorange.

**Ablauf**
1. Start als Hover am Gefängnisrand, Außentürme zerstören (Gefängnistürme sind feindlich). Panzershuttles (bewaffnete Schwebebusse) sind der einzige Zugang.
2. Die unzerstörbaren Doppeltore öffnen nur, wenn ein Shuttle herausfährt: durchschlüpfen. Zwei Tore nacheinander, dazwischen auf neue Shuttles warten.
3. Hof: grüne Exoskelett-Soldaten, harmlose rote Kleinflugzeuge, endlos nachkommende fliegende Soldaten im Rücken.
4. **Drei Prototyp-Walker** (grau, dünn, schmerzhafte Lenkraketen, Minen helfen). Der dritte steht hinter einem Wrack unter der Brücke. Seine Explosion zerstört ein Shuttle und versperrt den Weg.
5. Liftbereich mit geparkten Shuttles: **drei Schalter im 2. Stock**: großer Lift, Weg zum Gatling-Power-up, Shuttle-Start für das nächste Tor.
6. **Sporthof:** unbewaffnete Häftlinge in Gelb stürmen zum Tor. Den überlebenden Wärter in Blau retten, er bedient den Lift in den 2. Stock. (Was bei seinem Tod passiert: unbekannt.)
7. Enge Zellengänge, aus den Zellen kommen beim Näherkommen Terroristen.
8. Übergang über den Shuttle-Startplatz, ein Abkürzungslift wird aktiv, 3. Stock. Ein Mörserziel am Ende des Felds beseitigen.
9. **Unterboss:** zwei große grüne Flugzeuge mit Wachen auf dem Dach.
10. **Dächer:** Abkürzungslifte, zwei gegenläufige Windturbinen, getaktete senkrechte Flammendüsen in Dreiergruppen. Zone mit Verbündeten (Blau mit Gold freundlich, Grün mit Silber feindlich, nicht auf Blau schießen), endloses Skript-Gefecht, ein Verbündeter schaltet einen Lift zum Special-Power-up frei.
11. Ein Sanitätsflugzeug mit dem Terroristenführer flieht zur Mitte, Verfolgung über die Dächer. Ab hier sind Stürze tödlich. Nicht mehr zum Boden zurückkehren.

**Boss: grüne Gunships**
- Widerspruch zur Zahl: zwei (W1, W3) oder 3 bis 5 je nach Schwierigkeit (W2).
- Laser und abschießbare Lenkraketen. Sie fliegen außerhalb des Bildes, nach Radar (rote Rauten) orientieren.
- Mit Mörser oder Flare den Bauch treffen, möglichst wenn das Ziel senkrecht darüber steht.
- Abschlussvideo: Duell im Westernstil mit dem Anführer.

**Abgleich**
- **Reihenfolge, in Aufnahmen gesehen:** zwei Gefängnistore, alte Prototyp-Walker, drei Schalter an der Verladeplattform, Sporthof, Wärter gibt den Lift frei, Zellenblock, Flugzeuge auf dem Dach, Gefecht mit Verbündeten, Direktor nennt die Krankenstation (Nordosten, oben), Sanitätsflugzeug flieht zur südlichen Landebahn, Boss.
- Die drei Schalter der Plattform haben keine feste Reihenfolge: V1 und V2 drücken sie verschieden.
- **Boss, Zahl der Gunships:** Auf EASY sind es drei (R2). In V2 (Stufe nicht genannt) explodieren mindestens vier. Das passt zu W2 (3 bis 5 je nach Stufe) und widerlegt die Zahl zwei aus W1 und W3 für diese Läufe.
- **Falle:** Die Maschinen kommen nacheinander angeflogen. Wer eine verfehlt, muss auf ihre nächste Runde warten (R2). Eigene Springminen verletzen mit, ein Schritt über die Kante ist tödlich (R2).
- **PC gegen PS1:** Kein Unterschied an Wegen und Bauwerken gesehen. Einzelne Türme an den Wänden fehlen im PC-Bild, sie stehen aber in den PC-Kartendaten (zerstörbar).

**Belegt an den Daten (`M1A1`)**, Nummern sind Aktornummern:
- **Unterboss:** Box 266 (146 / -121) bringt die Dachflugzeuge 53 und 312 (je 1000 Trefferpunkte) und das Kraftfeld 380. Der Abschuss von 53 schaltet den Lift 237 frei und entfernt das Kraftfeld.
- **Boss:** Box 85 (124 / -144) bringt die Gunships 82, 25 und 168, jedes genau einmal. Jedes zählt bei seinem Tod Flag 4 hoch, ab 3 ist der Einsatz gewonnen. Es sind auf dem PC also auf jeder Stufe drei. Die Stufe ändert die Trefferpunkte: schwer 1500, normal 1000, leicht 800.
- **Stationen nur auf leicht:** die Panzerung 104 und die Munition 293 gibt es nur, wenn die Stufe leicht ist. Stationen kommen nach der Benutzung nicht wieder.

**Am Lauf der Engine belegt** (`the_autopilot_wins_mission_5`, Stufe leicht, mit Kampfschaden):
- Der Weg: Lift 67 zu den drei Schaltern, das Shuttle öffnet die Tore, im Sporthof die vier Figuren um den Wärter abschießen, dann läuft er an seinen Platz und gibt Lift 63 frei. Oben Box 330 (Lift 249), Box 266, Lift 98 aufs Dach, das Flugzeug 53 und das Boss-Feld 85.
- **Die Figuren um den Wärter** (276, 277, 279, 280) sind Team 0, der Walker Team 31: beide Programme erfassen sie. **Am Original** gelesen (`tools/oracle/scenarios/hell.txt`, Team-Byte des Objekts).
- **Stürze** vom Dach töten (`a_fall_from_the_roof_of_mission_5_kills`).

**Offen:** die Animation des Wärters (Nachricht 91, `formate.md`); auf normal verliert der Autopilot gegen die drei Gunships ([durchspielen.md](../durchspielen.md)).

### M6: Studio City
- **Lage und Auftrag:** Ein ehemaliger Rüstungsentwickler, durch Selbstversuche mutiert, lebt im Untergrund, baut mit Atommüll eine Mutantenarmee und will L.A. mit einem plutonioaktiven Gift auslöschen.
- **Neu:** Shockwave Generator. Farbstimmung rot/grün.

**Ablauf**
1. Start in einer stillgelegten U-Bahn-Station, Mutanten in giftgrünen Anzügen. **Vier Kontrolltürme** zerstören, die grünen Laserbarrieren fallen. Plattformsprünge (Abfluss darunter), Schwebelifte.
2. Lift hoch auf die Laufstege, hinunter in die Kanalisation, an der Gabelung rechts, mehrere Schalter und Lifte.
3. Untergrundstadt: große orange Spinnen, Netze, hoher Gitterweg, ein Lift mit Wartezeit, Türme auf den Laufstegen. Lift im Nordwesten, über den Laufsteg den Laserzaun überqueren, **Schalter** bei den südlichen Gebäuden öffnet das Lasertor.
4. Oberfläche mit vielen Kreaturen (Menschenmenge).
5. Strahlenmeer mit grünem Dunst: über achteckige orange Pilze springen (Stehen im Sumpf zieht Energie), Fledermäuse.
6. **Unterboss 1: Leibwächter**, großer grüner Stein- oder Lehmgolem, je Hand ein anderes Geschoss, unbeholfen, kann hängenbleiben. Hit and run.
7. Uferplattform mit Menschenmenge und Special-Power-up. Lachende Clownbuden mit zigarrenartiger Kanone.
8. **Lavazone:** schmale Wege, Schiebegitter, die in die Lava drücken, Türme auf U-Gestellen, zerstörbare Glaskuppeln mit Ventilatoren. Blaue Teleporter mit gelben Ringen (weißer Blitz).
9. Jeder Teleporter führt zu einem Turm mit Lift und Schalter. Der Schalter legt den Teleporter still, manche öffnen Tore, andere laden den Haupt-Teleporter (Leuchtkugel, dann vier Ringe).
10. Zweite Lavahälfte: Zentralplattform, zwei fahrende Plattformen, Pendelaxt, **vier Eckschalter** über langsame 1-Feld-Platten, darunter vier Rettungslifte. Haupt-Teleporter aktivieren.
11. Zurück auf Kanalisationsebene in eine Fußsoldaten-Menge. Rechts am Schloss kleine Öffnung, Schalter, Schloss betreten. Versteckte kleine Tür im Winkel zweier Gänge.
12. **Schloss:** spiralförmig zur Mitte, drei lange rechtwinklige Gänge mit abwechselnden Geschossen von links und rechts (Widerspruch: Plasmakugeln oder Flammenstöße), je ein Schalter am Ende. Alle drei öffnen den Laserzaun. Vorratssims links. Ein Sturz hier bedeutet Pilze und Lava erneut.
13. **Endgebiet:** offenes Strahlenmeer (als Hover sicher). Am Rand entlang, rechts durch zerstörte Gebäude und einen Hügel. **Unterboss 2:** zweiter Golem auf Gitterrosten (von der Innenseite überraschbar). Fliegende Soldaten, große Raketen und Tanks mit grüner Flüssigkeit am Ufer (Deckung, zerstörbar).

**Boss: der mutierte Wissenschaftler** als riesiger Rumpfroboter, watet im Strahlenmeer und feuert aus beiden Armen.
- Erst die Chemiebehälter bzw. Raketen am Ufer zerstören. Als Hover in den Rücken fahren. Laut W1 betäuben ihn ein bis zwei Concussion-Beam-Treffer.
- Abschlussvideo im Dunkeln: der Mutant mit vielen Armen wird festgenommen.

**Geheimnis Riot Shield (zwei Schritte)**
1. Nach Abschalten aller Türme und Laser den scheinbar nutzlosen Schalter hinter dem Lasertor rechts vom Start drücken.
2. Eine der beiden Werbetafeln mit dem Football- bzw. Fußball-Champion zerstören (eine kurz vor der Lavazone, eine am anderen Ufer). Dann zum rechten Rand des Pilzmeers zurück, durch die Lücke zwischen Wand und Berg, hinter einem Gebäude liegt das Power-up mit Blitzen.

**Abgleich**
- **Reihenfolge, in Aufnahmen gesehen:** vier Kontrolltürme, Kanalisation, Lifte, Hauptlasertor, Pilzmeer, Leibwächter, Lavazone mit Teleportern, vier Säulen laden den Haupt-Teleporter, Platz vor dem Schloss, drei Schlossschalter, Lasertor aus, Strahlenmeer, Boss.
- **Schlossgänge:** In V2 rollen einzelne glühende Kugeln durch die Gänge, keine Flammenstöße. Je Gang steht am Ende ein roter Schalter, der grün wird. Damit ist der Widerspruch für diese Fassung (PS1) geklärt.
- **Boss:** Berührung richtet sehr hohen Schaden an (R1, R2). Er taucht an wechselnden Stellen auf: erst feuern, wenn er steht (R1).
- **Falle Riot Shield:** Die Werbetafel zählt nur, wenn der Schalter hinter dem ersten Lasertor vorher gedrückt wurde (R1, W1).
- **Falle Absturz:** Sehr tiefe Stürze töten, mittlere kosten Panzerung, die beim Boss fehlt (R1).
- **PC gegen PS1:** Kein Unterschied an Wegen und Bauwerken gesehen. Eine Werbetafel und eine Glaskuppel fehlen im PC-Bild, beide sind zerstörbar.

**Belegt an den Daten (`Un`)**, Nummern sind Aktornummern:
- **Teleporter** (Klasse 29): 31 führt zum Turm des Schalters 78. Den Haupt-Teleporter 58 schaltet ein Skript mit Nachricht 70 ein, er führt in den Raum der vier Schalter.
- **Schlossschalter:** an jedem stehen zwei Pfosten, die geradeaus schießen (`kampf.md`), es sind Geschosse, keine Laserbalken.
- **Zweiter Golem und Generator:** Golem 461 ist ein Spawner, Aktor 151 ein Prop daneben. Sind beide zerstört, gehen die Sperren 104 und 466 auf.
- **Boss:** Spawner 450. Sein Tod gewinnt den Einsatz nach einem Countdown.

**Am Lauf der Engine belegt** (`the_autopilot_wins_mission_6`, Stufe normal, mit Kampfschaden):
- Der Weg: vier Kontrolltürme, Kanalisation und Lifte, der Schalter des Haupttors, Golem 243, die Lava mit ihren Teleportern und Schaltern, die vier Eckschalter, die drei Schlossschalter, durch die Lasersperre im Westen des Hofs und von Westen zum zweiten Golem, als Hover zum Boss.
- **Zweiter Golem und Boss vom Wasser aus** kosten die ganze Munition. Von Osten her an Land tötet der Golem den Walker. Die Route kommt deshalb von Westen, mit den stärkeren Raketen von Station 108, und steht neben der Panzerungsstation 70.
- Den Schalter 147 auf dem schmalen Steg braucht der Sieg nicht.

**Offen:** Kampfschaden auf dem Weg ist im Durchspiel ausgeschaltet. Das Geheimnis um den Riot Shield ist nicht geprüft.

### M7: LAX Spaceport
- **Lage und Auftrag:** Ein Professor und seine skrupellose Forschergruppe machen Menschen zu Monstern und haben mit Bandenresten den Weltraumhafen besetzt.
- **Neu:** Fusion Torpedo. Empfohlen: Plasma Flare (fliegender Boss). Farbstimmung dunkelblau.
- Zwei Teile mit getrennten Leveldateien.
- **Belegt an den Daten:** `LAX1` und `LAX2` (Container `LdLAX2`, Film `po_space`), der Wechsel kommt ohne Film dazwischen (Programm `0x40a670`).

**Teil 1: Gebäude, Turm, Rollfeld**
1. Gebäudelabyrinth mit Plasmabarrieren. **Rote Schalter** werden grün und entfernen die Barriere, gelbe sind zunächst gesperrt. Ein defekter Schalter schließt einen Durchgang (Umweg).
2. Gegner: „Fernseher“-Türme (Kasten mit Schiebeklappen und zwei blauen Augen), endlos nachkommende orange Breitflügel-Flieger. Polizeiwagen setzen verbündete blaue Soldaten ab.
3. Hinter der Wand links der letzten großen Barriere: vier Glasgeneratoren in Rautenform, mit Leitungen verbunden (links hoch zum Parkhaus, von erhöhter Stelle aus). Danach den letzten Schalter drücken.
4. Parkbereich mit Menschenmenge, grüne Gegnerautos, zerstörbare gelbe Taxis und blaue Busse. Special-Power-ups hinter dem Gebäudeteil links der Rampenstraße und am Ort der Generatoren. Glasdachtunnel.
5. **Kontrollturm:** erst die schützenden Geschütze (Satz unten links zuerst: oben, links, unten), dann den Turm mit dem Mörser. Über die Trümmer weiter.
6. **Unterboss:** Gebäude aus vier Segmenten mit je zwei Türmen, nur in fester Reihenfolge zerstörbar, Blätter versperren die Sicht. Ein kleiner Wandturm am Ende öffnet den Weg.
7. **Rollfeld:** elektrische Laderoboter. Ein abschließbarer Hangar mit Mutantenschildkröten und schwarz-orangen Echsen: Freilassen ruft auch Flugsaurier, die Gegner mit Strom angreifen.
8. Schalter für obere und untere Startbahn: unter der Brücke links grüner Schalter, durch den zweiten Tunnel links zum zweiten grünen Schalter (obere Bahn aus), dann am pinken Rundbau der rote Schalter (untere Bahn an).
9. Ans Ende der Bahn, als Hover hinstellen, Countdown 3-2-1, kurz vorwärts: **Katapultstart** über die Mauer ins Hafenbecken. Teil 2 lädt.

**Belegt an den Daten und am Lauf der Engine** (`the_autopilot_wins_mission_7`, Stufe normal, ohne Kampfschaden), Nummern sind Aktornummern:
- **Katapult:** kein Schalter und keine Rampe, sondern ein Kraftfeld (Klasse 31), das ein Spawner hinstellt. Seine Kopie fährt auf einem Weg, und wer im Feld steht, fährt mit (`kampf.md`). Die Box 6 am Ende gewinnt Teil 1.
- **Förderbänder:** Bodenarten 0x20 bis 0x2F tragen den Walker weiter (`formate.md`).
- **Nachricht 67** setzt das Team des Aktors (in LAX1 wendet sie ein Fahrzeug).
- **Teil 1, Weg:** sieben Schalter in zwei Höfen, die vier Generatoren (91, 119, 134, 57), die Sperre 128, von der Insel über der Lücke hinunter, dann zählen zwei Schalter, ein dritter öffnet das Katapult.
- **Teil 2, Weg:** als Hover durchs Wasser zur Box, die die Schleuse füllt (Nachricht 71 an den Spawner 139), über das gehobene Wasser, Sperre 38, als Walker mit dem Lift auf die Dächer, Box 344, dann der Boss 255. Sein Tod gewinnt den Einsatz.

**Offen:**
- Kampfschaden auf dem Weg ist im Durchspiel von Teil 2 ausgeschaltet.
- **Start von `LAX2`, am Original verglichen** (Orakel, `spaceport.txt`, ab dem ersten Schritt): die Blickrichtung stimmt. Hover bei 92,63 / -176,38 in Höhe 0,5, Drehung 1 von 4096, Kamera 29,0 Grad nach unten und ab dem 16. Schritt hinauf auf 46,6 Grad, alles gleich. **Abweichung:** das Auge steht im Original bei 82,87 Ost und 6,75 hoch, in der Engine bei 83,32 und 7,00, nach dem Anstieg bei 78,21 und 15,64 gegen 78,44 und 15,89. Grund: die nachgeführte Kamerahöhe beginnt im Original bei 0, in der Engine auf der Höhe des Walkers (0,5). Das Programm übernimmt sie aus dem Aktor (`0x4464ac`), bevor es ihn auf seinen Boden stellt (`0x446b94`). In der Engine noch nicht umgesetzt. Die übrigen Bilder von `LAX2` sind nicht verglichen.
- Der Countdown am Katapult und die Waffen an den Generatoren sind nicht einzeln gemessen.

**Teil 2: Hafen, Förderbänder, Boss**
1. Schiffe, U-Boote, Bojen, schießende Taucher (nicht anwählbar). Ein Tor am Strand zerbrechen lässt Haie frei, die Taucher fressen. Glas-Unterwassertunnel mit Tieren (Dekoration).
2. Startbahn quer durch den Hafen mit rot-weißen Flugzeugen. **Unterboss:** Kreuzer mitten auf der Bahn, seine Zerstörung bringt den Bahnabschnitt zum Einsturz. Optional ein Fracht- bzw. Zivilboot retten (nur Meldung).
3. **Schleuse:** erst Power-ups holen. Schalter neben dem kleinen Becken, als Hover hineinfahren, Aktion, Wasser hebt. Oben den Wandturm links zerstören.
4. Förderbandzone (dunkel, verraucht): laternenartige Türme an einer Wand (von unten räumen). Lifte werden beim Passieren von Marken aktiv, anfangs nur der in der fernsten Ecke, später weitere als Abkürzungen. Gun-Power-up.
5. **Drei Stealth-Bomber-Raumschiffe** nacheinander: kurze Lifte an den Flügeln, Durchgang durch einen Rumpf, Triebwerke eines anderen feuern periodisch über das Band. Kreuzende Bänder, Rohre zum Überspringen oder Durchducken.
6. Blinkende Sperrkästen mit Polizeiabzeichen (nicht zerstörbar, nicht überspringbar): auf das Gegenband springen. Öfen am Bandende: rechtzeitig abspringen. Lifte darunter retten nur kurz.
7. Um die große LAX-Neontafel herum: Laderoboter, vier Container mit gelbem Dreieck verbergen Reloader (nur durch Rammen zu öffnen). Special-Power-up vor dem Bossraum.
8. Auf einem der zwei Bänder **gegen die Laufrichtung** bzw. vorwärts in die Ecke laufen: der Boss startet.

**Boss: das Turmrestaurant** hebt als Untertasse ab, mit Glaskuppel und vier roten Geschützscheiben.
- Kreist, dazu Jäger und ein Einfrier-Angriff (unklar, ob vom Boss oder den Jägern).
- Mit Plasma Flare die Unterseite treffen. W1: zurückweichen und feuern, er kommt heran.
- Raucht, dann Explosion.

**Abgleich**
- **Reihenfolge Teil 1, in Aufnahmen gesehen:** rote Schalter, Stromquelle, letzte Barriere, Hauptterminal, Kontrollturm, zwei Schalter für die obere Startbahn, ein Schalter für die untere, Katapultstart. Die verschollene Polizeitruppe in der Nähe ist freiwillig.
- **Stromquelle:** Der Funk nennt als Ziel **eine** der Stromquellen und empfiehlt das Parkhaus als erhöhte Stelle. Ob alle vier Glasgeneratoren fallen müssen, ist damit offen.
- **Startbahn:** Die obere Bahn meldet nach jedem der beiden Schalter "aus". Erst nach dem zweiten lohnt der Weg zur unteren.
- **Reihenfolge Teil 2, in Aufnahmen gesehen:** Zivilschiff (freiwillig), Kreuzer, Schleuse, Förderbänder, Ofen, Lagerhalle, Boss.
- **Boss:** Ein EMP friert den Walker ein, der Funk rät zum Abstand (V1, V2). In der Halle liegen Reloader in den vier Ecken: zweimal Panzerung in gegenüberliegenden Ecken, zweimal Munition (R1).
- **Falle Katapult:** Der Start verlangt das richtige Timing nach dem Countdown (Spielerbericht).
- **PC gegen PS1:** Kein Unterschied an Wegen und Bauwerken gesehen. Verglichen über beide Teile.

### M8: Long Beach
- **Lage und Auftrag:** Die Firma MacroBus, ihr Inhaber mit Technik-Kumpanen und der Supercomputer MAL (Mentally Augmented Logic) greifen Bankdaten, Börsenhandel und Sicherheitsfunk an und übernehmen in wenigen Stunden die regionale Wirtschaft. Der Computer will Menschen zu Cyborgs machen.
- **Neu:** Electric Gun. Empfohlen: Shockwave. Farbstimmung hellblau. Statt Musik nur Umgebungsgeräusche. Die Einsatzdatenbank kennt die X1-A nicht.

**Ablauf**
1. Start im Wasser, Landestelle suchen (Unterwasserspinnen, Leichen). Kleine Insel mit Wand-Scheibentürmen (nur in M1 und M8).
2. Schalter am Lift, oben zweiter Schalter: erster Elektrozaun aus. Absprung mit Schaden, durch die Sicherheitsschleuse.
3. **Giftmüll-Lockdown:** mehrstöckiger Kessel mit Rampen. Gelbe krabbenartige Laderoboter verteilen endlos grüne Fässer: alle Fässer schneller zerstören als sie verteilt werden. Beim letzten explodieren alle Lader. Funkmeldungen bei 100/75/50/25 Prozent. Wandtürme mit großen Kugeln.
4. Schmaler Wasserkanal. **Unterboss:** Turm mit Energieschild, abschießbare pinke Lenktropfen. Daran ist der Firmenchef verdrahtet: der Funk bestätigt es (V1 bis V3), W-Quellen nannten auch einen Wissenschaftler. Geschütz von hinten ausschalten, Lift aus dem Wasser holen, hochfahren, Schalter drücken (Lift geht danach kaputt). Power-up am Ende des Wassers.
5. **Vier Raketensilos:** Raketen starten, dann schießen Lasersatelliten verzögert und mit Vorhalt (violette Punkte, blaue Strahlen). In jedem Silo die drehende Leitschüssel zerstören, durch die Fenster von den Außenplattformen. Die abstürzenden Satelliten zerschlagen das nächste Tor.
6. **Autobahnen:** unzerstörbare elektrische Kegel auf Gerüsten sperren Straßen. **Fünf Schalter der Straßenabwehr** (Kontrollzentren mit D-förmigen Glastüren) geben die Sektoren in fester Folge frei (fünf Meldungen in V1 bis V3, die Lösungen zählten vier): Kegelspitzen explodieren, werden grün, die Karte zeigt den Sektor.
   - **Zentrum 1:** über eine Metallrampe.
   - **Zentrum 2 (Testgelände):** vier Kästen mit Dreieckknöpfen fahren Teslatürme aus, die blaue Lenktropfen feuern und wieder einfahren. Vier Wandlampen zählen mit. Sind alle aktiv (auch Beschuss zählt), senkt sich der Boden zum nächsten Zentrum. Die Türme müssen nicht zerstört werden.
   - **Zentrum 3 (Cyborg-Zone, Schalter hinter der Königin am Pier):** zwei Teilgebiete. Alle grünen Cyborgs töten (Nachschub aus Gebäuden), das Tor zum Wartungshof öffnet. Elektrospinnen erscheinen, bis der **Unterboss**, eine gelbe Raupen-„Königin“ in einer Wandnische (langsame, abschießbare Plasmakugeln), tot ist. Dann ist der Pier-Durchgang offen.
   - **Pier:** Abwrack-Schalter am Wasser (von oben erreichbar, laut W1 ohne Nutzen), Wrack eines alten Passagierschiffs, Panzerung auf der Nachbarplattform.
   - **Zentrum 4 (Cyborg-Fabrik):** drehender Kranturm: über das Gegengewicht bzw. von den Ausgängen hinaufspringen, mit Aktion stoppen (W1: optional). Danach keine neuen Cyborgs, je Ausgang bis zu zwei verletzte Menschen frei (Rettung optional, mindestens einer stirbt). Das Förderband unter blauem Glas trägt Gefangene.
   - **Zentrum 5:** jenseits der Straße nach dem Hindernisparcours, gibt den letzten Sektor vor dem Labor frei.
7. **Hindernisparcours:** V-förmiges Band mit Rohren (in der Mitte ducken oder schweben), Lifte, Pressen. Überspringbar, indem man von der Plattform über einem Spawn-Ausgang direkt zum Kontrollzentrum springt. W1 nennt danach zwei "Tanks" und einen dritten auf der anderen Seite, dann drei angehobene Plattformen: **vermutet** sind das keine Panzer, sondern die drei Dynamos aus Schritt 8 (gleiche Zahl, gleiche Wirkung). Drei Nachlade-Items gegenüber dem letzten Zentrum.
8. **Zugang zum Boss:** drei Dynamos bzw. Kraftwerke zerstören (zwei nebeneinander, der dritte hinter einer Wand), Solarpaneel-Plattformen steigen als Treppe an der Mauer auf. Alternativen: Mörser oder Flare über die Mauer, oder schmaler Weg am Wasserkanal entlang.

**Boss: der Supercomputer MAL**
- Drei Wandkonsolen nacheinander: jede fährt aus, feuert, fährt ein. Beim Einfahren geht die Zielerfassung verloren und springt auf Untertassen.
- Ein Fenster darüber erzeugt endlos Untertassen.
- Die erste zerstörte Konsole bricht ein Mauerstück auf, man kann für restliche Reloader hinaus.
- Taktik: hinter dem Mittelbau in Deckung, mit Special feuern (trifft auch die Flieger).
- Endsequenz: Der Walker bricht durch die Wand, schaltet Laser ab, sieht den Bomben-Countdown, verwandelt sich und entkommt. Rückblick auf die Siegvideos, Abspann. Danach sind die Videos im Menü abrufbar.

**Abgleich**
- **Belegt an den Daten:** `M4A1`, Film `po_lbeach`. Es gibt fünf Schalter der Straßenabwehr, jeder räumt eine Gruppe Kegel. Der Lockdown endet, wenn kein Fass mehr lebt. Die Silos zählen vier Satelliten, 40 Cyborgs rufen die Königin. Die letzte der drei Konsolen startet den Countdown des Endes. Nach dem Film der Zone steht man im Menü, den Abspann spielt das Programm erst beim Beenden, so hält es die Engine auch. Der Weg: [durchspielen.md](../durchspielen.md#weg-durch-long-beach).
- **Reihenfolge, in Aufnahmen gesehen:** Zaun aus, Giftmüll-Lockdown, Turm mit dem Firmenchef, Zaun aus, vier Satelliten, Kontrollzentrum 1, vier Teslageneratoren, Zentrum 2, Cyborgs, Raupenkönigin, Zentrum 3, Fabrik (Gefangene freiwillig), Zentrum 4, Zentrum 5, drei Dynamos, Boss, Flucht.
- **Boss:** Die Konsolen fallen in der Folge drei, zwei, eins, so zählt auch das Spiel. Die zweite dauert am längsten (R1, R2), laut R1 zieht sie sich am häufigsten ein.
- **Falle Munition:** V2 ging beim Boss die Munition aus, der Spieler musste zurück zu den Reloadern. Eine Special-Verstärkung vor dem Labor mitnehmen (V1, V3, R1). Am schnellsten geht es mit verstärktem Riot Shield (R1).
- **Falle Straßen:** Die Kegel sind nicht zerstörbar. Wer eine gesperrte Straße überquert, verliert viel Panzerung oder stirbt (R1, R2).
- **Lücke:** Welcher Schalter genau zu Zentrum 5 gehört, zeigt keine Quelle eindeutig.
- **PC gegen PS1:** Ein Unterschied im Bossraum. Auf dem PC stehen beim Betreten Gruppen von Kanistern über die ganze Fläche (58 in der PC-Kartendatei, zerstörbar, `tests/test_model.cpp`). V1 und V2 zeigen dort beim Betreten nur einzelne Kanister am Mittelbau und an den Wänden, dazu Popcorn-Eimer. Unter den Modellen der PC-Karte ist kein solcher Eimer. Sonst an Wegen und Bauwerken kein Unterschied gesehen.

---

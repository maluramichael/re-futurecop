# Future Cop: L.A.P.D. (1998), Spielablauf als Design-Dokument

Stand 23.12.2026, in eigenen Worten aus Handbuch, Komplettlösungen, Videos und Spielerbeobachtungen zusammengetragen. **Nichts davon ist hier am laufenden Original oder an der EXE nachgeprüft**, außer eine Stelle verweist auf eine andere Doku. Quellen mit Adresse: `quellen.md`.

- **In Aufnahmen gesehen** heißt: in mindestens zwei voneinander unabhängigen Aufnahmen des Originals, meist an der Reihenfolge der Funkmeldungen.
- **Unbestätigt** heißt: nur eine Quelle. Das gilt auch für jede Aussage mit genau einem Kürzel dahinter. **Widerspruch** heißt: die Quellen sagen Verschiedenes.
- Aussagen ohne Kürzel und ohne Vermerk stammen aus der ersten Sammlung vom 18.12.2026. Wie viele Quellen dahinter stehen, wurde damals nicht notiert.
- Kürzel: HB Handbuch, W1 bis W3 drei Komplettlösungen, PF Anleitung zu Precinct Assault, V1 und V2 zwei Longplays (PS1), V3 Lauf durch Einsatz 8, PC ein Longplay der PC-Fassung, V4 schneller Lauf ohne Glitches, R1 Routen-Anleitung für schnelle Läufe (PS1, zwei Teile), R2 kommentierter schneller Lauf (PS1, leicht).
- Richtungen sind aus Spielersicht.

---

## 1. Spielmechanik

### 1.1 Rahmen
- Los Angeles im 21. Jahrhundert nach Überbevölkerung, Verbrechenswelle und einem Beben der Stärke 9,1. Banden haben die Stadt in Zonen aufgeteilt (HB). Jahreszahl 2098: unbestätigt.
- Zwei Modi: **Crime War** (8 Missionen, solo oder 2 Spieler kooperativ) und **Precinct Assault** (Basenkampf, solo gegen KI oder 2 Spieler gegeneinander).
- Erschienen für PS1 (1998), Windows und Mac (November 1998), Japan 1999.

### 1.2 Fahrzeug TAC X-1 Alpha

| Eigenschaft | Walker (Läufer) | Hover (Schwebewagen) |
|---|---|---|
| Tempo | mittel, mit Geh- und Lauftempo | sehr hoch |
| Drehen | im Stand | im Stand |
| Springen | ja, auf höhere und tiefere Ebenen | nein, nur Rampensprünge |
| Wasser | verwandelt sich beim Hineinfallen oder ertrinkt | fährt darüber |
| Sonstiges | Ducken, seitliches Ausweichen, Kantensicherung | gleitet über Minen, passt unter manche Hindernisse |

- Umwandeln jederzeit per Tastenkombination.
- **Wasser:** Auf EASY wird der Walker automatisch zum Hover (W2, R1). Laut W2 ertrinkt er nur auf DIFFICULT, eine andere Quelle sagt, schon ab NORMAL. Der Programmcode stützt W2: ertrinken gibt es nur auf der Stufe mit vollem Schaden (`steuerung.md`).
- Rammen und Berühren beschädigt die meisten Gegner (sie blinken rot), Fußsoldaten werden überfahren. Einige Tore, Container und Palmen zerbrechen durch Kontakt.
- Große Fallhöhe kostet Panzerung, manche Abstürze sind sofort tödlich. Lava, Blutkanäle und Strahlung ziehen dem Walker Energie ab.

### 1.3 Steuerung PS1 (Standardbelegung, HB)

| Eingabe | Walker | Hover |
|---|---|---|
| Steuerkreuz hoch/runter | gehen oder laufen, vor und zurück | vor und zurück |
| Steuerkreuz links/rechts | drehen | drehen |
| Quadrat | Gun (leichte Waffe) | Gun |
| Kreuz | Heavy (schwere Waffe) | Heavy |
| Kreis | Special | Special |
| Dreieck | springen | bremsen |
| L1 | Aktion (Schalter, Lifte, Reloader, Generatoren) | Aktion |
| R1 | Ziel wechseln | Ziel wechseln |
| L2 / R2 | seitlich ausweichen links/rechts | ebenso |
| L1 + R1 | umwandeln | umwandeln |
| Hoch/runter + L1 | langsam gehen | |
| L1 + Dreieck | ducken | |
| L1 + L2/R2 | kurzer Seitschritt | |
| Start | Karte | Karte |
| Select | Kamera wechseln (laut Fan-Anleitung) | ebenso |

- Vier vorgefertigte Belegungen, Analogcontroller werden unterstützt.
- L1 an einer Kante gehalten verhindert das Herunterfallen.
- PF vertauscht Gun und Heavy gegenüber dem Handbuch. Es gilt das Handbuch.
- Im Einzelspiel kann Controller 2 die Waffen bedienen, während Spieler 1 fährt.

### 1.4 Steuerung und Technik PC
- Tastatur, Gamepad und Maus im Menü. Belegung in `controls.txt` im Spielordner, Spielstand in `save.cfg`.
- Die Standard-Tastenbelegung steht in `steuerung.md` (Spalte "original").
- `controls.txt` hat 14 Zeilen je Spieler: hoch, runter, rechts drehen, links drehen, Gun, Aktion, Special, springen, Karte, Kamera, ausweichen links, ausweichen rechts, Heavy, Ziel wechseln (unbestätigt, Nutzerbericht).
- Karte auf Taste M (unbestätigt).
- Bildratenlimit 37,5 fps (unbestätigt, PC-Wiki).
- Netzwerkspiel zusätzlich zum Splitscreen, der offizielle Dienst ist abgeschaltet.
- Die PC-Fassung hat laut einem Forenbeitrag mehr Hindernisse und Kisten in den Levels und eine zusätzliche Precinct-Assault-Karte. Die Karte stimmt (La Cantina, 3.6). Mehr Hindernisse stimmt im Bildvergleich für den Bossraum von Einsatz 8 (M8), an Wegen und Bauwerken war sonst kein Unterschied zu sehen.

### 1.5 Kamera
- Modi: Standard, nah, Seite, Seite nah, Himmel.
- Die Kamera hebt sich nahe an Wänden.
- In Menschenmengen-Zonen (Funkspruch „crowd control“) schaltet das Spiel selbst auf die nächste Kamera.

### 1.6 Zielen
- Automatische Zielerfassung naher Gegner, ein roter Strahl zeigt das Ziel, R1 wechselt durch.
- Ziele unter Wasser sind nicht erfassbar.
- Abstürzende Wracks behalten die Erfassung noch kurz.
- Mörser soll als einzige Waffe ohne Zielerfassung arbeiten (unbestätigt).

### 1.7 Waffen
Drei Plätze: **Gun** (leicht), **Heavy** (mittel), **Special** (stark). Vor jeder Mission wird je eine Waffe gewählt. Die Auswahl wächst mit dem Fortschritt. Je Platz 5 Waffen, zusammen 15.

**Gun**

| Waffe | Verfügbar | Verhalten | Verstärkt |
|---|---|---|---|
| Powered Mini-Gun | Start | schwach, zuverlässig, gut gegen Fußvolk, Sofortwirkung | |
| Flamethrower | ab M2 | kurze Reichweite, träger Start, gut gegen Massen, trifft auch tiefe Flieger | |
| Gatling Laser | ab M5 | grüne Rauten-Schüsse | rot, Kugel lädt an den Waffengondeln |
| Electric Gun | ab M8 | Lichtbogen | Kettenblitz |
| Riot Shield | geheim, M6 | stärkste Gun, winziger Radius, wirkt nur nach vorn, wehrt Geschosse ab | volle Kugel mit großem Radius. Nach Ablauf neu einschalten |

**Heavy**

| Waffe | Verfügbar | Verhalten |
|---|---|---|
| Hellfire 2000 | Start | Raketen, schwach und langsam |
| Concussion Beam | ab M2 | sofort treffender Strahl, durchschlägt Gegner, endet nur am Gelände, bleibt kurz stehen. Verstärkt dicker |
| Hypervelocity Rockets | ab M4 | mehrere Lenkraketen je Schuss (Widerspruch: 1 oder 3, bzw. 1 bis 4), lange Abklingzeit, wenig Munition |
| Fusion Torpedo | ab M7 | langsame gelbe Plasmakugel, geradeaus, sehr stark, sehr wenig Munition. Nicht in Precinct Assault |
| K-9 Drone | geheim, M4 | langsames, bellendes Lenkgeschoss, lange Abklingzeit, schwach |

**Special**

| Waffe | Verfügbar | Verhalten | Verstärkt |
|---|---|---|---|
| Mortar Launcher | Start | Bogenschuss, gut gegen feste Ziele | Streubomben |
| Bouncing Mine | ab M3 | Springmine, Zünder etwa 1 bis 2 s, bei Kontakt fast sofort, verletzt auch den Spieler, gegen Flieger nur direkt darüber | „Supermine“, tötet auch volle Gegner |
| Plasma Flare | ab M4 | langsame weiße Plasmakugel im Bogen. Nicht in Precinct Assault | Streuung |
| Shockwave Generator | ab M6 | Ring um den Roboter, trifft Boden und Flieger (nicht direkt darüber), kein Eigenschaden | drei Ringe |
| Grenade Launcher | geheim, M2 | Bogenschuss, zerstört Türme mit einem Treffer (unbestätigt) | |

- Jede Waffe hat ihre eigene Abklingzeit, alle drei lassen sich gleichzeitig feuern. Der Schaden ist als Walker und als Hover gleich (R1).
- **Flamethrower:** trifft mehrfach, wenn man dabei auf das Ziel zufährt (R1).
- **Bouncing Mine:** direkter Kontakt richtet deutlich mehr Schaden an, mit dem Abstand fällt er stark ab (R1).
- **Plasma Flare, Grenade Launcher:** ein zweiter Druck auf Special zündet das Geschoss vorzeitig (R1).
- **Riot Shield:** verstärkt etwa fünffacher Schaden (R1).
- **Mörser:** die Schüsse kommen abwechselnd aus der linken und der rechten Seite, das verschiebt den Einschlag (R1).
- Eine Wiki-Liste führt zusätzlich eine „Headling Gun“. Vermutlich Fehler oder Zweitname, unbestätigt.

### 1.8 Items und Ressourcen
- Balken für **Panzerung** (ein Wert, keine getrennte Schildleiste) und je ein Munitionszähler für Gun, Heavy, Special.
- **Reloader:** füllen Panzerung oder Munition eines Waffenplatzes. Danebenstellen und Aktion drücken. In Crime War einmalig, in Precinct Assault wachsen sie nach. Panzerung wird sofort voll.
- **Power-ups:** verstärken befristet die Waffe eines Platzes.
- Manche Reloader sind in Gebäuden oder Containern versteckt, die man rammen oder zerschießen muss.

### 1.9 HUD, Radar, Karte
- Panzerung unten links, Munitionszähler, Videofenster der Funkerin unten rechts (gibt Hinweise), Radar.
- Radar Crime War: weißes Dreieck Spieler 1, blaues Dreieck Spieler 2, rote Punkte Gegner, rote Dreiecke Unterbosse, rote Raute Boss, grüner Kreis nächstes Ziel, grüne Punkte Schalter, Lifte, Nebenziele, gelbe Dreiecke Reloader. Blaue Punkte zeigen Zivilisten oder Verbündete (W2).
- Kartenbildschirm (Start): pausiert in Crime War, scrollbar, Aktion zentriert. Pulsierender grüner Kreis: nächstes Gebiet. Grüne Dreiecke: Schalter für Türen und Energiefelder. Rote Dreiecke: Gegner, Größe nach Stärke. Gelbe Dreiecke: Power-ups. Dazu eine Übersichts-Minikarte.

### 1.10 Scheitern, Fortsetzen, Punkte
- Panzerung auf null: die Mission beginnt von vorn. **Keine Checkpoints, keine Continues.** HB spricht vom Anfang der Zone.
- Kein Missions-Zeitlimit und kein Scheitern durch Verlust eines Schützlings gefunden.
- Ein Durchlauf dauert beim ersten Mal etwa eine Stunde je Mission, geübt etwa 10 Minuten (W2).
- **Kein Punktestand in Crime War gefunden.** Punkte gibt es nur in Precinct Assault (dort als Währung).
- Manche Bosse sterben in einer festen Skript-Sequenz.

### 1.11 Schwierigkeit
EASY, NORMAL (Vorgabe), DIFFICULT, gewählt mit dem Spielernamen. Bekannte Unterschiede: weniger Power-ups auf höherer Stufe, Wasserverhalten (siehe 1.2), Zahl der Boss-Gunships in M5, Stärke von Sky Captain. Laut R1 außerdem Stärke, Ort und Zahl der Gegner und die Lebenspunkte der Bosse.

### 1.12 Menüs und Speichern
Die PC-Fassung hat einen einzigen Hauptbildschirm ohne Namenseingabe, siehe `menue.md`. Die Liste hier beschreibt die PS1-Fassung.
- Hauptmenü: Crime War (solo, kooperativ), Precinct Assault (solo, gegeneinander), Laden.
- Danach: Name und Schwierigkeit, Zonenwahl auf einer Stadtkarte (Briefing abspielen, Optionen, Speichern, Passwort, Beenden), Briefing-Video, Waffenwahl, Spiel.
- Geschaffte Zonen werden grün, die nächste wird frei.
- Nach einer Mission: Abschlussbanner mit dem Polizeicode 4, Video, dann speichern, Passwort ansehen, weiter oder beenden.
- Speichern nur zwischen Missionen: benannte Plätze auf Memory Card (Slot 1), für Crime War und Solo-Precinct-Assault. Alternativ Passwörter.
- Optionen: Lautstärke Effekte, Musik, Videos (regelt auch die Stimmen im Spiel), Stereo/Mono, Steuerung. Im Spiel über Start, dann Select.

### 1.13 Kooperation
- Splitscreen, **gemeinsame Panzerung**, Pfeile zeigen zum Partner. Stirbt die Leiste, verlieren beide.
- Spieler 2 ist schwarz (W2).

---

## 2. Crime War

Reihenfolge: 1 Griffith Park, 2 Zuma Beach, 3 La Brea Tar Pits, 4 Venice Beach, 5 Hell's Gate Prison, 6 Studio City, 7 LAX Spaceport (zwei Teile), 8 Long Beach.

Scheitern in allen Missionen: nur Panzerung null oder tödlicher Sturz bzw. Ertrinken, soweit aus den Quellen ersichtlich. Neustart der Mission.

**Ziele und Fallen:** Jeder Einsatz endet mit einem Abschnitt "Abgleich". Dort stehen die Pflichtziele in der Reihenfolge, in der das Spiel sie in V1 und V2 meldet, und die Fallen für den Autopiloten. Bekannte Fehler des Originals und Abkürzungen: Abschnitt 5.

**PC gegen PS1:** Der Punkt "PC gegen PS1" in jedem Abgleich stammt aus einem Bildvergleich des PC-Longplays mit V1: Standbilder mit gleicher Kamerastellung, je Paar von Hand angesehen. Verglichen ist nur, was beide Läufe aus demselben Blickwinkel zeigen, nicht jede Ecke der Karte. Fehlt etwas Zerstörbares (Wracks, Türme, Bögen, Werbetafeln) erst im Lauf eines Einsatzes, kann es zerschossen sein und zählt nicht. Lose Gegenstände sind nicht systematisch verglichen, Gegner auch nicht. Der PC-Lauf ist offenbar auf NORMAL (Start in Einsatz 1 mit 7500/181/31 Schuss), ebenso V2; V1 ist auf der höchsten Stufe (6000/145/25).

### M1: Griffith Park
- **Lage und Auftrag:** Die Bande der „Observers“ hält das Griffith-Observatorium, hat Plasmawaffen entwickelt und zur Demonstration ein Verkehrsflugzeug abgeschossen.
- **Ausrüstung:** nur Mini-Gun, Hellfire, Mörser. Farbstimmung orange/grün.

**Ablauf**
1. Start vor einer Rampe zum Parkplatz. Menschenmenge (aus einer Bogentür kommt endlos Nachschub), zwei Wachgebäude und ein gepanzerter Transporter (optional laut W2). Links auf der Rampe ein Gun-Power-up.
2. Großes Geschütz am Haupttor: aus der Deckung eines Blocks mit dem Mörser, es kann dort nicht treffen. Dann Tor und Turm daneben zerstören.
3. Minen am zweiten Block, zwei ausfahrende Geschütze. Am Ende des Abschnitts ein großer roter Turm (etwa 1,5-fache Walker-Oberteilhöhe), seitlich umkreisen.
4. Weitere Minen unter einer Brücke. Links ein Lift zu einem Heavy-Reloader mit guter Schussposition, rechts vom Generator ein Special-Reloader.
5. Wachtürme erzeugen Soldaten. Generator oder Reaktor am Ende zerstören, das Plasmator öffnet sich. Ein Riesengenerator versperrt die Straße: dem Rohr folgen und die Speisestation zerstören.
6. Insgesamt drei Plasmageneratoren schalten die Sperrzäune ab (W1: einer, dann links ein zweiter und zwei gegenüber).
7. Optional: Geiseln im Nordwesten durch Zerschießen der Steuertafel neben der Tür befreien.
8. Ein Polizeiwagen fährt zum Kartenrand. Blitze schießende Statue aus der Distanz mit dem Mörser zerstören, dort liegen Minen.
9. Bei den ausfahrenden Geschützen das Bauwerk rechts davon treffen. Ein Panzer blockiert den Durchgang.
10. **Unterboss:** fliegende Untertasse über einem braunen Feld. Nach genug Schaden stürzt sie per Skript in Tor oder Mauer und sprengt den Durchgang frei.
11. Lift hoch zum **roten Schalter** (roter Kegel, schaltet rote Strahlen ab). Hinter dem roten Tor links an der Wand Lift zum **blauen Schalter** auf dem Dach (Dachsprung über eine Lücke mit Rille, im Tutorial gezeigt). Mitten auf den Dächern erscheinen Gegnertrupps in Rot, selten ein Granatenwerfer.
12. **Grüner Schalter** bzw. grünes Tor im Nordwesten öffnet den Weg zum Boss. Davor gibt es ein Mörser-Power-up (Streubomben).

**Boss: Teleskopkanone des Observatoriums** (Kuppel über den Stufen)
- Erst die Flugzeuge bzw. Drohnen abschießen, dabei am Boden bleiben. Dann die Seitentürme (zwei Geschütze auf einer Plattform, sie aktivieren laut W3 die Hauptkanone).
- Drehende Schildblätter wechseln unter Beschuss von Blau nach Rot und verschwinden. Schüsse mit Flächenschaden.
- Taktik: Rampe hoch, feuern, wieder runter. Am Ende explodiert die Kuppel.
- Abschlussvideo: Raketenstart auf ein feindliches Flugzeug.

**Gegner:** Fußsoldaten, Granatenwerfer, APC, Panzer, Klappgeschütze, roter Großturm, Flugzeuge, Minen, Bodenluken mit Stangenfallen, grüne Schachtlöcher.

**Abgleich**
- **Reihenfolge, in Aufnahmen gesehen:** Geschütz am Tor, erster Generator, zweiter Generator, dritter Generator (Zaun aus), Statue, Untertasse stürzt ab, rot, blau, grün, Boss. Die Generatoren sind drei, das Spiel zählt sie mit. Die Geiseln sind freiwillig.
- **Boss:** Erst wenn die beiden kleinen Geschütze zerstört sind, wird die Kanone frei (R1, R2). Der Kampf beginnt, sobald man in die Senke hinunterfällt (R1, R2).
- **Falle:** Kurz danach schließt sich der Schild um die Kanone. Wer sofort alles abfeuert, trifft sie noch ungeschützt, sonst müssen erst die Schildblätter weg (R1). Ihre Geschosse zünden eigene Mörsergranaten in der Luft: seitlich versetzt schießen (R1).
- **PC gegen PS1:** Kein Unterschied an Wegen und Bauwerken gesehen. Der Bogen am Anfang des Laufstegs ist nur im PC-Lauf zu sehen. In der PC-Karte ist er ein zerstörbares Objekt, der PS1-Spieler kann ihn zerschossen haben (Vermutung).

### M2: Zuma Beach
- **Lage und Auftrag:** Ein Arzt und Designerdrogen-Boss hat sich mit der neuen Droge „Xtreme Z“ in einer automatisierten Pharmafabrik in der Zonenmitte verschanzt.
- **Neu:** Flamethrower, Concussion Beam. Special bleibt Mörser. Farbstimmung gelb.

**Ablauf**
1. Start als Hover auf dem Highway, Unfall und Feuer sperren den Weg. Zivilisten passieren, unauffällige Abfahrt rechts zum Strand (Jetski- und Motorradfahrer, rotes Löschflugzeug).
2. Strand und Parkplatz mit Menschenmenge, Flammenwerfer-Soldaten, Türmen, Drohnen. Auf zwei Hoteldächern stehen **pinke Neon-Flamingos** (Geheimnis, siehe unten).
3. Ganz rechts bzw. im Nordwesten: den Torgenerator neben dem schmalen Spalt links vom Tor zerstören (Mörser über die Mauer). Das Tor öffnet langsam, dahinter Panzer.
4. Panzerzone: Mitte durchqueren, Deckung hinter Bunkern, Panzer und Türme räumen. Power-ups hinter der linken und rechten Mauer.
5. **Arena-Falle:** ein Magnet zieht zur Mitte, dazu Menschenmenge und Kugelblitze. Vier Anlagen am Rand bzw. in den Ecken zerstören (nicht in direkter Sichtlinie). Ausgang über den Laufsteg oben.
6. **Lockdown:** vier Sicherungsschalter beenden ihn (der erste links die linke Rampe hinunter). In engen Gassen erscheinen Flammenwerfer-Soldaten.
7. Fahrzeugzone: erst alle Flugzeuge, dann öffnen Hangars im Osten und sechs Panzer kommen heraus. Ihre Zerstörung öffnet das nächste Tor. Höhere Position nutzen.
8. **Ofenzone** mit getakteten Feuerstößen. Ein Schalter im Südosten schaltet alles ab, laut W1 unnötig, weil das Feuer leicht zu umgehen ist.
9. **Unterboss: Riesenpanzer** mit mehreren einzeln anwählbaren Waffenpunkten und großen roten Raketen, er schießt Löcher in den Gitterboden. W1: drei verstärkte Heavy-Treffer genügen.
10. Luftunterstützung zerstören, durch das Loch zu den stehenden Panzern fallen, unterirdischer Tunnel zum Boss.

**Boss: Turm mit Glaskanzel** des Drogenbosses, gestützt von Flugzeugen und Fußsoldaten.
- Wachen auf den Laufstegen ausschalten, dann die äußere Hülle, dann den dünnen Schaft zerstören.
- Die Kanzel löst sich, kreist fliegend und explodiert. Laut W1 unten bleiben und im Sprung feuern, in der Flugphase von oben angreifen. Ein Rundgang führt um den Turm zur Kanzel hinauf.
- Abschlussvideo: zwei Hubschrauber.

**Geheimnis Grenade Launcher:** beide Flamingos zerstören. Danach steckt die Waffe in einem Panzer unter dem Loch (W2: hinten rechts, W1: Panzer zerstören, bis das Power-up erscheint).

**Abgleich**
- **Reihenfolge, in Aufnahmen gesehen:** Stromquelle am Tor, vier Stromquellen der Arena, vier Sicherungen gegen den Lockdown, Luftunterstützung, Panzerreserve, Feuerzone, Turm.
- Die Luftunterstützung sind drei Maschinen (V1). Erst danach rollen die Panzer aus.
- Hinter der Feuerzone löst das Spiel einen zweiten Alarm für den Maschinenbereich aus (V1, V2).
- **An den Spieldaten belegt** (`durchspielen.md`): Start als Hover, Torgenerator, vier Anlagen der Magnetarena, vier Schalter gegen den Lockdown, drei Flieger, Schalter gegen das Feuer, Riesenpanzer, Turm mit fliegender Kanzel.
- **Boss:** Der Turm ist teilweise abgeschirmt und muss stückweise zerlegt werden (Funkhinweis in V1 und V2). Sind die ersten beiden Teile weg, fliegt die Kanzel los, ein verstärkter Mörser zerstört sie schnell (R1).
- **Falle:** Der Panzer mit dem Grenade Launcher gibt ihn nur her, wenn die Flamingos vorher zerstört sind (R1). Reihenfolge also: Flamingos, Tor, Panzer unter dem Loch.
- **PC gegen PS1:** Kein Unterschied an Wegen und Bauwerken gesehen.
- **Grenade Launcher an den Daten belegt:** kein Panzer, sondern einer der Türme unter dem Gitterboden (siehe 4.5).

### M3: La Brea Tar Pits
- **Lage und Auftrag:** Eine Ex-Fußpflegerin ist jetzt Hohepriesterin eines Kults um einen mutierten Wurm, opfert Menschen und Tiere und hat die Tochter des Bürgermeisters entführt. Ziel: das Mädchen retten.
- **Neu:** Bouncing Mine. Farbstimmung pink/braun.

**Ablauf**
1. Platz mit Menschenmenge: Gegner in Gelb und Rot schießen Raketen und Granaten, Blau sind Zivilisten. Panzer vor dem inneren Tor.
2. Innenhof mit Fahrzeugen und Türmen (doppelt gewundene Geschosse). Ziele hinter der Mauer vorab mit dem Mörser treffen, Panzerungs-Reloader holen, **Schalter** öffnet die Kanalisation (Gitter fahren auseinander), hinunterfallen.
3. Aquädukt: riesige mutierte Raupen mit Plasmakanonen, große Ziele zuerst.
4. **Tor-Prüfung:** sechs Tore auf einer U-förmigen Strecke, jedes mit eigenem Timer, Zähler an der Staumauer. Als Hover alle in Reihe durchfahren (eines liegt versetzt). Läuft ein Timer ab, nur erneuter Versuch.
5. Zwei Pumpen laufen an. Vom höheren Pumpenkopf auf die Staumauer springen, schmaler Sims, Hängebrücke.
6. Rampe im Nordwesten, östlich zur Ausgangsrampe: **Schalter über dem Wasserrad**. Die Pumpen unter dem Gitter und die quadratischen Wandstampfer im Tunnel werden aktiv. Durch den Stampfertunnel zurück.
7. An der Südwand durch eine Lücke zurück in die Kanalisation, schnelle Schwebegegner greifen an. Über das jetzt laufende Wasserrad bzw. Drehkreuz in den nächsten Sektor.
8. **Tempel:** Blutkanäle schaden dem Walker, als Hover durchqueren. Kultisten-Fahrzeuge. Statuen zerschießen, darunter bzw. dahinter klappen Schaltmatten aus: eine geradeaus, zwei jenseits des Flusses, eine am Flussende (W2 zusätzlich: ein Schalter auf den Laufstegen, Zugang durch eine Tür in der hinteren Ecke). Special-Power-up im Kanal, Panzerung weiter hinten.
9. Sind alle Schalter gedrückt, fällt das gelbe Energiegitter um die Götzenstatue. Statue zerstören (weißer Blitz), blauen Schienenlift per Schalter rufen, hochfahren.
10. Langer Gang: als Hover mit Anlauf über die Rampe springen (das Tutorial lehrt die Umwandlung dort).
11. **Braune Zone:** Fackeln, kleines Blutbecken, Schrotflinten-Gegner in Mülltonnen, ein Dachboden mit Fledermäusen. Große Schleife um die Zone, Türme fahren aus dem Boden.
12. Oberer violetter Gang mit Glasdach und Karoboden: als Walker mit vollem Anlauf über den Riss springen, durch die zweite Lücke fallen. Ein Fehlsprung wiederholt die Schleife.

**Boss: die Hohepriesterin und das Kultidol („the Maw“)**
- Arena: Kessel mit Blutstrudel und Riesententakeln, das Mädchen ist auf der anderen Seite angekettet. Zuerst die Bodengegner räumen.
- Die Priesterin steht auf einem Haus mit Glasdach und trifft die Tentakel mit Blitzen, das löst Gesteinsregen aus. Unter Bögen oder hinter der Rampe Deckung suchen.
- Ziel ist die Priesterin. Flammenwerfer und Minen reichen nicht hin. Fledermäuse stoßen herunter. Heilung rechts der Grube.
- Stirbt sie (Explosion), stirbt auch das Idol.
- Abschlussvideo: Fußabdruck des Walkers auf der Ruhmesmeile, Flammenwerfer.

**Abgleich**
- **Reihenfolge, in Aufnahmen gesehen:** Schalter öffnet die Kanalisation, Tor-Prüfung, Wasserrad läuft, vier Tempelschalter (das Spiel zählt sie), Energiefeld der Statue fällt, Statue zerstören, Lift, Sprung als Hover, Labyrinth, Boss.
- **Tor-Prüfung:** Die weiß gestreiften Pfostenpaare im Kanal sind in V2 zu sehen. An den Spieldaten belegt: es sind sechs, jedes bleibt 15 s offen (`durchspielen.md`).
- **Falle Tor-Prüfung:** Erst alle Gegner im Kanal beseitigen, dann zurück zum Anfang und in einem Zug fahren, ohne weite Bögen und ohne anzustoßen (Spielerbericht). Spieler bleiben hier besonders oft hängen.
- **Falle Sprung:** Der Funk verlangt ausdrücklich genug Tempo, aus dem Stand reicht es nicht.
- **PC gegen PS1:** Kein Unterschied an Wegen und Bauwerken gesehen.

### M4: Venice Beach
- **Lage und Auftrag:** Eine mafiaartige Familie (Glücksspiel, Erpressung, Kredithaie). Ihr Boss bittet die Polizei zur „Friedenskonferenz“, es ist eine Falle.
- **Neu:** Hypervelocity Rockets, Plasma Flare. Farbstimmung orange/grün, grünes Kanalwasser.

**Ablauf**
1. Startkanal: Schnellboote und Jetski-Schützen. Drei Schalter bzw. Signalfeuer öffnen das Haupttor (in der richtigen Reihenfolge laut W1, Schalter in Käfigen).
2. Erste Insel: von der Nordwestecke aus räumen, im Nordgang Wandtürme, über die Südseite zurück. **Drei Schalter**, je einer pro Gebäude, Dachsprünge. Sie leuchten nach Betätigung grün.
3. Zweite Insel: Kanaltore öffnen, Zugbrücken senken, Elektrozäune abschalten (ein Schalter auf dem Dach des westlichen Gebäudes). Gegner hinter Mülltonnen. Graue Grube mit Schalter am Wasser, Rampe zum zweiten Schalter.
4. Optional: ein Luxusboot retten. Optional: Panzerung über Umweg mit zwei Schaltern.
5. Ostseite von Ost nach West: Heavy-Power-up, dann Hof im Westen, Türme weg, Schalter, Sprung über eine Barke. Elektrozaun fällt, Eisentor zum Strand zerstören.
6. **Strand:** im Süden einen Hubschrauber abschießen, der ein Schiff mit rufenden Passagieren angreift. Im Norden Menschenmenge. Im Wasser eine Linie von Turmpfählen mit Unterwasserminen. Eine weiße Kiste am Strand enthält ein Special-Power-up: mit Streu-Flare Türme und Minen räumen.
7. Über Steg bzw. Beton und Stahlträger auf die Trennmauer, hinunterfallen. Das Kasino ist nur über den Landweg erreichbar.
8. **Endzone:** große elektrische Absperrung um das Revier des Bosses. Stahltür zur ersten Insel, ersten Zaun abschalten, zwei Zugbrücken senken, letzten Zaun abschalten (Radar zeigt jeweils den nächsten Schalter). Blaue Autos werfen Streuminen. Kleines Seitenkanal-Tor mit Schalter daneben. Viele Heavy- und Special-Power-ups.
9. Kasino: langer Tunnel mit Slot-Siebenen, Würfeln, Karten und buntem Nebel, Dach mit mehrfach genutzten Liften. Ein Mann in einer Ecke wird mit Strom gequält: den Schalter zerstören befreit ihn und **löst den Boss aus**.

**Boss: gepanzertes U-Boot** mit dem Familienboss
- Taucht ab und auf, nur aufgetaucht von Land aus beschießen, Plasma- oder Mörserschüsse abpassen.
- Widerspruch: W1 sagt, Special wirkt nur mit Power-up.
- Abschlussvideo: der Walker angelt einen Thunfisch.

**Geheimnis K-9 Drone:** nach dem ersten Tor den Startbereich verlassen, dem Kanal nach links folgen, am Drei-Schalter-Tor vorbei bis zum Kartenrand, dann am Rand nach rechts in den Nebel. Zurück über die andere Seite des Nebels.

**Abgleich**
- **Reihenfolge, in Aufnahmen gesehen:** drei Schalter, Kanaltor, die Schalter der ersten Insel, zweites Kanaltor, Strombrücke, Elektrozaun, Yacht (freiwillig), Strand, Steg ins Gebiet des Bosses, Strombrücke und Zugbrücken, Kasinosperre, Kasino, Boss.
- In der Endzone ist die Reihenfolge von Strombrücke und Zugbrücke frei: V1 und V2 schalten sie verschieden.
- **Boss:** Er erscheint, sobald der Strom am Gefangenen im Kasino abgeschaltet ist (V1, V2, R1).
- **Falle:** Vorher die Verstärkungen für Heavy und Special am Kai holen oder freischießen (R1, R2). Taucht das Boot ab, ist es lange unverwundbar, eine verpasste Salve kostet viel Zeit (R1, R2).
- **Am Lauf der Engine belegt:** Das Boot bleibt am Kai, bis es getroffen wird. Danach ist es auf jeder Runde mehrmals kurz oben, auch Mini-Gun und Raketen ohne Verstärkung schaden ihm. Munition gibt es auf der Karte nicht.
- **Widerspruch Special:** W1 nennt Special ohne Verstärkung wirkungslos. R1 und R2 siegen mit Springminen, haben die Verstärkung aber auch. Offen, an den Daten zu klären.
- **PC gegen PS1:** Kein Unterschied an Wegen und Bauwerken gesehen. Die Kartenbilder am Kasino sind auf dem PC animiert.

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

**Am Lauf der Engine belegt** (`the_autopilot_wins_mission_5`, Stufe normal, ohne Kampfschaden):
- Der Weg: Lift 67 zu den drei Schaltern, das Shuttle öffnet die Tore, im Sporthof die vier Figuren um den Wärter abschießen, dann läuft er an seinen Platz und gibt Lift 63 frei. Oben Box 330 (Lift 249), Box 266, Lift 98 aufs Dach, das Flugzeug 53 und das Boss-Feld 85.
- **Die Figuren um den Wärter** (276, 277, 279, 280) sind Team 0, der Walker Team 31: beide Programme erfassen sie. **Am Original** gelesen (`tools/oracle/scenarios/hell.txt`, Team-Byte des Objekts).
- **Stürze** vom Dach töten (`a_fall_from_the_roof_of_mission_5_kills`).

**Offen:** die Animation des Wärters (Nachricht 91, `formate.md`); Kampfschaden auf dem Weg ist im Durchspiel ausgeschaltet.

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

**Am Lauf der Engine belegt** (`the_autopilot_wins_mission_6`, Stufe normal, ohne Kampfschaden):
- Der Weg: vier Kontrolltürme, Kanalisation und Lifte, der Schalter des Haupttors, Golem 243, die Lava mit ihren Teleportern und Schaltern, die vier Eckschalter, die drei Schlossschalter, am Ostufer entlang zum zweiten Golem, als Hover zum Boss.
- **Zweiter Golem und Boss vom Wasser aus** kosten die ganze Munition. Die Route geht deshalb trocken um die Ostseite auf die Insel und schießt von dort.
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
- Die Bilder von `LAX2` sind nicht am Original verglichen: nach dem Wechsel der Karte greift im Orakel `place` nicht mehr (der Spielerzeiger gilt noch für `LAX1`), und der Anfang von `LAX2` zeigt dort eine andere Blickrichtung als die Engine. Ob die Startrichtung des Hovers stimmt, ist nicht geklärt.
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
- **Belegt an den Daten:** `M4A1`, Film `po_lbeach`. Es gibt fünf Schalter der Straßenabwehr, jeder räumt eine Gruppe Kegel. Der Lockdown endet, wenn kein Fass mehr lebt. Die Silos zählen vier Satelliten, 40 Cyborgs rufen die Königin. Die letzte der drei Konsolen startet den Countdown des Endes. Nach dem Film der Zone steht man im Menü, den Abspann spielt das Programm erst beim Beenden, so hält es die Engine auch. Der Weg: [durchspielen.md](durchspielen.md#weg-durch-long-beach).
- **Reihenfolge, in Aufnahmen gesehen:** Zaun aus, Giftmüll-Lockdown, Turm mit dem Firmenchef, Zaun aus, vier Satelliten, Kontrollzentrum 1, vier Teslageneratoren, Zentrum 2, Cyborgs, Raupenkönigin, Zentrum 3, Fabrik (Gefangene freiwillig), Zentrum 4, Zentrum 5, drei Dynamos, Boss, Flucht.
- **Boss:** Die Konsolen fallen in der Folge drei, zwei, eins, so zählt auch das Spiel. Die zweite dauert am längsten (R1, R2), laut R1 zieht sie sich am häufigsten ein.
- **Falle Munition:** V2 ging beim Boss die Munition aus, der Spieler musste zurück zu den Reloadern. Eine Special-Verstärkung vor dem Labor mitnehmen (V1, V3, R1). Am schnellsten geht es mit verstärktem Riot Shield (R1).
- **Falle Straßen:** Die Kegel sind nicht zerstörbar. Wer eine gesperrte Straße überquert, verliert viel Panzerung oder stirbt (R1, R2).
- **Lücke:** Welcher Schalter genau zu Zentrum 5 gehört, zeigt keine Quelle eindeutig.
- **PC gegen PS1:** Ein Unterschied im Bossraum. Auf dem PC stehen beim Betreten Gruppen von Kanistern über die ganze Fläche (58 in der PC-Kartendatei, zerstörbar, `tests/test_model.cpp`). V1 und V2 zeigen dort beim Betreten nur einzelne Kanister am Mittelbau und an den Wänden, dazu Popcorn-Eimer. Unter den Modellen der PC-Karte ist kein solcher Eimer. Sonst an Wegen und Bauwerken kein Unterschied gesehen.

---

## 3. Precinct Assault

Hier steht, was Anleitungen und Videos sagen. Was die Spieldaten und das Programm festlegen: [precinct-assault.md](precinct-assault.md).

### 3.1 Ziel und Ablauf
- Rot gegen Blau, jede Seite hat eine Basis. Solo spielt man Rot (Totenkopf-Flagge) gegen **Sky Captain** in Blau (Polizeiabzeichen).
- **Sieg:** ein eigener Hover Tank oder Dreadnought erreicht den Zentralbereich der gegnerischen Basis.
- Solo: je Karte 10 Stufen. Sieg hebt um eine Stufe, Niederlage wiederholt. Jede erreichte Stufe ist wählbar.
- 2 Spieler: Splitscreen. Start zeigt die Karte **ohne** Pause, Select auf der Karte pausiert. Solo pausiert die Karte.
- Ergebnisbildschirm mit Statistik. Ein Sprecher meldet Ereignisse.

### 3.2 Punkte, Einheiten, Kosten (HB)

| Einheit bzw. Ereignis | Kosten | Punkte bei Zerstörung oder Eroberung |
|---|---|---|
| Hover Tank (Basis) | 1 | 1 |
| Hover Tank (Außenposten) | 2 | 1 |
| Jet Chopper (Basis) | 1 | 1 |
| Jet Chopper (Außenposten) | 2 | 1 |
| Dreadnought | 50 | 5 |
| Flying Fortress | 50 | 5 |
| Eigener Walker zerstört | 10 | 10 für den Gegner |
| Gegnerischen Turm zerstören | | 1 |
| Neutralen Turm übernehmen | | 1 |
| Neutralen Außenposten übernehmen | 30 | |

- **Hover Tank:** Angreifer, fährt auf einer von etwa 4 bis 6 festen Routen zur Gegnerbasis (Routen unbestätigt). Übernimmt im Vorbeifahren neutrale Türme. Höchstens 20.
- **Jet Chopper:** verteidigt die eigene Basis. Höchstens 20. Am Außenposten gekaufte Chopper: Widerspruch, bewachen den Posten (W2) oder greifen die Basis an (PF).
- **Dreadnought** (Angriff) und **Flying Fortress** (Verteidigung, kreist mittig): Generatoren erscheinen ab 50 angesammelten Punkten. Je nur eine gleichzeitig, nicht an Außenposten. Die Dreadnought feuert Mehrfachgeschosse.
- **Generatoren:** zwei in der Basismitte (Tank, Chopper), die Zahl darauf ist der Preis. Davorstellen, L1.
- **Türme:** neutrale mit L1 übernehmen. Zerstörte Türme wachsen nach etwa 25 s neu (unbestätigt), Basistürme in eigener Farbe, eroberte neutrale wieder neutral.
- **Außenposten:** vier je Karte, am Generator nahe dem Eingang mit L1. Ihre Türme bleiben dauerhaft freundlich. Ab 30 Punkten blinkt der Zähler, solange Posten frei sind.
- **Walker zerstört:** Wiedereinstieg in der Basismitte.
- Der gegnerische Basisboden schadet dem Walker.

### 3.3 Items
- Panzerung und Grundmunition in der Kartenmitte. Schwebende Symbole, Einsammeln durch Berühren.
- Power-ups am Kartenrand, Wiederkehr nach etwa 50 s (unbestätigt).
- **Tarnung (Stealth):** kurz unsichtbar für Gegner, Radar und Zielerfassung.
- Geheimwaffen sind mit geladenem, durchgespieltem Spielstand nutzbar. **Fusion Torpedo und Plasma Flare sind gesperrt.**

### 3.4 Radar
Heimatbasis, gegnerischer Walker, gegnerische Basis, orange bzw. hellblaue Punkte für Einheiten von Rot bzw. Blau, gelbe Punkte für Power-ups, Rauten für Dreadnought und Fortress. Grün bzw. Grau steht für neutral.

### 3.5 KI-Gegner Sky Captain (Spielerbeobachtung, nicht verifiziert)
- Fliegt, ignoriert Gelände. Schneller als der Walker, langsamer als der Hover.
- Waffen ähnlich Mörser, Raketen und rotem Gatling-Laser (PF nennt Lenkraketen). Feuert in alle Richtungen, Munition scheinbar endlos, sammelt keine Power-ups.
- Kann von überall Einheiten kaufen und Außenposten übernehmen. Heilt an seiner Basis voll und kann das mittlere Heil-Item nehmen, sogar während des Absturzes.
- Lebenspunkte, Tempo und Schlauheit steigen mit der Stufe und der Schwierigkeit. Ab Stufe 4 anderes Modell. Ab Stufe 8 ohne Geheimwaffen kaum zu schlagen.
- Prioritäten:
  1. Bei etwa 25 % Leben zum nächsten Heil-Item oder zur Basis fliehen.
  2. Basis verteidigen und Chopper kaufen, die Dreadnought des Spielers jagen, einen angeschlagenen Spieler jagen (Reihenfolge unsicher).
  3. Sonst neutrale Türme einnehmen, dann die Basistürme des Spielers angreifen.
- Hält 5 bis 10 Chopper, spart, kauft bei 30 Punkten Außenposten (zuerst die nahe am Spieler). Sind alle vergeben, spart er 50 für eine Dreadnought und kauft Tanks an Posten nahe dem Spieler. Kauft nie die Flying Fortress.
- Kommentiert hämisch und wird bei Niederlagen wütend.

### 3.6 Karten

| Karte | Charakter |
|---|---|
| Urban Jungle | Trainingskarte, klein, fast spiegelsymmetrisch, kaum Wasser. Erhöhte Mitte mit 4 Liften, Haupt-Items und Heavy-Power-up ganz innen. Basen mittig an den Seiten, Außenposten in den Ecken. Eck-Power-ups durch Absprung von oben. Seitengänge mit Tarnung und grünen Ventilatoren unter dem Boden |
| Proving Grounds | Asymmetrisch: Schluchten, Brücken, Sprunglücken, Giftnebel, Laserbunker mit Bewegungsmelder-Wirkung. Rote Seite braun und industriell (Feuer, Windräder, Totenköpfe), blaue Seite grau und metallisch (drehende Antennen, Glasdächer), Graffiti für und gegen Sky Captain. Chopper starten nur hier aus einem Hangar, Wiedereinstieg per Lift. Special-Power-up von einer Brücke aus. Ein Posten erlaubt Tank und Chopper zugleich, wenn man zwischen beiden Knöpfen steht |
| Hollywood Keys | Nacht, fast nur Wasser, praktisch nur als Hover. Basen auf dem Wasser, Tanks sind Boote, schwimmende Türme, U-Boote und gelbe Kugelblitze unter Wasser. Die Dreadnought hat kein Wassermodell. Inseln: Fabrik (Special), Stadt mit engen Gassen (Heavy), Asphaltschräge (Gun, günstig für Rot). Mitte asymmetrisch |
| Venice Beach | Gelände und Texturen wie M4, symmetrisch. Wasser, schmale Brücken, sehr große Basen. Nahe den Basen kommt man nicht aus dem Wasser. Alle Power-ups auf Dächern, Fallschaden |
| La Cantina | **Nur PC (und Mac)**. Ummauerte, spiegelsymmetrische Arena, Rot im Süden, Blau im Norden, vier Außenposten an den Längsseiten, Items in der Mitte, kein Wasser. Aufbau unter der Tabelle |
| Bug Hunt | Geheimkarte, siehe unten |

**La Cantina** (Datei `Mp`). Zahlen an der Kartendatei belegt (`tests/test_precinct.cpp`), Form in der eigenen Engine angesehen, am laufenden Original nicht gespielt:
- **Größe:** 64 x 96 Zellen innerhalb der Mauer, außen nur Kulisse.
- **Basen:** mitten an den Schmalseiten, je 8 Türme. Von jeder Basis reicht ein erhöhter Steg zur Mitte hin.
- **Außenposten:** vier, je zwei an der West- und der Ostseite, jeder mit zwei Turmplätzen.
- **Wege:** an beiden Längsseiten ein erhöhter Gang mit einer Rampe auf halber Länge. In der Mitte zwei einander zugewandte C-förmige Bauten und ringsum acht Sockel.
- **Neutrale Türme:** 32, davon 8 an den Außenposten, je 4 auf den C-Bauten, auf Sockeln und vor den Basen, 8 auf der Außenmauer, 4 in den Ecken.
- **Items:** Panzerung und die drei Munitionsarten in und zwischen den C-Bauten, sie kommen nach 50 s wieder.
- **Verstärkungen:** nach 100 s wieder, zwischen Mitte und Längsseiten: Nordwest Heavy, Südwest Gun, Nordost Special, Südost Tarnung.
- **Wasser:** keins, auch keine tödlichen Flächen in den Bodendaten.

### 3.7 Geheimkarte Bug Hunt
- **Am Programm belegt:** fünf Karten, nicht vier (siehe 4.5).
- **Freischalten:** Sky Captain auf allen vier Karten bis Stufe 10 besiegen (Karten werden grün), speichern, ins Hauptmenü, den Stand neu laden. Eine Cheat-Seite nennt nur „Stufen 1 bis 10 besiegen“.
- Umgestaltete Proving Grounds, kleine Abweichungen bei Wegen, Rampen, Items und Türmen. Andere Symbole.
- Türme sind Blumen (zwei Arten), Tanks Raupen, Chopper Schmetterlinge, Fortress eine Fledermaus, Dreadnought eine große gehörnte Raupe, Sky Captain eine Libelle (Stufe 10: grüne Puppe).
- Kassenklingeln beim Aufsammeln, Hähne statt Adler, Frösche, Kühe, fröhliche Musik, Entwicklerfotos an Wänden und Dächern.
- Danach gibt es im Menü ein Ansehen aller Siegvideos. Nach dem 10. Sieg auf einer Karte läuft ein Siegvideo.

### 3.8 Tipps aus Spielersicht (je eine Quelle)
- Nicht jeden neutralen Turm nehmen: einen Weg zur Gegnerbasis freihalten und die Tanks dort begleiten.
- Springminen räumen Schwärme von Jet Choppern und die Basistürme ab, verstärkt auch Fortress und Dreadnought.
- Verstärktes Riot Shield gilt als stärkste Waffe gegen Sky Captain, auch auf Stufe 10.
- Früher Außenposten an der Gegnerbasis (30 Punkte), dann sparen und von dort in Masse kaufen, am besten auf Urban Jungle.

---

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

## 5. Bekannte Fehler und Abkürzungen des Originals

Aus R1, R2 und Hilfeseiten für die PC-Fassung, hier nicht nachgestellt. Für den Autopiloten sind die Abkürzungen tabu, für den Nachbau zeigen sie, wo die Kollision des Originals Lücken hat.

### 5.1 Bewegung und Kollision

| Fehler | Wirkung | Quelle |
|---|---|---|
| Hochrutschen an Mauern | Der Hover drückt sich seitlich gegen eine niedrige Mauer und fährt dazu vor oder zurück: er wandert nach oben auf die Mauer | R1, R2 |
| Hochrutschen an Ecken | dasselbe an einer Mauerecke mit Tempo und passendem Winkel, schwieriger | R1 |
| Hanglaufen | Der Walker springt gegen einen steilen Hang und läuft dann nur seitlich: er wird den Hang hinaufgeschoben | R1, R2 |
| Außerhalb der Karte | So lassen sich in allen Einsätzen große Teile überspringen. Eine Aufnahme schafft alle acht auf dem PC in unter sieben Minuten | R1, R2, PC-Lauf |
| Festsitzen | M3: Graben zwischen zwei unsichtbaren Wänden. M7, Teil 1: Loch neben der Hochstraße. Nur ein Neustart hilft | R1, R2 |
| Nicht geladene Teile | M7: Wer Auslöser überspringt, findet Tore und Boss in einem unfertigen Zustand, der Boss ist dann nicht anwählbar | R1 |
| Funkmeldungen stauen sich | Übersprungene Abschnitte melden sich später durcheinander | R2 |
| Schalter mehrfach drückbar | M4: der letzte der drei Startschalter wiederholt seine Meldung bei jedem Druck | V4 |

### 5.2 PC-Fassung (Berichte von heutigen Rechnern)

| Fehler | Umgehung | Quellen |
|---|---|---|
| Installationsprogramm läuft nicht auf 64-Bit-Windows | Ersatz-Installer | mehrere |
| Über 1024x768: Hänger, Musik und Effekte fehlen | niedrigere Auflösung | eine |
| Wechsel zum Desktop (Alt+Tab) stürzt ab | Fenstermodus mit Software-Darstellung | eine |
| Pausemenü ist nur eine weiße Fläche | keine bekannt | eine |
| Absturz oder Hänger beim Laden eines Einsatzes | andere Programme schließen | eine |
| Absturz beim Überspringen von Filmen | Filme laufen lassen | eine |
| Kein Ton, weil die Lautstärken in der Registry auf null stehen | Werte auf 99 setzen | eine |
| Einstellungen gehen ohne Administratorrechte verloren | als Administrator starten | eine |
| Absturz in M3 | nur für Mac behoben (Fassung 1.0.2), für Windows gibt es keinen Patch | eine, dazu ein Spielerbericht |

---

## Offene Punkte (am Spiel oder an den Daten zu klären)
1. Wasserverhalten auf NORMAL: der Programmcode spricht für W2, am laufenden Original nicht gesehen.
2. Genaue Zahl der Gunships im Boss von M5 je Stufe.
3. La Cantina am laufenden Original: Routen der Tanks, Wirkung der Stege und Gänge im Kampf.
4. Regeln der KI, Respawn-Zeiten, Einheitenlimits, Tank-Routen.
5. Schadenswerte, Munitionsmengen, Abklingzeiten: in keiner Quelle beziffert.
6. M3: Zahl der Tore in der Tor-Prüfung.
7. M4: wirkt Special gegen das U-Boot nur verstärkt?
8. M7: genügt eine Stromquelle vor der letzten Barriere?
9. M8: Lage von Kontrollzentrum 5, und ob die "Tanks" aus W1 die Dynamos sind.
10. Unterschiede der PC-Level zur PS1 bei losen Gegenständen und abseits der in beiden Läufen gezeigten Stellen: dafür wären die PS1-Kartendaten nötig.

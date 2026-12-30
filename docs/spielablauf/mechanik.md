# Spielmechanik

Teil von [spielablauf.md](../spielablauf.md).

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
- Die PC-Fassung hat laut einem Forenbeitrag mehr Hindernisse und Kisten in den Levels und eine zusätzliche Precinct-Assault-Karte. Die Karte stimmt (La Cantina, 3.6 in [precinct-assault.md](precinct-assault.md)). Mehr Hindernisse stimmt im Bildvergleich für den Bossraum von Einsatz 8 (M8), an Wegen und Bauwerken war sonst kein Unterschied zu sehen.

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
- Nach einer Mission: Abschlussbanner mit dem Polizeicode 4 (auf dem PC das Bild eines Funkspruchs, [menue.md](../menue.md)), Video, dann speichern, Passwort ansehen, weiter oder beenden.
- Speichern nur zwischen Missionen: benannte Plätze auf Memory Card (Slot 1), für Crime War und Solo-Precinct-Assault. Alternativ Passwörter.
- Optionen: Lautstärke Effekte, Musik, Videos (regelt auch die Stimmen im Spiel), Stereo/Mono, Steuerung. Im Spiel über Start, dann Select.

### 1.13 Kooperation
- Splitscreen, **gemeinsame Panzerung**, Pfeile zeigen zum Partner. Stirbt die Leiste, verlieren beide.
- Spieler 2 ist schwarz (W2).

---

# Start und Menü (PC-Fassung)

Vom Programmstart bis "Einsatz beginnt". **Belegt** heißt: steht in einem Test oder wurde am laufenden Original verglichen. Alles andere ist aus der eigenen Kopie der EXE gelesen und so gekennzeichnet.

## Ablauf

1. Rechtehinweis `missions/Legal_E.BMP` (640x512, der Schirm zeigt die oberen 480 Zeilen), 3 Sekunden.
2. Filme `Video/ea_logo.mpg` und `Video/intro.mpg`. Taste oder Klick bricht den laufenden ab.
3. Hauptbildschirm. Es gibt genau einen: Modus, Spielerzahl, Karte, Waffen und Schwierigkeit liegen nebeneinander. Eine Namenseingabe hat er nicht, anders als in der PS1-Fassung.
4. START zeigt das Ladebild der Karte mit Beschriftung und Balken. Beenden spielt `credits.mpg`.

"Intro überspringen" (`skip_intro`, Vorgabe an, oder `-skipintro`) lässt Schritt 1 und 2 weg.

## Bilder

**Belegt:** `febmp.bin` ist `u32` Anzahl (178) und danach vollständige BMP-Dateien hintereinander, je `bfSize` Byte, ohne Rest. 176 haben 16 Bit (X1R5G5B5), 2 haben 24 Bit. Keine Transparenz. Bildnummern zählen ab 1. Die Beschriftungen aller Knöpfe sind Teil der Bilder, eine Schrift braucht das Menü nicht.

**Belegt am Original:** Lage aller Bilder auf dem Hauptbildschirm. In fünf Zuständen (Crime War 1 Spieler normal und schwer, 2 Spieler, Precinct Assault mit 2 und mit 1 Spieler) weichen Original und Engine nur in den laufenden Waffen-Animationen ab (0,06 bis 0,27 % der Bildpunkte, Schwelle 8 je Farbkanal).

Die Nummern und Positionen stehen in `engine/menu/menu.cpp`.

## Bedienung

Aus der EXE gelesen, in der Engine getestet:

- Die Zonen der Stadtkarte wählen schon beim Drücken, Knöpfe lösen beim Loslassen über demselben Knopf aus.
- Crime War: Zone `n` ist wählbar, wenn `n-1` Einsätze geschafft sind. Der Filmknopf erscheint nur bei geschafften Einsätzen.
- Precinct Assault: kein Briefing. Die sechste Karte erscheint erst, wenn alle fünf anderen gewonnen sind. Mit einem Spieler wählt man den Gegner bis zur höchsten auf dieser Karte geschlagenen Stufe.
- Der Moduswechsel setzt die Waffenwahl zurück. Die Waffen werden im Kreis durchgeschaltet, die fünfte je Platz bleibt gesperrt.
- Freigeschaltete Waffen in Crime War nach Zahl geschaffter Einsätze, als Bitmaske für Bordkanone, schwere und Spezialwaffe: `1,1,1`, `3,3,1`, `3,3,3`, `3,7,7`, `7,7,7`, `7,7,15`, `7,15,15`, `15,15,15`, `15,15,15`. Precinct Assault: `15,7,11`.

Neues Spiel: Crime War, 1 Spieler, normal, erster Einsatz, nichts geschafft.

## Ton

**Belegt:** Die neun Menügeräusche sind `WAVE`-Ressourcen 154 bis 162 in `FCopLAPD.exe`. Die Engine lädt die EXE nur als Datendatei und führt nichts daraus aus.

Menümusik hat die PC-Fassung nicht (aus der EXE gelesen): sie importiert aus `winmm` nur `PlaySoundA` und Zeitgeber, spielt keine `MSIC`-Daten im Menü und gibt DirectSound dort frei.

## Filme

MPEG-1 aus `Video/`, gesucht neben `missions` oder eine Ebene darüber. Gespielt über DirectShow von Windows: Bilder gehen durch den Sample-Grabber an das eigene Fenster, der Ton über einen zweiten Sample-Grabber, der mitzählt, an das Standardgerät (im Hintergrundmodus stumm gestellt). Nach jedem Film steht `film <name> sound: <s> s, peak <n>` im Log. **Belegt:** alle 27 Filme liefern ein Bild, ein Film meldet sein Ende, und beim echten Start gehen die Proben von `ea_logo` und `intro` ans Gerät (`the_films_of_the_start_have_sound`, braucht unter Windows ein Audiogerät). Auf macOS und Linux liefert das Programm `ffmpeg` Bild und Ton ([macos.md](macos.md)).

## Ende eines Einsatzes

Gilt für Crime War. Einen eigenen Endbildschirm gibt es nur in Precinct Assault ([precinct-assault.md](precinct-assault.md)): `DrawResultsScreen` (`FCopLAPD.exe 0x4080a0`) läuft nur im Spielzustand 13, und den setzt `UpdateMissionCountdown` (`0x407fe0`) nur, wenn `var 23` = 1 ist.

**Gewonnen**

- Das Skript, das den Einsatz entscheidet, stellt einen Funkspruch an und setzt den Countdown des Endes ([missionslogik.md](formate/missionslogik.md)). Das Spiel läuft weiter, unten rechts steht 3 Sekunden lang das Bild des Funkspruchs: Polizeicode 4, Auftrag erledigt. Das ist das "Banner", das für die PS1-Fassung beschrieben ist.
- Läuft der Countdown ab, endet der Einsatz ohne weiteres Bild: schwarzer Schirm, Abschlussfilm der Karte, dann das Menü. In Einsatz 1 sind das 6 Sekunden. Der erste Teil von Einsatz 7 hat kein solches Bild und geht nach 0,1 Sekunden ohne Film in den zweiten über.
- Keine Taste kürzt den Countdown ab (im Programm gelesen). Den Film bricht eine Taste ab.
- Daten: das `canm` im Strom des Funkspruchs, in allen Karten dasselbe, und seine Stimme (`snds`).

**Verloren**

- Verlieren kann man nur durch den Tod des Walkers: jedes Skript, das den Countdown setzt, setzt auch `var 16` = 1, also gewonnen.
- Kein Text, kein Bild, kein Film. Ton `0x18` (nicht beim Ertrinken), der Walker fliegt auseinander, Anzeigen und Radar bleiben stehen. Nach 900 Takten (3 Sekunden, `UpdateScreenFlash`, `0x4075b0`) lädt das Programm den Einsatz neu, der Ladebalken steht dabei auf dem letzten Bild. Keine Taste kürzt das ab (im Programm gelesen).
- Käme ein Einsatz mit `var 16` ungleich `var 17` ans Ende, ginge das Original ohne Film ins Menü (im Programm gelesen, `0x409630`). In den Dateien kommt das nicht vor.

**Belegt am laufenden Original** (`tools/oracle/scenarios/mission_end.txt`): die Kanone 358 fällt, im selben Schritt wartet Funkspruch 12, 225 Schritte später ist gewonnen (Zustand 11, `var 16` = `var 17`). Nach dem Tod des Walkers vergehen 113 Schritte bis zum Laden. Das Bild von Funkspruch 12 zeichnet das Original dort, wo die Engine es zeichnet (Software-Darstellung: ohne die letzte Bildspalte, für 3D-Karten ganz, so auch die Engine). **Belegt in der Engine:** `mission_end_of_a_win_shows_the_picture_of_its_radio_message`, `mission_end_of_every_map_has_the_same_picture`, `mission_end_of_a_death_is_the_restart_after_three_seconds`.

**Nicht belegt:** Bild und Sieg im selben Lauf des Originals. Ohne Ton lädt es nur den ersten Funkspruch, das Szenario setzt deshalb Funkspruch 12 an dessen Stelle. Den Ladebalken nach dem Tod zeigt die Engine nicht, sie lädt nicht neu.

## Vergleich mit dem Original

Das Original lief auf einem eigenen Desktop mit einer Ersatz-`ddraw.dll`, die nur im Speicher zeichnet. Ton, Meldungsfenster, Cursor und Registry-Schreiben waren abgeschaltet, die Bilder kamen aus den Oberflächen des Spiels, nie vom Bildschirm. Das Werkzeug liegt in `tools/oracle/` ([oracle.md](oracle.md)).

## Offen

- Host und Join haben noch keine Wirkung (spätere Schritte in `plan.md`). Speichern und Laden: `installer.md`, Preferences: `launcher.md`.
- Der Fortschritt bleibt nach einem gewonnenen Einsatz erst mit "Save game" über das Beenden hinaus erhalten, wie im Original.
- Rechtehinweis, Ladebild und Filme sind nicht gegen das Original verglichen.

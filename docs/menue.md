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

## Vergleich mit dem Original

Das Original lief auf einem eigenen Desktop mit einer Ersatz-`ddraw.dll`, die nur im Speicher zeichnet. Ton, Meldungsfenster, Cursor und Registry-Schreiben waren abgeschaltet, die Bilder kamen aus den Oberflächen des Spiels, nie vom Bildschirm. Das Werkzeug liegt in `tools/oracle/` ([oracle.md](oracle.md)).

## Offen

- Host und Join haben noch keine Wirkung (spätere Schritte in `plan.md`). Speichern, Laden und Preferences: `installer.md`.
- Nach einem gewonnenen Einsatz spielt die Engine den Abschlussfilm der Karte und geht ins Menü. Der Fortschritt bleibt erst mit "Save game" über das Beenden hinaus erhalten, wie im Original.
- Rechtehinweis, Ladebild und Filme sind nicht gegen das Original verglichen.

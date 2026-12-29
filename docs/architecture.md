# Aufbau der Engine

Alle Dokumente: [README.md](README.md).

Eigene Engine in C++17 mit Direct3D 9, lauffähig ab Windows XP. Sie liest die Dateien der eigenen Kopie und übernimmt keinen Code aus der Original-EXE, keine Hooks, keine Original-DLLs.

## Schichten

Abhängigkeiten zeigen nur nach unten.

| Ordner | Aufgabe | Hängt ab von |
|---|---|---|
| `app` | `futurecop.exe`: Kommandozeile, Fehlermeldungen, Hauptschleife, Skripteingaben, Einsatz spielen (`mission.cpp`), der Dialog hinter "Preferences". `fcdump.exe`: Missionsdatei auflisten und entpacken | `engine` |
| `launcher` | `re-futurecop-launcher.exe`: was das Spiel zum Launcher von anvil (`anvil::launcher_ui`) beiträgt: Regler, `futurecop.ini`, Spielordner, Bilder und Farben (`installer.md`) | `engine`, anvil |
| `setup` | `re-futurecop-setup.exe` (`installer.md`) | `engine`, Dialoghilfen aus `app` |
| `engine/flow` | Folge der Bildschirme: Hinweis, Filme, Menü, Ladebild. Spielstand (`save.cpp`) | `menu`, `gfx` |
| `engine/menu` | Hauptbildschirm: Zustand, Treffer, Zeichnen. Ohne Fenster | `data`, `gfx` |
| `engine/sim` | X1-Alpha, Kollision, Verfolgerkamera, Autopilot in festen Schritten, ohne Fenster (`steuerung.md`) | `data`, `gfx` |
| `engine/hud` | Anzeige, Radar und Karte als Flächen über dem Bild, ohne Fenster (`anzeige.md`) | `data`, `gfx` |
| `engine/platform` | Fenster mit Direct3D 9, Maus und Tasten in Bildkoordinaten, Tasten- und Gamepadbelegung, Gelände und Modelle zeichnen, Filme (DirectShow), Menügeräusche. Je System eine Umsetzung: `*_win32.cpp` und `film_dshow.cpp`, auf dem Mac `*_sdl.cpp` und `film_ffmpeg.cpp` ([macos.md](macos.md)) | `data`, `gfx`, `core`, Tastennamen aus `sim` |
| `engine/data` | Spieldaten finden und prüfen, Missionsdateien, Gelände, Modelle, Aktoren und Menübilder lesen, Szene aufstellen | `gfx` |
| `engine/gfx` | Bild im Speicher (XRGB, 32 Bit), BMP lesen und schreiben, freie Kamera, ohne Fenster | keine |
| `engine/core` | Hintergrundmodus, `futurecop.ini` | anvil |
| `tests` | `futurecop_test.exe` | alles |

Gemeinsamer Code aller Nachbauten kommt als anvil auf festem Tag (`CMakeLists.txt`): Log, Hintergrundmodus, Skalierung, Testrahmen mit Speichergrenze und Leckprüfung.

## Weg vom Datenträger zum Bild

1. `find_game_data` sucht `FCopLAPD\missions` (CD) oder `missions` (Installation) unter dem Ordner der EXE bzw. unter `-data`, prüft die 16 Missionsdateien auf ihren Kopf `LRTC` und `Load.BMP` auf Vorhandensein.
2. `load_menu_art` liest `febmp.bin`, `Flow` entscheidet, welcher Bildschirm läuft, und setzt sein Bild in ein `Image` (640x480, Filme in ihrer Größe).
3. `Window` legt das Bild in eine Direct3D-Fläche und passt es mit `re::fit` in das Fenster ein. Die Ränder zeigen das Bild verschwommen und gedimmt oder schwarz. Maus und Tasten kommen in Bildkoordinaten zurück.

Start und Menü im Einzelnen: `menue.md`.

## Missionsdateien

`load_mission` liest eine Datei ganz und liefert Ressourcen nach (Typ, Nummer) und Ströme. Unbekannte Chunks oder falsche Größen sind ein Fehler mit Offset, nichts wird übersprungen. Aufbau in `formate.md`.

`fcdump.exe <Datei> [<Ordner>]` zeigt Chunks, Ressourcen und Ströme und schreibt sie bei Angabe eines Ordners dorthin. Die Ausgabe sind Spieldaten und gehört nach `.local/`.

## Gelände

`build_terrain` macht aus `Cptc`, `Ctil` und `Cbmp` einer Mission Dreieckslisten je Texturseite, getrennt nach deckend und halbtransparent. `TerrainView` zeichnet sie mit der Festfunktions-Pipeline und Tiefenpuffer, die Vertexfarbe mit `MODULATE2X` wie im Original (0x80 neutral). Einheit ist die Zelle: x nach Osten, y nach oben, z nach Norden.

Das Gelände hat im ersten Einsatz rund 600000 Vertices. Deshalb rechnet die Grafikkarte die Vertices (Direct3D mit Hardware-Vertexverarbeitung, nur ohne sie auf der CPU: das kostete 200 ms je Bild, FUT-5562), und `build_terrain` merkt sich je Stück der Karte und Liste einen Lauf mit Hüllquader (`Terrain::chunks`). `TerrainView` zeichnet nur die Läufe, deren Quader im Sichtfeld liegen (an der Startstelle von M2C rund 3 % der Vertices), benachbarte Läufe in einem Aufruf. Das Bild bleibt gleich, geprüft mit zehn Kameras mit und ohne Auswahl.

Wasser, laufende und animierte Texturen: `build_terrain` merkt sich je bewegter Ecke, was sich an ihr ändert, `animate_terrain` setzt für den Zeitpunkt nur Texturkoordinaten und Farbe dieser Ecken neu (auf der CPU, je Bild). Alles andere bleibt unberührt.

`-level M2C` springt ohne Menü in eine Missionsdatei mit freier Kamera: W A S D bewegen, E und Q hoch und runter, Pfeiltasten oder Ziehen mit der linken Maustaste drehen, Shift schneller, Esc beendet. Die Ausgabe nennt Zahl der Modelle und Aktoren und zählt die Aktoren je Klasse, unbekannte Klassen als `unknown`.

## Modelle und Aktoren

`parse_model` liest ein `Cobj`, `load_actors` die `Cact` und `Csac`. `build_scene` stellt die Aktoren auf das Gelände: Höhe aus den Bodendreiecken, Drehung aus den Aktorfeldern oder dem Wegenetz, mehrteilige Aktoren (Walker, Türme) an den Anbaupunkten. `scene_mesh` rechnet daraus Dreieckslisten je Texturseite auf der CPU, getrennt nach stehenden Modellen (einmal) und bewegten (je Bild). `TerrainView` zeichnet sie zusammen mit dem Gelände.

Texturkoordinaten der Modelle sind Texelkanten (`floor(u)`), die des Geländes Texelmitten. Die Projektion rückt das Bild um ein halbes Pixel, weil Direct3D 9 die Mitte von Pixel i bei i setzt, das Original bei i + 0,5: sonst zeigte die unterste Zeile einer Fläche über einer Naht die helle Randzeile ihrer Textur (FUT-5477, Hausfront in M2C unter der Lampe, Bild mit `-camera 116,6,-149.92,0,-29,26.4`).

Dazu kommen die Decals und die Effektflächen der Modelle (zur Kamera gedreht, deshalb bekommt `scene_mesh` die Kamera). Beleuchtete Flächen werden je Ecke auf der CPU gerechnet, Rückseiten der Modelle fallen weg.

## Einsatz

Hinter dem Ladebild liest die Anwendung die gewählte Missionsdatei und beginnt den Einsatz, das Ladebild bleibt mindestens 1,5 s stehen. Esc führt zurück ins Hauptbild. Die Simulation läuft in Schritten zu 8/300 s, gezeichnet wird so oft wie möglich.

Nach jedem Schritt des Spielers bewegt `Enemies` (`sim/enemies.cpp`) die Gegner und lässt sie schießen, dann rechnet `Combat` (`sim/combat.cpp`) Zielerfassung, Waffen, Geschosse und Berührung, beide ohne Fenster. `Supplies` (`sim/supplies.cpp`) führt Versorgungsstationen und Fundstücke. Zerstörte Aktoren nimmt es aus `World`, die Anwendung aus der Szene. Regeln in `kampf.md`.

Funksprüche führt `Radio` (`sim/radio.cpp`): Sprüche per Stromname anfordern, sie laufen nacheinander, die Anwendung spielt die Stimme über eine eigene `Voices` und gibt das Bild an die Anzeige und an die Videobildschirme der Welt (`add_screens`, `TerrainView::set_video`).

Die Missionslogik führt `Triggers` (`sim/triggers.cpp`) mit der Stapelmaschine `ScriptMachine` (`sim/script.cpp`): Ladebedingungen der Aktoren, Auslöserboxen, Zeitgeber, Schaden, Zerstörung und Versorgung starten Skripte, diese rufen Funksprüche und Spawner und schicken Nachrichten an Aktoren (`sim/messages.cpp`). Aufzüge und Tore bewegt `Movers` (`sim/movers.cpp`), vor dem Schritt des Spielers, Kraftfelder ziehen ihn mit `ForceFields` (`sim/force_field.cpp`). Was geschieht, steht in der Ausgabe (`trigger box ...`, `spawner message ...`, `spawned actor ...`, `unhandled ...`).

Was zu sehen und zu hören ist, meldet `Combat` als Ereignisse. `Effects` (`sim/effects.cpp`) macht daraus Partikel, Strahlen (`sim/arcs.cpp`) und Tonstarts, die Anwendung baut die Partikel als Dreiecke zur Kamera und spielt die Töne über `Voices` (`platform/sound_*.cpp`). Definitionen, Bilder und Töne kommen aus `GlblData` und der Mission (`data/effects.cpp`).

## Schalter

`futurecop.exe` startet ohne Angaben ins Menü, mit den Daten aus `data=` in `futurecop.ini`, sonst aus seinem Ordner.

| Schalter | Wirkung |
|---|---|
| `-data <Ordner>` | Ordner mit den Spieldaten |
| `-skipintro` | ohne Hinweis, Logo und Intro |
| `-level <Datei>` | Entwickler: Gelände und Aktoren dieser Missionsdatei mit freier Kamera |
| `-play` | Entwickler, mit `-level`: den Einsatz ohne Menü spielen |
| `-weapons <Gun> <Heavy> <Special>` | Entwickler: Waffen des Spielers, je 0 bis 4 in der Reihenfolge des Menüs, geht der Wahl im Menü vor |
| `-difficulty <0-2>` | Entwickler: Schwierigkeit, 0 schwer, 1 normal, 2 leicht, geht der Wahl im Menü vor, ohne Menü gilt sonst 1 (`kampf.md`) |
| `-opponent <0-9>` | Entwickler, mit `-play`: Stufe von Sky Captain in Precinct Assault (`precinct-assault.md`) |
| `-controls modern\|original` | Tastenbelegung |
| `-model <Nummer>` | Entwickler, mit `-level`: nur dieses `Cobj` der Mission, Enter oder Leertaste zeigt das nächste |
| `-time <Sekunden>` | Entwickler, mit `-level`: Stand der Animationen für `-shot` und `-script` |
| `-camera <x,y,z,Gier,Nick[,Öffnung]>` | Startpunkt der freien Kamera (Zellen, Grad) |
| `-res <B>x<H>`, `-fullscreen`, `-windowed` | Fenstergröße, randloses Vollbild (Alt+Enter wechselt), Fenster |
| `-integer`, `-borders blur\|black` | nur ganzzahlig skalieren, Art der Ränder |
| `-cheats`, `-menukey <F1-F12>` | das Menü hinter F10 (`app/internal_menu.h`) hat einen Teleporter in jedes Level; seine Taste. Ungesehen bleibt es zu, ein Test öffnet es mit `FUTURECOP_MENU_TEST=1` |
| `-background` | Fenster außerhalb aller Bildschirme, ohne Fokus und Ton, keine MessageBox |
| `-script <Datei>` | Eingaben aus der Datei abspielen und enden (schließt `-background` ein) |
| `-shot <Datei.bmp>`, `-quit` | erstes Bild speichern bzw. nach dem ersten Bild enden |
| `-showcase-record <Datei.mp4>`, `-showcase-speed <n>`, `-showcase-nomusic` | der Autopilot-Lauf als Video, siehe unten |

Ein Skript hat je Zeile einen Befehl, `#` beginnt eine Kommentarzeile: `wait <ms>`, `heard <Film> <Sekunden>` (wartet beim Start, bis dieser Film so viel Ton abgespielt hat, oder auf das Menü), `click <x> <y>` (Bildkoordinaten), `key <Taste>` (drücken und loslassen), `keydown`, `keyrepeat` (gehalten) und `keyup <Taste>` mit `escape`, `enter`, `space`, `tab`, `up`, `down`, `left`, `right`, `pageup`, `pagedown`, `f1` bis `f12`, `shot <Datei.bmp>`, `quit`, mit `-level` auch `camera <x> <y> <z> <Gier> <Nick>`. Im Einsatz kommen `hold <Tasten> <Schritte>` (`forward`, `back`, `left`, `right`, `jump`, `action`, `jinkleft`, `jinkright`, `transform`, `view`, `map`, `gun`, `heavy`, `special`, `target`, `none`, mit `+` verbunden), `goto <x> <z>` (Autopilot mit Gehen und Springen), `kill <Aktor>` (hindrehen und schießen, bis er weg ist), `won` (scheitert ohne Sieg), `film <Schritte> <Ordner>` (ab hier alle so viele Schritte ein Bild), `place <x> <z> [Blickrichtung]` (dorthin setzen, Blickrichtung 4096 je Umdrehung, 0 nach Osten, 1024 nach Süden), `radio <Strom>` (Funkspruch anfordern), `boost` (alle drei Waffen verstärken) und `where` (Standort, Munition, verstärkte Schüsse und Nummern der drei Waffen, eingeschalteter Schild, Ausschnitt der offenen Karte, Kamera mit Lage, Gier, Nick und Ansicht, Ziel und dessen Trefferpunkte ausgeben) dazu. `hold`, `goto` und `kill` rechnen ihre Schritte sofort, nicht in Echtzeit, und ein Skript liest weder Tastatur noch Gamepad. Klicks und Tasten gehen unter Windows als dieselben Fensternachrichten ins Programm wie die des Spielers.

`-showcase-record` (`app/showcase.cpp`, braucht `ffmpeg` im PATH) nimmt den Autopilot-Lauf als Video auf: alle Missionen mit ihren Routen und Waffen (`app/stages.h`, die Routen stecken in der EXE), mit `-level` nur diese Karte, mit `-level` und `-script` die Zeilen der Datei. Die Engine zeichnet 1920x1080 ungesehen, 30 Bilder je Sekunde; ein Mischer in Software (`engine/platform/mixer.h`) liefert den Ton ohne Tongerät. Oben rechts steht der laufende Schritt, vor jeder Mission eine Titeltafel. Die Bilder entstehen nach den Logikschritten, der Lauf ist derselbe wie ohne Aufnahme. Hintergrundmusik spielt die Engine noch keine und das Video zeigt keine Filme, darum ist es auch ohne `-showcase-nomusic` ohne Musik. Neben dem Video liegt `<Name>.txt` mit Länge, Tempo, Ende, Zahl der Hilfen (`tough`) und Zeitmarken der Missionen.

Ohne Hintergrundmodus liest das Programm `futurecop.ini` neben der EXE und legt sie beim ersten Start mit den Vorgaben an (`data`, `skip_intro`, `window`, `width`, `height`, `integer_scale`, `borders`, `controls`, `menu_key`, `cheats`, `performance_display`, `performance_corner`, `launcher_args`). Die Kommandozeile geht vor. Unter Windows ist die Datei UTF-16 LE mit BOM, sonst schreiben die Profilfunktionen die ANSI-Codepage und aus Buchstaben außerhalb davon werden Fragezeichen; eine ältere ANSI-Datei wird beim Lesen inhaltsgleich umgeschrieben (`engine/core/settings.cpp`, Tests `settings_keep_a_data_folder_in_any_alphabet` und `launcher_saves_a_game_folder_in_any_alphabet`). Im Hintergrundmodus zählt nur die Kommandozeile, auch `-skipintro`; aus der Datei wird dann nur `data` gelesen, ohne sie anzulegen.

**Performance display** (anvil `re/perf.h`, `engine/platform/window_performance.cpp`): off by default, `performance_display` (`off`, `small`, `detailed`) and `performance_corner` in the ini, the launcher and the F10 menu, Ctrl+F11 goes on a level and the game does not see that press. `Window::present()` draws it over the finished picture; `Window::capture` leaves it out, and in background mode (tests, scripts, videos, `-shot`) it is shut.

Rückgabewerte: 0 in Ordnung, 1 Spieldaten unbrauchbar, 2 Fenster, Renderer, Ausgabe oder Skript gescheitert. `FUTURECOP_BACKGROUND=1` wirkt wie `-background`, Meldungen gehen dann nach stderr und in den Debugger-Ausgabestrom.

## Bauen und prüfen

| Befehl | Wirkung |
|---|---|
| `uv run --no-project python -I tools/build.py` | Build mit v141_xp nach `.local/bin`, XP-Prüfung, Tests (`--no-test` ohne) |
| `uv run --no-project python -I tools/build_setup.py` | Setup bauen, Tests ohne Spieldaten, wie in CI (`installer.md`) |
| `uv run --no-project python -I tools/progress.py --record` | letzten vollen Testlauf in Kurve, Tabelle und README übernehmen |
| `uv run --no-project python -I tools/check.py` | Format, Lint der geänderten Dateien, Tests mit AddressSanitizer, ohne Spieldaten |
| `uv run --no-project python -I tools/check.py --full` | dazu Leckprüfung, beides mit den Spieldaten aus `.local/game` |
| `uv run --no-project python -I tools/oracle/run.py <script>` | the original, unattended, for comparison (`oracle.md`) |
| `uv run --no-project --with pillow python -I tools/shots.py` | Galerie im README neu aufnehmen (`docs/images/shots.txt`, braucht Spieldaten und Build; `--check` prüft nur) |

Tests mit Spieldaten (`RE_TEST_DATA`) werden ohne `.local/game` übersprungen. Worktrees nehmen die Daten des Hauptarbeitsbaums.

Unsichtbare Läufe brauchen einen wachen Bildschirm: bei laufendem Bildschirmschoner gibt es kein Direct3D-9-Gerät, die Fenster-Tests und `-shot` schlagen dann fehl.

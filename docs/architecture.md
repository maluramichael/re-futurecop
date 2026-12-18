# Aufbau der Engine

Eigene Engine in C++17 mit Direct3D 9, lauffähig ab Windows XP. Sie liest die Dateien der eigenen Kopie und übernimmt keinen Code aus der Original-EXE, keine Hooks, keine Original-DLLs.

## Schichten

Abhängigkeiten zeigen nur nach unten.

| Ordner | Aufgabe | Hängt ab von |
|---|---|---|
| `app` | `futurecop.exe`: Kommandozeile, Fehlermeldungen, Hauptschleife. `fcdump.exe`: Missionsdatei auflisten und entpacken | `engine` |
| `engine/platform` | Fenster und Direct3D-9-Gerät | `gfx`, `core` |
| `engine/data` | Spieldaten finden und prüfen, Missionsdateien lesen | keine |
| `engine/gfx` | Bild im Speicher (XRGB, 32 Bit), BMP lesen und schreiben, ohne Fenster | keine |
| `engine/core` | Hintergrundmodus | anvil |
| `tests` | `futurecop_test.exe` | alles |

Gemeinsamer Code aller Nachbauten kommt als anvil auf festem Tag (`CMakeLists.txt`): Log, Hintergrundmodus, Skalierung, Testrahmen mit Speichergrenze und Leckprüfung.

## Weg vom Datenträger zum Bild

1. `find_game_data` sucht `FCopLAPD\missions` (CD) oder `missions` (Installation) unter dem Ordner der EXE bzw. unter `-data`, prüft die 16 Missionsdateien auf ihren Kopf `LRTC` und `Load.BMP` auf Vorhandensein.
2. `load_bmp` liest `Load.BMP` (640x480, 16 Bit) in ein `Image`.
3. `Window` legt das Bild in eine Direct3D-Fläche und passt es mit `re::fit` in das Fenster ein (schwarze Ränder, linear gefiltert).

## Missionsdateien

`load_mission` liest eine Datei ganz und liefert Ressourcen nach (Typ, Nummer) und Ströme. Unbekannte Chunks oder falsche Größen sind ein Fehler mit Offset, nichts wird übersprungen. Aufbau in `formate.md`.

`fcdump.exe <Datei> [<Ordner>]` zeigt Chunks, Ressourcen und Ströme und schreibt sie bei Angabe eines Ordners dorthin. Die Ausgabe sind Spieldaten und gehört nach `.local/`.

## Schalter

`futurecop.exe [-data <Ordner>] [-shot <Datei.bmp>] [-background] [-quit]`

Rückgabewerte: 0 in Ordnung, 1 Spieldaten unbrauchbar, 2 Fenster, Renderer oder Ausgabe gescheitert.

Hintergrundmodus (`-background`, `-shot` oder `FUTURECOP_BACKGROUND=1`): Fenster außerhalb aller Bildschirme, ohne Fokus, keine MessageBox. Meldungen gehen nach stderr und in den Debugger-Ausgabestrom.

## Bauen und prüfen

| Befehl | Wirkung |
|---|---|
| `pwsh -File tools/build.ps1` | Build mit v141_xp nach `.local/bin`, XP-Prüfung, Tests (`-NoTest` ohne) |
| `pwsh -File tools/check.ps1` | Format, Lint der geänderten Dateien, Tests mit AddressSanitizer, ohne Spieldaten |
| `pwsh -File tools/check.ps1 -Full` | dazu Leckprüfung, beides mit den Spieldaten aus `.local/game` |

Tests mit Spieldaten (`RE_TEST_DATA`) werden ohne `.local/game` übersprungen. Worktrees nehmen die Daten des Hauptarbeitsbaums.

Unsichtbare Läufe brauchen einen wachen Bildschirm: bei laufendem Bildschirmschoner gibt es kein Direct3D-9-Gerät, die Fenster-Tests und `-shot` schlagen dann fehl.

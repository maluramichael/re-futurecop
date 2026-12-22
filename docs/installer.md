# Setup, Launcher, Spielstand

## Was ein Spieler bekommt

`re-futurecop-setup.exe` trägt `futurecop.exe`, `re-futurecop-launcher.exe`, `LICENSE` und `NOTICE` in sich, keine Spieldateien. Es installiert für den angemeldeten Benutzer nach `%LOCALAPPDATA%\Programs\re-futurecop`, ohne Adminrechte, legt eine Verknüpfung im Startmenü (auf Wunsch auch auf dem Desktop) auf den Launcher an und trägt sich unter Apps ein. Den Ordner der CD oder Installation merkt es sich als `data=` in `futurecop.ini`, dort wird nichts geändert.

Deinstallieren entfernt Programme und Verknüpfungen. `futurecop.ini` und `futurecop.sav` bleiben, dann bleibt auch der Ordner. Eine Neuinstallation über eine alte behält alle Einstellungen.

| Aufruf | Wirkung |
|---|---|
| ohne Schalter | Fenster: Ordner wählen, installieren, deinstallieren |
| `/S /game <Ordner> [/desktop]` | ohne Fenster installieren |
| `/S /uninstall` | ohne Fenster deinstallieren |

Rückgabewerte: 0 in Ordnung, 1 gescheitert, 3 keine Spieldaten im Ordner. Protokoll in `%TEMP%\re-futurecop-setup.log`. Für Tests legt `/testroot <Ordner>` Programm, Startmenü und Desktop darunter an und den Apps-Eintrag unter `HKCU\Software\re-futurecop-test`.

Die EXE-Dateien sind nicht signiert, Windows SmartScreen warnt deshalb beim ersten Start.

## Launcher

`re-futurecop-launcher.exe` zeigt die Einstellungen aus `futurecop.ini` und startet mit "Play" die `futurecop.exe` neben sich. "Play" geht nur, wenn die Spieldaten gefunden werden. Zusätzliche Schalter für Entwickler stehen in `launcher_args`. Derselbe Dialog ohne "Play" und Schalter öffnet sich über "Preferences" im Hauptbild (`app/settings_dialog.cpp`). Aus dem Spiel heraus gilt die Steuerung ab dem nächsten Einsatz, Datenordner und Fenstereinstellungen ab dem nächsten Start.

## Der ganze Weg in einem Lauf

`pwsh -File tools/slice.ps1` geht den Weg eines Spielers ohne Spieler: Setup aus diesem Stand bauen, in den leeren Ordner `.local/slice` installieren (`/testroot`), im installierten Launcher "Play" drücken (`re-futurecop-launcher.exe -play` wartet auf das Spiel und gibt dessen Rückgabewert zurück), im Hauptbild auf Start klicken, den Autopiloten den ersten Einsatz gewinnen lassen und wieder deinstallieren. Unsichtbar, ohne Ton, unter der Speichergrenze aus `tools/guard.py`, Protokoll in `.local/slice/slice.log`. Braucht Spieldaten, etwa zwei Minuten.

**Belegt** durch diesen Lauf am 22.12.2026. Nicht abgedeckt: die Fenster von Setup und Launcher mit der Maus, die Filme vor dem Hauptbild (`-skipintro`), Ton und die SmartScreen-Warnung.

## Spielstand

"Save game" schreibt `futurecop.sav` neben die EXE, "Load game" liest sie. Wie im Original gibt es einen Stand, gespeichert wird zwischen den Einsätzen: Modus, Spielerzahl, Schwierigkeit, Waffenwahl, gewählte und erreichte Zone, geschlagene Stufen in Precinct Assault. Das Format ist ein eigenes Textformat (`engine/flow/save.cpp`), Stände des Originals werden nicht gelesen. Eine unvollständige Datei oder Werte außerhalb der Bereiche werden abgelehnt, der Stand im Spiel bleibt dann unverändert.

## Release

`pwsh -File tools/build-setup.ps1 -Version x.y.z` baut das Setup und lässt die Tests ohne Spieldaten laufen. `pwsh -File tools/release.ps1 -Version x.y.z` setzt das Tag `v<Version>`, der Workflow `.github/workflows/build.yml` baut daraus und legt das GitHub-Release an (Text in `tools/release-notes.md`).

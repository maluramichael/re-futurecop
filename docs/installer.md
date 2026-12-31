# Setup, Launcher, Spielstand

## Was ein Spieler bekommt

`re-futurecop-setup.exe` trägt `futurecop.exe`, `re-futurecop-launcher.exe`, `LICENSE`, `NOTICE` und `OFL.txt` (Schriften des Launchers) in sich, keine Spieldateien. Es installiert für den angemeldeten Benutzer nach `%LOCALAPPDATA%\Programs\re-futurecop`, ohne Adminrechte, legt eine Verknüpfung im Startmenü (auf Wunsch auch auf dem Desktop) auf den Launcher an und trägt sich unter Apps ein. Den Ordner der CD oder Installation merkt es sich als `data=` in `futurecop.ini`, dort wird nichts geändert.

Deinstallieren entfernt Programme und Verknüpfungen. `futurecop.ini` und `futurecop.sav` bleiben, dann bleibt auch der Ordner. Eine Neuinstallation über eine alte behält alle Einstellungen.

| Aufruf | Wirkung |
|---|---|
| ohne Schalter | Fenster: Ordner wählen, installieren, deinstallieren |
| `/S /game <Ordner> [/desktop]` | ohne Fenster installieren |
| `/S /uninstall` | ohne Fenster deinstallieren |

Rückgabewerte: 0 in Ordnung, 1 gescheitert, 3 keine Spieldaten im Ordner. Protokoll in `%TEMP%\re-futurecop-setup.log`. Für Tests legt `/testroot <Ordner>` Programm, Startmenü und Desktop darunter an und den Apps-Eintrag unter `HKCU\Software\re-futurecop-test`.

Die EXE-Dateien sind nicht signiert, Windows SmartScreen warnt deshalb beim ersten Start.

## Launcher

`re-futurecop-launcher.exe` ist der Launcher von anvil (`anvil::launcher_ui`, ab 0.9.0); im Repo liegt nur, was Future Cop dazu beiträgt (`launcher/`). Er zeigt, was in `futurecop.ini` neben der EXE steht, schreibt nur geänderte Werte zurück (Kommentare und fremde Schlüssel bleiben) und startet mit "Play" die `futurecop.exe` neben sich. "Play" geht nur, wenn die Spieldaten vollständig sind, sonst steht der Grund beim Spielordner und im Fuß der Einstellungsseiten.

| Seite | Inhalt |
|---|---|
| Game | Vorspann überspringen, Cheats (Tab Teleporter im F10-Menü) |
| Picture | Fenstergröße (auch frei eingetippt), randloses Vollbild, ganzzahlig skalieren, weiche Ränder |
| Sound | Lautstärke: gesamt, Effekte, Musik, Funk, Filme |
| Controls | moderne oder originale Tasten, Taste des F10-Menüs, eigene Tasten und Pad-Knöpfe je Aktion |

Jeder Schlüssel der ini und jeder Schalter der Engine hat ein Bedienelement, außer `-background` und den Werkzeugen für Entwickler ([switches.md](switches.md), durch den Launcher mit `-set -<Schalter>=<Wert>`). Das halten `launcher_every_switch_has_a_control` und `launcher_every_key_of_the_ini_has_a_control`. Läuft der Launcher selbst unsichtbar, gibt er die Einstellungen als Schalter an die Engine weiter, weil die im Hintergrund nur `data` aus der Datei liest; sonst liest die Engine die Datei selbst, damit "Preferences" im Spiel weiter gelten.

Die Bilder in `launcher/art/` sind aus der Grafik des Spiels zusammengesetzt, nichts ist gezeichnet oder generiert: `title.png` randlos auf der Startseite, `lettering.png` darüber, `spine.png` als DVD-Rücken neben den Einstellungsseiten. Sie stehen in der EXE und brauchen keine Spieldaten. Schalter ohne Maus: `-data`, `-ini`, `-set id=wert`, `-save`, `-play`, `-tab`, `-shot <png>`, `-quit`, `-background`. Ohne `-ini` liest und schreibt ein unsichtbarer Lauf keine Einstellungen.

Der Dialog "Preferences" im Hauptbild ist ein eigener, kleiner Windows-Dialog der Engine (`app/settings_dialog.cpp`). Aus dem Spiel heraus gilt die Steuerung ab dem nächsten Einsatz, Datenordner und Fenstereinstellungen ab dem nächsten Start.

## Der ganze Weg in einem Lauf

`uv run --no-project python -I tools/slice.py` geht den Weg eines Spielers ohne Spieler: Setup aus diesem Stand bauen, in den leeren Ordner `.local/slice` installieren (`/testroot`), im installierten Launcher "Play" drücken (`re-futurecop-launcher.exe -ini <Datei> -play` wartet unsichtbar auf das Spiel und gibt dessen Rückgabewert zurück), im Hauptbild auf Start klicken, den Autopiloten den ersten Einsatz gewinnen lassen und wieder deinstallieren. Unsichtbar, ohne Ton, unter der Speichergrenze aus `tools/guard.py`, Protokoll in `.local/slice/slice.log`. Braucht Spieldaten, etwa zwei Minuten.

**Belegt** durch diesen Lauf am 22.12.2026. Nicht abgedeckt: die Fenster von Setup und Launcher mit der Maus, die Filme vor dem Hauptbild (`-skipintro`), Ton und die SmartScreen-Warnung.

## Spielstand

"Save game" schreibt `futurecop.sav` neben die EXE, "Load game" liest sie. Wie im Original gibt es einen Stand, gespeichert wird zwischen den Einsätzen: Modus, Spielerzahl, Schwierigkeit, Waffenwahl, gewählte und erreichte Zone, geschlagene Stufen in Precinct Assault. Das Format ist ein eigenes Textformat (`engine/flow/save.cpp`), Stände des Originals werden nicht gelesen. Eine unvollständige Datei oder Werte außerhalb der Bereiche werden abgelehnt, der Stand im Spiel bleibt dann unverändert.

## Release

`uv run --no-project python -I tools/build_setup.py --version x.y.z` baut das Setup und lässt die Tests ohne Spieldaten laufen. `uv run --no-project python -I tools/release.py --version x.y.z` setzt das Tag `v<Version>`, der Workflow `.github/workflows/build.yml` baut daraus und legt das GitHub-Release an (Text in `tools/release-notes.md`).

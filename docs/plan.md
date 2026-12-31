# Plan

Eigene Engine (C++17, Direct3D 9, ab Windows XP), gebaut als Slice in Spielreihenfolge: Jeder Schritt ist erst fertig, wenn er dem Original gleicht. Zielfassung ist die Windows-CD (US).

## Schritte

| | Schritt | Fertig, wenn |
|---|---|---|
| S1 | Gerüst: Build, Fenster, Datenprüfung der CD, Hintergrundmodus, Tests | `futurecop.exe` erkennt die Spieldaten und zeigt ein Ladebild |
| S2 | Containerleser für die Missionsdateien | Alle 16 Dateien lassen sich vollständig auflisten, `formate.md` ist belegt |
| S3 | Start bis Einsatz: Logos, Intro, Menü, Zonenwahl, Briefing, Waffenwahl (die PC-Fassung hat keine Menümusik, `menue.md`) | Vom Start bis "Einsatz beginnt" wie im Original |
| S4 | Gelände und Texturen des ersten Einsatzes | Karte mit freier Kamera sichtbar |
| S5 | Modelle und Aktoren | Alle Objekte stehen an ihrem Platz und animieren |
| S6 | X1-Alpha: Walker, Hover, Kamera, Kollision | Die Karte ist begehbar und befahrbar |
| S7 | Kampf: Waffen, Gegner, Schaden, HUD, Radar, Effekte | Ein Gefecht läuft wie im Original |
| S8 | Skripte und Auslöser, Boss, Autopilot | Erster Einsatz von Anfang bis Ende durchspielbar |
| S9 | Rahmen: Speichern, Einstellungen, Launcher, Setup | Ein Fremder installiert und spielt |
| S10 | Einsätze 2 bis 8 in Spielreihenfolge | Autopilot bis zum Abspann |
| S11 | Precinct Assault mit KI, Geheimkarte, Koop | Alle sechs Karten spielbar |

## Einsätze und Dateien

Belegt (18.12.2026): `FCopLAPD.exe` enthält je Karte Dateiname, Briefing-Film, Intro-Film und Ladebild (`tests/test_formats.cpp`). Die Nummer im Briefing-Film ist die Spielreihenfolge. Sprachströme `<a>_<bb>_<cc>.stream` hat nur Crime War. Ihre häufigste Nummer `a` ist nicht die Spielreihenfolge.

### Crime War

| Einsatz | Datei | Briefing | Intro | Ladebild | Sprachnummer `a` |
|---|---|---|---|---|---|
| 1 Griffith Park | `M2C` | `brief1` | `po_griff` | `LdGrf` | 1 |
| 2 Zuma Beach | `M3A` | `brief2` | `po_zuma` | `LdCuc` | 2 |
| 3 La Brea Tar Pits | `M3B` | `brief3` | `po_walka` | `LdMaw` | 4 |
| 4 Venice Beach | `OV` | `brief4` | `po_venice` | `LdOV` | 3 |
| 5 Hell's Gate Prison | `M1A1` | `brief5` | `po_hell` | `LdHg` | 8 |
| 6 Studio City | `Un` | `brief6` | `po_studio` | `LdUN` | 6 |
| 7 LAX Spaceport | `LAX1`, `LAX2` | `brief7` | `po_space` | `LdLAX1`, `LdLAX2` | 5 |
| 8 Long Beach | `M4A1` | `brief8` | `po_lbeach` | `LdLb` | 7 |

Die Einsatznamen stammen aus `spielablauf.md`, ihre Zuordnung zur Nummer also von dort. `LAX2` ist der zweite Teil von Einsatz 7 (`app/stages.h`), es steht nicht in der Tabelle der EXE.

### Precinct Assault

| Datei | Intro | Ladebild | Karte |
|---|---|---|---|
| `ConFt` | `po_jungle` | `LdConF` | Urban Jungle |
| `HK` | `po_hk` | `LdHk` | Hollywood Keys |
| `OVMP` | `po_ovmp` | `LdOVMP` | Venice Beach |
| `JOKE` | `po_joke` | `LdJk` | Bug Hunt (im Bild gesehen) |
| `Mp` | `po_mp` | `Load` | La Cantina (am Menübild gesehen, `precinct-assault.md`) |
| `Slim` | `po_slim` | `LdSlim` | Proving Grounds (gleicht `JOKE` in Größe und Start) |

`GlblData` ist die gemeinsame Datei. Regeln, Preise und der Gegner dieses Modus: [precinct-assault.md](precinct-assault.md).

## Regeln für die Umsetzung

- Keine Fremdbibliothek außer dem gemeinsamen Code aus dem Playbook und SDL2 auf macOS und Linux. Formate selbst an den Dateien prüfen (`formate.md`).
- Kopflose Tests gegen die eigenen Spieldaten, ohne Fenster und Ton.

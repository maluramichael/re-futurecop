# Plan

Eigene Engine (C++17, Direct3D 9, ab Windows XP), gebaut als Slice in Spielreihenfolge: Jeder Schritt ist erst fertig, wenn er dem Original gleicht. Zielfassung ist die Windows-CD (US).

## Schritte

| | Schritt | Fertig, wenn |
|---|---|---|
| S1 | Gerüst: Build, Fenster, Datenprüfung der CD, Hintergrundmodus, Tests | `futurecop.exe` erkennt die Spieldaten und zeigt ein Ladebild |
| S2 | Containerleser für die Missionsdateien | Alle 16 Dateien lassen sich vollständig auflisten, `formate.md` ist belegt |
| S3 | Start bis Einsatz: Logos, Intro, Menü, Zonenwahl, Briefing, Waffenwahl, Menümusik | Vom Start bis "Einsatz beginnt" wie im Original |
| S4 | Gelände und Texturen des ersten Einsatzes | Karte mit freier Kamera sichtbar |
| S5 | Modelle und Aktoren | Alle Objekte stehen an ihrem Platz und animieren |
| S6 | X1-Alpha: Walker, Hover, Kamera, Kollision | Die Karte ist begehbar und befahrbar |
| S7 | Kampf: Waffen, Gegner, Schaden, HUD, Radar, Effekte | Ein Gefecht läuft wie im Original |
| S8 | Skripte und Auslöser, Boss, Autopilot | Erster Einsatz von Anfang bis Ende durchspielbar |
| S9 | Rahmen: Speichern, Einstellungen, Launcher, Setup | Ein Fremder installiert und spielt |
| S10 | Einsätze 2 bis 8 in Spielreihenfolge | Autopilot bis zum Abspann |
| S11 | Precinct Assault mit KI, Geheimkarte, Koop | Alle sechs Karten spielbar |

## Einsätze und Dateien

Belegt (18.12.2026): Neun Dateien enthalten nummerierte Sprachströme (`<a>_<bb>_<cc>.stream`), das ist Crime War. Sechs enthalten nur Musikströme (`m000N.stream`), das passt zu den sechs Karten von Precinct Assault. `GlblData` ist die gemeinsame Datei.

| Datei | Sprachnummer `a` | Einsatz |
|---|---|---|
| `M2C` | 1 | 1 Griffith Park (vermutet) |
| `M3A` | 2 | offen |
| `OV` | 3 | offen |
| `M3B` | 4 | offen |
| `LAX1`, `LAX2` | 5 | 7 LAX Spaceport (Dateiname) |
| `Un` | 6 | offen |
| `M4A1` | 7 | offen |
| `M1A1` | 8 | 5 Hell's Gate (vermutet) |
| `ConFt`, `HK`, `JOKE`, `Mp`, `OVMP`, `Slim` | keine | Precinct Assault. `HK` Hollywood Keys, `JOKE` Bug Hunt, `Mp` La Cantina: vermutet |

Die Sprachnummer ist nicht die Spielreihenfolge. Die Zuordnung wird in S2 und S4 an Gelände und Briefing geprüft.

## Regeln für die Umsetzung

- Keine Fremdbibliothek außer dem gemeinsamen Code aus dem Playbook. Formate selbst an den Dateien prüfen (`formate.md`).
- Kopflose Tests gegen die eigenen Spieldaten, ohne Fenster und Ton.

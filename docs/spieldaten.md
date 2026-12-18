# Spieldaten der CD

Belegt an der eigenen CD (US-Fassung, 18.12.2026). Die Engine liest diese Dateien aus der eigenen Kopie, nichts davon gehört ins Repo.

Die CD enthält die Missionsdaten zweimal, in zwei Byte-Reihenfolgen:

| Ordner | Erste Bytes | Bedeutung |
|---|---|---|
| `FCopLAPD/missions/` | `LRTC` | Windows, little endian. **Diese liest die Engine.** |
| `MISSIONS/` | `CTRL` | big endian, vermutlich die Mac-Fassung |

- `FCopLAPD/FCopLAPD.exe`: SHA-256 beginnt mit `2dcdd1e78b99`.
- `FCopLAPD/febmp.bin`: Inhalt noch nicht untersucht (vermutlich Menübilder).
- `FCopLAPD/missions/*.BMP`: 16 Lade- und Menübilder, unkomprimiert. `Load.BMP` (640x480, 16 Bit) zeigt die Engine zurzeit; `LdMaw.BMP` hat 24 Bit, `Legal_E.BMP` misst 640x512.
- `Video/`: 27 Filme als `*.mpg`, zusammen 165 MB.

## Missionsdateien unter `FCopLAPD/missions/`

Eine Containerdatei je Karte, ohne Endung, Aufbau in `formate.md`.

| Datei | Bytes |
|---|---|
| `ConFt` | 10616832 |
| `GlblData` | 3612672 |
| `HK` | 11378688 |
| `JOKE` | 11255808 |
| `LAX1` | 10715136 |
| `LAX2` | 9928704 |
| `M1A1` | 9510912 |
| `M2C` | 11354112 |
| `M3A` | 10985472 |
| `M3B` | 11255808 |
| `M4A1` | 22511616 |
| `Mp` | 15360000 |
| `OV` | 12189696 |
| `OVMP` | 10764288 |
| `Slim` | 11354112 |
| `Un` | 15286272 |

Welche Datei zu welchem Einsatz oder welcher Arena gehört: `plan.md`.

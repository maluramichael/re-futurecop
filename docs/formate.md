# Dateiformate (Windows-Fassung)

Stand 18.12.2026. **Belegt** heißt an den Dateien der eigenen CD geprüft. **Vermutet** heißt Vorwissen, das vor dem Gebrauch an den Dateien zu prüfen ist und erst mit einem Test als belegt gilt.

## Missionscontainer (`FCopLAPD/missions/*`)

Belegt:

- IFF-artig: Tag (4 Byte, rückwärts geschrieben, `LRTC` = `CTRL`), dann `u32` Größe einschließlich der 8 Byte Kopf, little endian.
- Erster Chunk `CTRL`, Größe 0x18: bei +0x0C, +0x10 und +0x14 drei Größen. In `M1A1` ergeben sie zusammen die Dateigröße.
- Alle Missionsdateien sind Vielfache von 0x6000 Byte.

Vermutet:

- Die drei Größen sind MUSIC, SWVR (Ströme) und DATA; in der Datei stehen die Teile in der Reihenfolge DATA, SWVR, MUSIC.
- 0x6000 ist ein Blockraster, Lücken füllt der Chunk `FILL`.
- `SHOC`: Untertyp bei +16. `SHDR`: Ressourcentyp bei +24, Nummer bei +28. `SDAT`: Nutzdaten ab +20, folgen ihrem Kopf und werden aneinandergehängt.
- Ressourcen werden über (Typ, Nummer) angesprochen. Das Paar ist nicht eindeutig (globale und Missionsdatei haben je eigene Tontabellen).
- `SWVR` benennt den folgenden Strom: `FILE` und Name ab +20, nullterminiert.

## Ressourcentypen (vermutet)

| Typ | Inhalt |
|---|---|
| `Cbmp` | Textur: `CCB `, `PX16` (256x256, 16 Bit ARGB1555, Alpha setzt das Spiel zur Laufzeit), `LkUp`, `PLUT` |
| `Cobj` | 3D-Modell |
| `Ctil` | Geländestück |
| `Cptc` | Kartenraster |
| `Cact`, `Csac` | Aktoren und Spawner |
| `Cnet` | Wegenetz (gerichteter Graph, `tNOD`) |
| `Cfun` | Auslöser |
| `RPNS` | Skripte (Bytecode, je Skript mit 0x00 beendet, Stapelmaschine) |
| `Cpyr` | Partikel |
| `Cfnt` | Schrift |
| `Cdcs` | Decals |
| `Cshd`, `Csfx` | Tontabellen |
| `Ctos` | Sprachclips |
| `Cwav`, `snds`, `canm` | Effekte, Stimme, kleine Animationen |
| `Cctr` | unbekannt |

## Gelände (vermutet)

`Cptc` enthält `GRDB`: ab Chunkinhalt +0x04 Anzahl, Breite, Höhe (je `u32`), +0x1C Randbereich, ab +0x24 Raster aus `u32`.

`Ctil` enthält `Sect` (16x16 Zellen) und `SLFX` (Animation der Vertexfarben, Wasser). Offsets im Inhalt von `Sect`:

| Offset | Inhalt |
|---|---|
| 0x000 | `u16` Farbanzahl, 0x002 `u16` Anzahl Texturkoordinatenpaare |
| 0x004 | Höhen: 17x17 Punkte zu je 3 Byte (Boden, Mitte, oben), Welthöhe = Byte/32, ein Stück = 16x16 Einheiten |
| 0x367 | Nullbyte |
| 0x368 | vier Bodenarten (Wasser, Schaden, Förderband) |
| 0x36C | 84 Byte Culling (1 + 4 + 16 Einträge Radius und Höhe) |
| 0x3C0 | zwei `i8` UV-Scroll, 0x3C2 `u16` Größe der Kachelliste |
| 0x3C4 | 256 x `u16` Zellen (`erste Kachel << 6 \| Anzahl`), 0x5C4 `u16` Kachelzahl << 6 |
| 0x5C8 | Kacheln `u32` (Bits 1-10 Offset der Koordinaten, 15-21 Form, 22-31 Textur), danach uv-Paare, danach Texturen `u16` (Bits 8-10 Seite, 0x2000 vier statt drei Ecken, 13-15 Zeichenart) |

## Modelle `Cobj` (vermutet)

- Unterchunks: `4DGI` Kopf, `3DTL` Texturen, `3DQL` Flächen, `3DRF`, `4DVL` Vertices, `4DNL` Normalen, `3DRL` Breiten, `3DHY`, `3DHS`, `3DMI` Skelett und Anbaupunkte, `3DBB` Grenzen, `AnmD` Animationsspuren, `3DTA` UV-Animation.
- `4DVL`, `4DNL`: `u32` Frame, `u32` Anzahl, je `i16 x, y, z, pad`. In die Welt: `(-x, y, z) / 512`.
- `3DQL`: `u32`, `u32` Anzahl, je 12 Byte: 2 Flagbytes, `u16` Offset in `3DTL`, 4 Vertex- und 4 Normalenindizes (`u8`). Eckenzahl in Bits 0-2 des zweiten Flagbytes.
- `3DTL`: `u32`, dann Einträge; texturiert 16 Byte (Art und Farbe 4 Byte, vier uv-Paare, `u32` Texturseite).

## Ton und Film (vermutet)

| Was | Format |
|---|---|
| Effekte `Cwav` | fertige RIFF-WAV, 16 Bit, 22050 Hz |
| Stimme `snds` | `u32` Anzahl, dann 8 Bit unsigned mono 22050 Hz |
| Musik `MSIC` | +20 `u16` Blockzahl, +22 `u16` Blocknummer, +24 `u32` Frames, ab +28 8 Bit unsigned stereo, etwa 14,2 kHz (genaue Rate offen) |
| Filme `Video/*.mpg` | MPEG-1 |
| Funkbild `canm` | 64x48 |

## Sonstiges (vermutet)

- `FCopLAPD.bin` und `febmp.bin`: `u32` Anzahl, dann vollständige BMP-Dateien hintereinander.
- Der Takt des Spiels: Die PC-Fassung wartet je Bild auf 8 Ticks zu 1/300 s.

## Offen

Aktorfelder und Skript-Opcodes der PC-Fassung, Tontabellen `Cshd`/`Csfx`, `LkUp` und die Kopffelder von `CCB `, Materialflags und Blendmodi der Modelle, Spielstand, Netzprotokoll, Menüdefinition.

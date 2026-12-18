# Dateiformate (Windows-Fassung)

Stand 18.12.2026. **Belegt** heißt an den Dateien der eigenen CD geprüft und in `tests/test_formats.cpp` oder `tests/test_mission_file.cpp` festgehalten. **Vermutet** heißt Vorwissen, das vor dem Gebrauch an den Dateien zu prüfen ist.

## Missionscontainer (`FCopLAPD/missions/*`)

Belegt an allen 16 Dateien. Der Leser ist `engine/data/mission_file.cpp`, er nimmt eine Datei nur an, wenn er jedes Byte zuordnen kann.

### Chunks und Blöcke

- IFF-artig: Tag (4 Byte, rückwärts geschrieben, `LRTC` = `CTRL`), dann `u32` Größe einschließlich der 8 Byte Kopf, little endian.
- Raster von 0x6000 Byte: Alle Dateien sind Vielfache davon, kein Chunk läuft über eine Blockgrenze.
- Den Rest eines Blocks füllt der Chunk `FILL`. Bleiben nur 4 Byte, steht dort das bloße Tag ohne Größe.
- Den Inhalt von `FILL` überspringt der Leser. Dort stehen Reste, nicht nur Nullen.
- `SHOC`, `SWVR`, `MSIC`: ab +8 zwei `u32` offenen Sinns (meist 0), bei +16 ein zweites Tag.

### Aufbau einer Datei

`CTRL` ist 24 Byte lang und steht am Anfang. Bei +12, +16 und +20 stehen die Größen von Musik, Strömen und Daten, zusammen die Dateigröße. In der Datei liegen die Teile in der Reihenfolge Daten, Ströme, Musik. Nur `GlblData` hat keine Teile, dort steht bei +16 `SYNC`.

| Teil | Inhalt |
|---|---|
| Daten | Ressourcen als `SHOC`-Folgen |
| Ströme | je Strom ein `SWVR` mit Namen, danach seine Ressourcen (`canm` und `snds`, nur `snds` bei Precinct Assault) |
| Musik | ein `SWVR` mit Namen, danach `MSIC`-Blöcke |

- `SWVR`: bei +16 `FILE`, ab +20 der Name, nullterminiert. Dahinter Reste.
- `SHOC` mit Untertyp `SHDR` (Kopf einer Ressource): +24 Typ, +28 Nummer, +32 Datengröße. Die Bytes +20 und ab +36 sind offen, größere Köpfe (bis 104 Byte) tragen weitere Felder.
- `SHOC` mit Untertyp `SDAT`: Nutzdaten ab +20. Die `SDAT` folgen ihrem Kopf, aneinandergehängt ergeben sie genau die Datengröße. Dazwischen kann `FILL` liegen.
- Ressourcen werden über (Typ, Nummer) angesprochen. Im Datenteil ist das Paar eindeutig, mit einer Ausnahme: `GlblData` hat zwei `Csfx` mit Nummer 1. In den Strömen wiederholt sich die Nummer je Strom.
- `MSIC`: +16 `MSIC`, +20 `u16` Blockzahl, +22 `u16` Blocknummer, +24 `u32` Frames (12256), ab +28 je Frame 2 Byte.

`fcdump.exe <Datei> [<Ordner>]` listet eine Datei auf und entpackt sie, Ziel immer unter `.local/`.

## Ressourcentypen

Typen und ihre Anzahl je Datei sind belegt, die Bedeutung ist vermutet, soweit nicht unten beschrieben.

| Typ | Inhalt |
|---|---|
| `Cbmp` | Textur |
| `Cobj` | 3D-Modell |
| `Ctil` | Geländestück |
| `Cptc` | Kartenraster |
| `Cact`, `Csac` | Aktoren und Spawner |
| `Cnet` | Wegenetz (gerichteter Graph) |
| `Cfun` | Auslöser |
| `RPNS` | Skripte (Bytecode, je Skript mit 0x00 beendet, Stapelmaschine) |
| `Cpyr` | Partikel (nur `GlblData`) |
| `Cfnt` | Schrift (nur `GlblData`) |
| `Cdcs` | Decals |
| `Cshd`, `Csfx` | Tontabellen |
| `Ctos` | Sprachclips |
| `Cwav` | Effekte |
| `snds` | Ton eines Stroms |
| `canm` | Funkbild eines Stroms |
| `Cctr` | unbekannt |

Ressourcen mit Chunks benutzen denselben Aufbau wie der Container: Tag rückwärts, Größe einschließlich Kopf.

## Ton, Bild und Textur

Belegt:

| Was | Format |
|---|---|
| Effekte `Cwav` | fertige RIFF-WAV, PCM mono, 16 Bit, 22050 Hz. Die Größe im RIFF-Kopf ist bei einigen um 2 zu klein |
| Stimme `snds` | `u32` Byteanzahl, dann genau so viele Byte |
| Funkbild `canm` | `u32` Bildzahl, 512 Byte, je Bild 3072 Byte |
| Textur `Cbmp` | Chunks `CCB ` (76), `LkUp` (1032), `PX16` (8 + 256x256x2), `PLUT` (532) |
| Menübilder `FCopLAPD/febmp.bin` | `u32` Anzahl (178), dann vollständige BMP-Dateien hintereinander |

Vermutet: `snds` ist 8 Bit unsigned mono mit 22050 Hz. `MSIC` ist 8 Bit unsigned stereo mit etwa 14,2 kHz (genaue Rate offen). `canm` sind 64x48 Pixel mit einer Palette aus 256 x `u16` in den 512 Byte, die Anordnung der 3072 Byte ist offen (zeilenweise gelesen ergibt sich kein sauberes Bild). `PX16` ist ARGB1555, das Alpha setzt das Spiel zur Laufzeit. Die Filme `Video/*.mpg` sind MPEG-1.

## Gelände

Belegt: `Cptc` ist ein Chunk `GRDB`, sein Inhalt ist 0x24 Byte Kopf, Breite x Höhe `u32` und 4 weitere Byte (Breite bei +0x08, Höhe bei +0x0C). `Ctil` beginnt mit `Sect`, dazu je nach Stück `SLFX` und `ScTA`. In `Sect` ist das Byte 0x367 null, und jede der 256 Zellen bei 0x3C4 zeigt in die Kachelliste (Länge: `u16` bei 0x5C4 >> 6).

Vermutet (alles Weitere): `Cptc` hat bei +0x04 eine Anzahl und bei +0x1C den Randbereich, das Raster beginnt bei +0x24. `Sect` sind 16x16 Zellen, `SLFX` animiert Vertexfarben (Wasser). Offsets im Inhalt von `Sect`:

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

## Modelle `Cobj`

Belegt: Das erste Chunk ist `4DGI`, `4DVL` und `4DNL` sind 16 Byte plus 8 je Eintrag, `3DQL` ist 16 Byte plus 12 je Eintrag, die Anzahl steht jeweils bei +12 im Chunk. Außer den unten genannten Chunks kommt `3DAL` vor (Sinn offen).

Vermutet:

- Unterchunks: `4DGI` Kopf, `3DTL` Texturen, `3DQL` Flächen, `3DRF`, `4DVL` Vertices, `4DNL` Normalen, `3DRL` Breiten, `3DHY`, `3DHS`, `3DMI` Skelett und Anbaupunkte, `3DBB` Grenzen, `AnmD` Animationsspuren, `3DTA` UV-Animation.
- `4DVL`, `4DNL`: `u32` Frame, `u32` Anzahl, je `i16 x, y, z, pad`. In die Welt: `(-x, y, z) / 512`.
- `3DQL`: `u32`, `u32` Anzahl, je 12 Byte: 2 Flagbytes, `u16` Offset in `3DTL`, 4 Vertex- und 4 Normalenindizes (`u8`). Eckenzahl in Bits 0-2 des zweiten Flagbytes.
- `3DTL`: `u32`, dann Einträge; texturiert 16 Byte (Art und Farbe 4 Byte, vier uv-Paare, `u32` Texturseite).

## Offen

Aktorfelder und Skript-Opcodes der PC-Fassung, die offenen Felder im `SHDR`, Pixelanordnung von `canm`, Tontabellen `Cshd`/`Csfx`, `LkUp` und die Kopffelder von `CCB `, Materialflags und Blendmodi der Modelle, Spielstand, Netzprotokoll, Menüdefinition.

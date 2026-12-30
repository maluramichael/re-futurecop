# Missionscontainer, Ressourcentypen, Ton und Funkspruch

Teil von [formate.md](../formate.md).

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
- `SHOC` mit Untertyp `SHDR` (Kopf einer Ressource): +24 Typ, +28 Nummer, +32 Datengröße. Größere Köpfe (bis 104 Byte) tragen die Skripte eines Aktors (siehe [missionslogik.md](missionslogik.md)), die übrigen Bytes sind offen.
- `SHOC` mit Untertyp `SDAT`: Nutzdaten ab +20. Die `SDAT` folgen ihrem Kopf, aneinandergehängt ergeben sie genau die Datengröße. Dazwischen kann `FILL` liegen.
- Ressourcen werden über (Typ, Nummer) angesprochen. Im Datenteil ist das Paar eindeutig, mit einer Ausnahme: `GlblData` hat zwei `Csfx` mit Nummer 1. In den Strömen wiederholt sich die Nummer je Strom.
- `MSIC`: +16 `MSIC`, +20 `u16` Blockzahl, +22 `u16` Blocknummer, +24 `u32` Frames (12256), ab +28 je Frame 2 Byte.

`fcdump.exe <Datei> [<Ordner>]` listet eine Datei auf und entpackt sie, Ziel immer unter `.local/`.

## Ressourcentypen

Typen und ihre Anzahl je Datei sind belegt, die Bedeutung ist vermutet, soweit nicht in den Teilen der Formate beschrieben.

| Typ | Inhalt |
|---|---|
| `Cbmp` | Textur |
| `Cobj` | 3D-Modell |
| `Ctil` | Geländestück |
| `Cptc` | Kartenraster |
| `Cact`, `Csac` | Aktoren und Spawner |
| `Cnet` | Wegenetz (gerichteter Graph) |
| `Cfun` | zeitgesteuerte Skripte |
| `RPNS` | Skripte (Bytecode, je Skript mit 0x00 beendet, Stapelmaschine) |
| `Cpyr` | Partikel (nur `GlblData`) |
| `Cfnt` | Schrift (nur `GlblData`) |
| `Cdcs` | Decals |
| `Cshd` | Tontabelle: welcher `Cwav` zu welchem Toncode gehört |
| `Csfx` | Effektdefinitionen (nur `GlblData`) |
| `Ctos` | Tabelle der Funksprüche |
| `Cwav` | Geräusche |
| `snds` | Ton eines Stroms |
| `canm` | Funkbild eines Stroms |
| `Cctr` | unbekannt |

Ressourcen mit Chunks benutzen denselben Aufbau wie der Container: Tag rückwärts, Größe einschließlich Kopf.

## Ton, Bild und Textur

Belegt:

| Was | Format |
|---|---|
| Effekte `Cwav` | fertige RIFF-WAV, PCM mono, 16 Bit, 22050 Hz. Die Größe im RIFF-Kopf ist bei einigen um 2 zu klein |
| Stimme `snds` | `u32` Byteanzahl, dann genau so viele Byte: PCM 8 Bit unsigned mono, 22050 Hz (Format und Rate am Programm abgelesen) |
| Musik `MSIC` | PCM 8 Bit unsigned stereo, 14260 Hz (Format und Rate am Programm abgelesen, `FCopLAPD.exe` `0x4324a0`). Je Datei ein Strom aus ganzen Blöcken zu 12256 Frames (0,86 s), Leser `engine/data/music.cpp` |
| Funkbild `canm` | `u32` Bildzahl, 256 Farben zu je 15 Bit (Rot oben), je Bild 3072 Byte für 64 x 48 Punkte |
| Textur `Cbmp` | Chunks `CCB ` (76), `LkUp` (1032), `PX16` (8 + 256x256x2), `PLUT` (532) |
| Menübilder `FCopLAPD/febmp.bin` | `u32` Anzahl (178), dann vollständige BMP-Dateien hintereinander |

Vermutet: `PX16` ist ARGB1555, das Alpha setzt das Spiel zur Laufzeit. Die Filme `Video/*.mpg` sind MPEG-1.

## Funkspruch: `snds` und `canm`

Ein Strom ist ein Funkspruch: eine Stimme, bei manchen dazu ein Bild. Leser `engine/data/speech.cpp`, Abspielen `engine/sim/radio.cpp`.

Belegt an allen 16 Dateien (`tests/test_radio.cpp`): 1098 `snds` und 83 `canm` gehen ohne Rest auf, die 35 verschiedenen Bildfolgen sind im Bild sauber.

- **Bildanordnung:** Das Bild liegt so in der Datei, wie es in die Textur geht: 12 Zeilen zu 256 Byte, jede trägt die Bildzeilen y, y+12, y+24 und y+36 nebeneinander. Die Bildzeile y steht also an Zeile `4 * (y % 12) + y / 12` zu je 64 Byte. Am Programm bestätigt.
- **`Ctos`:** Chunk `tTOS`, `u32` 1, `u32` Anzahl, je Strom 12 Byte, die ersten 4 sein Versatz im Teil der Ströme. Die Reihenfolge ist die der Datei. Skripte nennen einen Funkspruch mit dieser Nummer.

Am Programm abgelesen:

- Ein Bild steht 1/10 s. Nach dem letzten verschwindet das Fenster, auch wenn die Stimme noch läuft. Ohne `canm` gibt es kein Fenster.
- Das Fenster ist das Bild in doppelter Größe (128 x 96) ab (508, 380) im Bild von 640 x 480. Im Original nicht im Bild verglichen: ohne Tonausgabe lädt es den Strom nicht.
- Sprüche warten in einer Schlange zu höchstens acht.

Am laufenden Original gesehen: Beim Start von Mission 1 verlangt es Strom 3 (`1_01_04`). Die Engine spielt ihn zum Einsatzbeginn. Die übrigen Sprüche stoßen Skripte an (FUT-5320).

Nicht gefunden: eine Warnung bei wenig Panzerung. Keine der Stimmen der 16 Dateien und kein Geräusch sagt etwas dazu (mit lokaler Spracherkennung durchgesehen, nicht im Test), die Engine spielt dort deshalb keinen Spruch.

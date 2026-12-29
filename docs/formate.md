# Dateiformate (Windows-Fassung)

Stand 19.12.2026. **Belegt** heißt an den Dateien der eigenen CD geprüft und in `tests/test_formats.cpp`, `tests/test_mission_file.cpp`, `tests/test_terrain.cpp`, `tests/test_model.cpp`, `tests/test_radio.cpp` oder `tests/test_script.cpp` festgehalten. **Vermutet** heißt Vorwissen, das vor dem Gebrauch an den Dateien zu prüfen ist.

## Teile

| Datei | Inhalt |
|---|---|
| [missionsdateien.md](formate/missionsdateien.md) | Missionscontainer, Ressourcentypen, Ton, Bild und Textur, Funkspruch (`snds`, `canm`) |
| [gelaende-und-modelle.md](formate/gelaende-und-modelle.md) | Gelände, Bewegung, Modelle `Cobj`, Licht |
| [aktoren.md](formate/aktoren.md) | `Cact` und `Csac`: Trefferpunkte, Waffen, Zeichnen, lebende Felder, Stationen, Radar, Schrift, Gegner |
| [effekte.md](formate/effekte.md) | `Cpyr`, `Cshd`, `Csfx`, Waffen, Schadenstabellen, Wracks |
| [missionslogik.md](formate/missionslogik.md) | `RPNS`, `SHDR`, `Cfun`, `Ctos`: Stapelmaschine, Nachrichten, Ende des Einsatzes, Aufzüge |

## Offen

Die meisten übrigen Felder der Aktorklassen, die offenen Felder im `SHDR`, die mit "offen" markierten Bytes in `Cpyr` und `Cshd`, `LkUp` und die Kopffelder von `CCB `, Spielstand, Netzprotokoll, Menüdefinition.

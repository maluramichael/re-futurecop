# re-futurecop

Eigene C++-Engine für Future Cop: L.A.P.D. (PC, 1998). Sie liest die Spieldaten der eigenen Kopie: keine Spieldateien und keine Images im Repo (Ausnahme: ab und zu Screenshots der eigenen Engine in `docs/images`, `tools/shots.ps1`), die Engine übernimmt keinen Code aus der Original-EXE.

Lokales (Rechner, Pfade, Board) steht in `CLAUDE.local.md` und `.local/machine.json`, beides nicht eingecheckt.

## Regeln

- Basisbranch `master`, gerade History, nur eigene Dateien per Pfad committen.
- Alles Eingecheckte ist öffentlich: keine Zugangsdaten, Rechnernamen, lokalen Pfade oder internen Adressen.
- Keine Namen fremder Personen oder Projekte im Repo. Deshalb wird auch kein fremder Code übernommen, fremdes Wissen wird an den Spieldaten nachgeprüft.
- Keine rekonstruierten Original-Funktionen ins Repo, auch nicht als Nachschlagewerk.
- Keine Spieltexte abschreiben, die Engine liest sie zur Laufzeit.
- Belegt (an echten Dateien geprüft, steht im Test) und vermutet immer trennen.
- `docs/` deutsch mit echten Umlauten, ohne Em-Dashes; README, NOTICE und Oberfläche englisch.
- Lange Such-, Build- und Parallelläufe nur mit harter Speichergrenze (`tools/guard.py`, `guard.limit()`) und Zeitgrenze.
- Hooks je Klon einschalten: `git config core.hooksPath "<hauptbaum>/.githooks"`.

## Bauen und prüfen

- `pwsh -File tools/build.ps1` (Build, XP-Prüfung, Tests), `pwsh -File tools/check.ps1 -Full` (Format, Lint, ASan, Lecks mit Spieldaten).
- Mac: `sh tools/build-mac.sh -t` (nativer Build und Tests, `docs/macos.md`). Er ersetzt die Windows-Prüfung nicht.
- Aufbau und Schalter: `docs/architecture.md`. Spieldaten: `.local/game` im Hauptarbeitsbaum.

## Original: the Ghidra repository

The analysis of the original lives in its own private repository `re-futurecop-ghidra`, cloned next to the main tree of this one (clone address: local notes, never in this repository).

- Before guessing how the original behaves, look it up there: `uv run tools/ghidra.py find <0xaddress|name>`.
- Write what you find out back at once (`tools/ghidra.py name` / `comment`, structs in `types/`, mark guesses with `assumption:`), then add a summary to `docs/` here.
- Never in this repository: Ghidra projects or archives (`*.gpr`, `*.rep`, `*.gar`), decompiled code, original game files.

## Doku

`docs/README.md` ist der Index.

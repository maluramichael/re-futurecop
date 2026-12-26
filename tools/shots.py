"""Takes the gallery pictures of the README and writes the gallery.

    uv run --no-project --with pillow python -I tools/shots.py [--only a,b] [--copy <folder>]   needs game data and build
    uv run --no-project python -I tools/shots.py --check        gallery fits docs/images/shots.txt, all pictures there
    uv run --no-project python -I tools/shots.py --readme       writes only the gallery, takes no pictures

Template: re-playbook/templates/tools/shots.py (handbook 21). docs/images/shots.txt, one line each:
    name | caption (English) | <mission file> <frame>              a picture of the autopilot run through that mission
    name | caption (English) | <switches> :: <command>; <command>  a scene, the picture is taken at its end
The runs are the routes in tests/playthrough, one picture every 75 steps: a changed route needs new frame numbers.
The engine runs unseen and silent and is deterministic, so the same line gives the same picture.
The gallery stands between <!-- gallery:start --> and <!-- gallery:end --> in the README, two columns.
"""
import argparse
import html
import os
import re
import subprocess
import sys
import time
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent

# Project
EXE = {"win32": ".local/bin/futurecop.exe", "darwin": ".local/bin-mac/futurecop"}  # below the repo, by sys.platform
BACKGROUND_ENV = "FUTURECOP_BACKGROUND"  # background mode (handbook 18)
EVERY = 75  # steps between two pictures of an autopilot run
ROUTES = {"M2C": "01_griffith_park", "M3A": "02_zuma_beach", "M3B": "03_la_brea_tar_pits", "OV": "04_venice_beach",
          "M1A1": "05_hells_gate_prison", "Un": "06_studio_city", "LAX1": "07_lax_spaceport_1",
          "LAX2": "07_lax_spaceport_2"}
WEAPONS = {"M3B": "0 3 0", "OV": "0 2 2", "M1A1": "2 0 0"}  # the weapons the route wins with
FRAME = re.compile(r"(\w+) (\d+)")  # "<mission file> <frame>"
LIMIT_S = 900  # per run of the engine
WIDTH = 1024  # of the JPEG files
IMAGES = REPO / "docs/images"
README = REPO / "README.md"
BLOCK = re.compile(r"<!-- gallery:start -->.*?<!-- gallery:end -->", re.S)


def read_list(text: str) -> list[tuple[str, str, str]]:
    shots = []
    for line in text.splitlines():
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        name, caption, take = (part.strip() for part in (line + "||").split("|")[:3])
        if not re.fullmatch(r"[a-z0-9-]+", name):
            raise SystemExit(f"shots.txt: name '{name}' may only have a-z, 0-9 and -")
        frame = FRAME.fullmatch(take)
        if frame and frame[1] not in ROUTES:
            raise SystemExit(f"shots.txt: {name}: no route for '{frame[1]}' in ROUTES")
        if not frame and "::" not in take:
            raise SystemExit(f"shots.txt: {name}: neither '<mission file> <frame>' nor '<switches> :: <commands>'")
        shots.append((name, caption, take))
    return shots


def gallery(shots) -> str:
    """HTML: a Markdown table always has a header row, GitHub shows it as an empty line above the pictures."""
    rows = ["<table>"]
    for i in range(0, len(shots), 2):
        rows.append("<tr>")
        for name, caption, _ in shots[i:i + 2]:
            text = html.escape(caption, quote=True)
            rows.append(f'<td width="50%"><img src="docs/images/{name}.jpg" alt="{text}"><br>{text}</td>')
        rows.append("</tr>")
    return "\n".join([*rows, "</table>"])


def with_gallery(text: str, shots) -> str:
    block = f"<!-- gallery:start -->\n{gallery(shots)}\n<!-- gallery:end -->"
    if BLOCK.search(text):
        return BLOCK.sub(lambda _: block, text)
    return f"{text.rstrip()}\n\n## Screenshots\n\n{block}\n"


def write_readme(shots) -> None:
    README.write_bytes(with_gallery(README.read_text(encoding="utf-8"), shots).encode())


def check(shots) -> int:
    bad = [f"missing: docs/images/{name}.jpg" for name, _, _ in shots if not (IMAGES / f"{name}.jpg").is_file()]
    text = README.read_text(encoding="utf-8")
    if with_gallery(text, shots) != text:
        bad.append("the gallery in README.md does not fit docs/images/shots.txt: tools/shots.py --readme")
    print("\n".join(bad) if bad else f"gallery fits ({len(shots)} pictures)")
    return 1 if bad else 0


def game_folder() -> Path:
    # In a worktree the game data lie in the main work tree.
    git = subprocess.run(["git", "-C", str(REPO), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                         capture_output=True, text=True, check=True)
    return Path(git.stdout.strip()).parent / ".local/game"


def take(shots, copy: Path | None) -> list[str]:
    from PIL import Image
    if sys.platform not in EXE:
        raise SystemExit(f"no engine for {sys.platform} in EXE")
    exe, data = REPO / EXE[sys.platform], Path(os.environ.get("GAME_DIR") or game_folder())
    for path in (exe, data):
        if not path.exists():
            raise SystemExit(f"not there: {path}")
    stamp, failed = time.strftime("%Y%m%d-%H%M%S"), []
    # The pictures taken stay as evidence, nobody deletes them.
    keep = Path.home() / ".claude/screenshots" / "re-futurecop" / "gallery" / stamp
    keep.mkdir(parents=True, exist_ok=True)
    work = REPO / ".local/shots" / stamp
    work.mkdir(parents=True)

    def run(name: str, switches: list[str], lines: list[str]) -> None:
        script = work / f"{name}.route"
        script.write_text("\n".join(lines) + "\n", encoding="utf-8")
        try:
            code = subprocess.run([str(exe), "-data", str(data), "-res", "1280x720", *switches, "-script", str(script)],
                                  env={**os.environ, BACKGROUND_ENV: "1"}, timeout=LIMIT_S,
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode
        except subprocess.TimeoutExpired:
            code = f"stopped after {LIMIT_S} s"
        if code:
            print(f"{name}: the engine ended with {code}")

    for level in dict.fromkeys(f[1] for _, _, t in shots if (f := FRAME.fullmatch(t))):
        film = work / level
        film.mkdir()
        weapons = ["-weapons", *WEAPONS[level].split()] if level in WEAPONS else []
        route = (REPO / f"tests/playthrough/{ROUTES[level]}.route").read_text(encoding="utf-8").splitlines()
        run(f"autopilot-{level}", ["-level", level, "-play", *weapons], [f"film {EVERY} {film}", *route])
    for name, _, what in shots:
        if frame := FRAME.fullmatch(what):
            raw = work / frame[1] / f"{int(frame[2]):06}.bmp"
        else:
            switches, steps = what.split("::", 1)
            raw = work / f"{name}.bmp"
            run(name, switches.split(), [*(s.strip() for s in steps.split(";")), f"shot {raw}"])
        if not raw.is_file():
            print(f"{name}: no picture")
            failed.append(name)
            continue
        with Image.open(raw) as source:
            size = (WIDTH, round(source.height * WIDTH / source.width))
            small = source.convert("RGB").resize(size, Image.LANCZOS)
        small.save(IMAGES / f"{name}.jpg", quality=88)
        small.save(keep / f"{name}.jpg", quality=88)
        if copy:
            copy.mkdir(parents=True, exist_ok=True)
            small.save(copy / f"{stamp}-{name}.jpg", quality=88)
        print(f"{name}: docs/images/{name}.jpg")
    return failed


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--readme", action="store_true")
    parser.add_argument("--only", default="")
    parser.add_argument("--copy", type=Path)
    options = parser.parse_args()
    shots = read_list((IMAGES / "shots.txt").read_text(encoding="utf-8"))
    if options.check:
        return check(shots)
    failed = []
    if not options.readme:
        only = [n for n in options.only.split(",") if n]
        unknown = set(only) - {name for name, _, _ in shots}
        if unknown:
            raise SystemExit(f"not in shots.txt: {', '.join(sorted(unknown))}")
        failed = take([s for s in shots if not only or s[0] in only], options.copy)
    write_readme(shots)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

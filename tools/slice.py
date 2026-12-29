"""The whole slice in one run, as a player goes it: builds the setup from this tree, installs it into an empty folder,
presses Play in the installed launcher, clicks Start in the main menu and lets the autopilot win mission 1. Then
uninstalls. Unseen, without sound, under the memory limit of tools/guard.py. Needs Windows and the game data.

    uv run --no-project python -I tools/slice.py [--no-build] [--data <game folder>]

The log ends up in .local/slice/slice.log. Nothing outside .local/slice is touched except the registry key
HKCU\\Software\\re-futurecop-test, which the uninstall removes.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build
import machine
from machine import REPO, git, run

LIMIT_MINUTES = 15
ROOT = REPO / ".local/slice"
NOISE = re.compile(r"(sound|spawned actor) ")  # thousands of lines; game.log has all


def say(text: str) -> None:
    print(text, flush=True)
    with open(ROOT / "slice.log", "a", encoding="utf-8") as log:
        log.write(text + "\n")


def invoke_setup(*switches: str) -> None:
    # The log of the setup stays in the folder of the run.
    done = subprocess.run([REPO / ".local/bin/re-futurecop-setup.exe", "/S", "/testroot", ROOT, *switches],
                          env=dict(os.environ, TMP=str(ROOT)))
    say(f"setup {' '.join(map(str, switches))}: exit {done.returncode}")
    if done.returncode:
        sys.exit(f"setup failed, see {ROOT / 're-futurecop-setup.log'}")


def player_route(mission: str) -> str:
    """What a player does: Start in the main menu (docs/menue.md), then the route of the autopilot test."""
    return "\n".join(["click 430 300", "mission", *mission.splitlines(), "wait 2000", "quit"]) + "\n"


def with_launcher_args(ini: str, args: str) -> str:
    lines = [line for line in ini.splitlines() if not line.startswith("launcher_args=")]
    return "\n".join([*lines, f"launcher_args={args}"]) + "\n"


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--no-build", action="store_true")
    p.add_argument("--data", type=Path, metavar="FOLDER")
    o = p.parse_args(argv)
    if not machine.WINDOWS:
        sys.exit("the setup is for Windows: the slice runs there")
    data = (o.data or build.game_data()).resolve()
    if not data.is_dir():
        sys.exit(f"no game data: {data}")
    os.environ["FUTURECOP_BACKGROUND"] = "1"
    if not o.no_build:
        run(sys.executable, "-I", REPO / "tools/build_setup.py", failure="tools/build_setup.py failed")

    if ROOT.exists():
        shutil.rmtree(ROOT)
    ROOT.mkdir(parents=True)
    app = ROOT / "app"
    changes = git("status", "--porcelain", "--untracked-files=no")
    say(f"commit {git('rev-parse', '--short', 'HEAD')}{' with local changes' if changes else ''}")
    say(f"setup sha256 {hashlib.sha256((REPO / '.local/bin/re-futurecop-setup.exe').read_bytes()).hexdigest()}")
    invoke_setup("/game", str(data))

    route = ROOT / "run.route"
    route.write_text(player_route((REPO / "tests/playthrough/01_griffith_park.route").read_text(encoding="utf-8-sig")),
                     encoding="utf-8")
    ini = app / "futurecop.ini"
    ini.write_text(with_launcher_args(ini.read_text(encoding="utf-16"), f'-skipintro -script "{route}"'),
                   encoding="utf-16")

    begin = time.monotonic()
    game = ROOT / "game.log"
    with open(game, "wb") as log:
        launcher = subprocess.Popen([sys.executable, "-I", REPO / "tools/guard.py", app / "re-futurecop-launcher.exe",
                                     "-ini", ini, "-play"], cwd=app, stderr=log)
        try:
            code = launcher.wait(LIMIT_MINUTES * 60)
        except subprocess.TimeoutExpired:
            subprocess.run(["taskkill", "/T", "/F", "/PID", str(launcher.pid)], capture_output=True)
            code = None
    lines = game.read_text(encoding="utf-8", errors="replace").splitlines()
    if code is None:
        say("\n".join(lines))
        sys.exit(f"no end after {LIMIT_MINUTES} minutes")
    say("\n".join(line for line in lines if not NOISE.match(line)))
    say(f"launcher -play: exit {code} after {time.monotonic() - begin:.0f} s")
    if code:
        sys.exit(f"the run failed, log: {ROOT / 'slice.log'}")
    if not any("mission won" in line for line in lines):
        sys.exit(f"the game ended without the victory, log: {ROOT / 'slice.log'}")

    invoke_setup("/uninstall")
    if (app / "futurecop.exe").exists():
        sys.exit("the uninstall left the game behind")
    say("slice: ok")


if __name__ == "__main__":
    main()

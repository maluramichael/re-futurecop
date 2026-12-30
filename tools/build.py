"""Builds futurecop.exe, the launcher, the setup, fcdump.exe and futurecop_test.exe (Release, Win32, toolset v141_xp)
into .local/bin, checks what a player gets for Windows XP and runs the tests in background mode and in several
processes (tools/test.py). Windows only; macOS and Linux: tools/build-mac.sh (docs/macos.md).

    uv run --no-project python -I tools/build.py [--no-test] [--version x.y.z] [--data <game folder>]
                                                 [--filter <part of a test name>] [--changed]

--changed runs only the cases the changes against origin/master can break (tools/testmap.py), and builds nothing when
they can break none.
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_names
import machine
import testmap
from machine import REPO, run

BUILT = ("app/Release/futurecop.exe", "launcher/Release/re-futurecop-launcher.exe", "app/Release/fcdump.exe",
         "setup/Release/re-futurecop-setup.exe", "tests/Release/futurecop_test.exe")
SHIPPED = ("futurecop.exe", "re-futurecop-launcher.exe", "re-futurecop-setup.exe")  # what a player gets


def game_data() -> Path:
    """.local/game of this work tree, else of the main one: work trees have no game data of their own."""
    data = REPO / ".local/game"
    return data if data.exists() else machine.main_worktree() / ".local/game"


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--no-test", action="store_true")
    p.add_argument("--version", help="for launcher and setup; without it the last one stays")
    p.add_argument("--data", type=Path, metavar="FOLDER")
    p.add_argument("--filter", default="", metavar="NAME")
    p.add_argument("--changed", action="store_true")
    o = p.parse_args(argv)
    if not machine.WINDOWS:
        sys.exit("this build is for Windows, elsewhere: sh tools/build-mac.sh -t (docs/macos.md)")
    check_names.main()  # the same type name in two headers stops here (handbook 17)
    # Throttled: the machine is used on the side. Child processes inherit the priority.
    import ctypes
    kernel = ctypes.windll.kernel32
    kernel.GetCurrentProcess.restype = ctypes.c_void_p
    kernel.SetPriorityClass(ctypes.c_void_p(kernel.GetCurrentProcess()), subprocess.BELOW_NORMAL_PRIORITY_CLASS)
    if o.changed and not o.no_test and not testmap.select(testmap.changed_files(), list(testmap.cases())):
        print("nothing changed that a test case covers: no build, no test")
        return

    build, bin_ = REPO / ".local/build-xp", REPO / ".local/bin"
    configure = [f"-DFUTURECOP_VERSION={o.version}"] if o.version else []
    if configure or not (build / "CMakeCache.txt").is_file():
        run("cmake", "-S", REPO, "-B", build, "-G", "Visual Studio 17 2022", "-A", "Win32", "-T", "v141_xp", *configure,
            failure="CMake configuration failed")
    with machine.build_slot():
        run("cmake", "--build", build, "--config", "Release", "--", "/m:4", "/nologo", "/v:minimal",
            "/p:XPDeprecationWarning=false", failure="build failed")

    bin_.mkdir(parents=True, exist_ok=True)
    for exe in BUILT:
        try:
            shutil.copy2(build / exe, bin_)
        except PermissionError:
            sys.exit(f"{Path(exe).name} is running and locked: close it, then build again")
    run(sys.executable, "-I", REPO / "tools/xp_check.py", *(bin_ / exe for exe in SHIPPED), failure="XP check failed")
    print(f"built: {bin_ / 'futurecop.exe'}, {bin_ / 'futurecop_test.exe'}")

    if not o.no_test:
        os.environ["FUTURECOP_BACKGROUND"] = "1"
        run(sys.executable, "-I", REPO / "tools/test.py", bin_ / "futurecop_test.exe",
            o.data.resolve() if o.data else game_data(), *([o.filter] if o.filter else []),
            *(["--changed"] if o.changed else []), failure="futurecop_test failed")


if __name__ == "__main__":
    main()

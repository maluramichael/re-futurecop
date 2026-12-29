"""Runs the original game unseen and unheard and records what it draws and does (docs/oracle.md).

    uv run --no-project python -I tools/oracle/run.py tools/oracle/scenarios/menu.txt
    uv run --no-project python -I tools/oracle/run.py --seconds 120 "wait 8000;shot menu"

The game folder (the one with FCopLAPD/) is not changed. The work folder gets a copy of FCopLAPD, the stand-in
ddraw.dll (ddraw.cpp, built here with Visual Studio 2022) and one folder per run with pictures and logs. The game runs
on its own desktop, so none of its windows can show or take the focus.
"""

import argparse
import ctypes
import hashlib
import os
import shutil
import subprocess
import sys
import time
from ctypes import wintypes
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
sys.path.insert(0, str(HERE.parent))
import guard  # noqa: E402

# The only build the addresses in ddraw.cpp are valid for (FCopLAPD.exe of the CD of 1998-10-29).
EXE_SHA256 = "2dcdd1e78b99947d125712e1a159548e6f5f3929020c29af9e156314ed1c7e5e"
NO_MISSION = 4  # "lock" came before the mission was loaded
BELOW_NORMAL = 0x4000  # not the idle priority of guard.limit(): on its one core the game would starve beside a build


class Startup(ctypes.Structure):
    _fields_ = [("cb", wintypes.DWORD), ("reserved", wintypes.LPWSTR), ("desktop", wintypes.LPWSTR),
                ("title", wintypes.LPWSTR), ("rest", wintypes.DWORD * 8), ("show", wintypes.WORD),
                ("reserved2", wintypes.WORD), ("reserved3", ctypes.c_void_p), ("handles", wintypes.HANDLE * 3)]


class Process(ctypes.Structure):
    _fields_ = [("process", wintypes.HANDLE), ("thread", wintypes.HANDLE), ("pid", wintypes.DWORD),
                ("tid", wintypes.DWORD)]


def run_hidden(exe, folder, seconds):
    user = ctypes.WinDLL("user32", use_last_error=True)
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    user.CreateDesktopW.restype = wintypes.HANDLE
    kernel.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    kernel.TerminateProcess.argtypes = [wintypes.HANDLE, wintypes.UINT]
    name = f"fcop-oracle-{os.getpid()}"
    desktop = user.CreateDesktopW(name, None, None, 0, 0x10000000, None)
    if not desktop:
        raise ctypes.WinError(ctypes.get_last_error())
    startup, process = Startup(cb=ctypes.sizeof(Startup), desktop=name), Process()
    command = ctypes.create_unicode_buffer(f'"{exe}"')
    if not kernel.CreateProcessW(str(exe), command, None, None, False, BELOW_NORMAL, None, str(folder),
                                 ctypes.byref(startup), ctypes.byref(process)):
        raise ctypes.WinError(ctypes.get_last_error())
    if kernel.WaitForSingleObject(process.process, int(seconds * 1000)) != 0:
        kernel.TerminateProcess(process.process, 1)  # only the process started here
        print("time limit reached")
        kernel.WaitForSingleObject(process.process, 5000)
    code = wintypes.DWORD()
    kernel.GetExitCodeProcess(wintypes.HANDLE(process.process), ctypes.byref(code))
    user.CloseDesktop(wintypes.HANDLE(desktop))
    return code.value


def wait_for_other_games(seconds=180):
    """Two runs at once hang while loading."""
    end = time.monotonic() + seconds
    while b"FCopLAPD.exe" in subprocess.check_output(["tasklist", "/FI", "IMAGENAME eq FCopLAPD.exe", "/NH"]):
        if time.monotonic() > end:
            sys.exit("another FCopLAPD.exe is still running")
        time.sleep(2)


def build(dll, work):
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([vswhere, "-latest", "-products", "*", "-property", "installationPath"],
                                 text=True).strip()
    vcvars = Path(vs) / "VC/Auxiliary/Build/vcvarsall.bat"
    line = (f'"{vcvars}" x86 >nul && cl /nologo /LD /O2 /MT /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS '
            f'"{HERE / "ddraw.cpp"}" /Fe"{dll}" /Fo"{work}\\\\" /link /DEF:"{HERE / "ddraw.def"}" '
            f"user32.lib gdi32.lib advapi32.lib")
    subprocess.run(f'cmd /s /c "{line}"', check=True, timeout=120)


def game_folder():
    """.local/game, in a linked worktree that of the main work tree."""
    local = REPO / ".local/game"
    if local.exists():
        return local
    common = subprocess.check_output(["git", "-C", str(REPO), "rev-parse", "--path-format=absolute",
                                      "--git-common-dir"], text=True).strip()
    return Path(common).parent / ".local/game"


def main():
    parser = argparse.ArgumentParser(description="One unattended run of the original, see docs/oracle.md.")
    parser.add_argument("steps", help='scenario file or "step;step;..."')
    parser.add_argument("--game", type=Path, help="folder with FCopLAPD/ (default .local/game)")
    parser.add_argument("--work", type=Path, default=REPO / ".local/oracle", help="default .local/oracle")
    parser.add_argument("--seconds", type=float, default=280, help="time limit, then the game is ended")
    args = parser.parse_args()

    steps, name = args.steps, "run"
    if Path(steps).is_file():
        name = Path(steps).stem
        lines = (line.split("#")[0].strip() for line in Path(steps).read_text().splitlines())
        steps = ";".join(line for line in lines if line)

    game, work = (args.game or game_folder()).resolve(), args.work.resolve()
    source = game / "FCopLAPD"
    exe = source / "FCopLAPD.exe"
    if not exe.is_file():
        sys.exit(f"{exe} not found")
    if hashlib.sha256(exe.read_bytes()).hexdigest() != EXE_SHA256:
        sys.exit("this is another build of FCopLAPD.exe, the addresses in ddraw.cpp do not fit it")

    guard.limit(2, 8)
    copy = work / "FCopLAPD"
    if not copy.exists():
        shutil.copytree(source, copy)
    dll = copy / "ddraw.dll"
    if not dll.exists() or dll.stat().st_mtime < (HERE / "ddraw.cpp").stat().st_mtime:
        build(dll, work)

    for attempt in range(1, 6):
        out = work / "runs" / f"{name}-{time.strftime('%m%d-%H%M%S')}"
        out.mkdir(parents=True)
        os.environ["ORACLE_OUT"] = str(out)
        os.environ["ORACLE_STEPS"] = steps
        wait_for_other_games()
        code = run_hidden(copy / "FCopLAPD.exe", copy, args.seconds)
        if code != NO_MISSION or attempt == 5:
            break
        print("no mission loaded, again")
        time.sleep(attempt * 7)

    log = out / "oracle.log"
    if log.exists():
        noise = ("open ", "registry ", "key ", "CreateSurface ")
        print("\n".join(l for l in log.read_text(errors="replace").splitlines() if not l.startswith(noise)))
    else:
        print("no log: the stand-in was not loaded")
    print(f"pictures and logs: {out} (exit {code})")
    sys.exit(code)


if __name__ == "__main__":
    main()

"""Runs the cases of futurecop_test in several processes, one case per process, and merges what they say.

uv run --no-project python -I tools/test.py <test exe> <game folder> [part of a case name] [--changed] [--jobs N]
                                           [--missions N]

--changed runs only the cases the changes against origin/master can break (tools/testmap.py).

Every worker has its own copy of the programs in <exe folder>/test-workers/<n>: the cases write their files next to
the exe. Long cases also share machine.mission_slot() with every other test run on the machine. A full run (no filter, no --changed) writes <exe folder>/test-results.json, as the exe does on its own.
"""

from __future__ import annotations

import argparse
import contextlib
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import guard  # noqa: E402
import machine  # noqa: E402
import testmap  # noqa: E402

LEAKS = re.compile(r"^leaks: (\d+) bytes in (\d+) measurements")
PROGRESS = re.compile(r"^\s+Fortschritt (.+): (\d+) von (\d+)")
# A case that plays for this long counts as a mission run, of which only a few go at once (--missions).
LONG_S = 30


def read_times(path: Path) -> dict[str, float]:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}


def longest_first(names: list[str], times: dict[str, float]) -> list[str]:
    """A long case started last would run alone at the end. Unknown ones first: they may be long."""
    return sorted(names, key=lambda n: -times.get(n, float("inf")))


def is_long(name: str, times: dict[str, float]) -> bool:
    return "autopilot" in name or times.get(name, 0) >= LONG_S


def next_case(pending: list[str], long: set[str], running: int, missions: int) -> str | None:
    """The first pending case that may start now, None while only long ones are left and enough of them run."""
    return next((n for n in pending if n not in long or running < missions), None)


def read_case(name: str, code: int, output: str) -> dict:
    lines = output.splitlines()
    case = {"name": name, "skipped": any(s.startswith(f"== {name} (") for s in lines), "progress": {},
            "leaks": None, "lines": []}
    for line in lines:
        if line == "Slowest cases:":  # two cases of one name: the exe lists them itself
            break
        leak = LEAKS.match(line)
        if leak:
            case["leaks"] = (int(leak[1]), int(leak[2]))
            continue
        progress = PROGRESS.match(line)
        if progress:
            case["progress"][progress[1]] = [int(progress[2]), int(progress[3])]
        # Sum, slowest list and verdict of the one-case process: the runner prints its own.
        if not line.startswith(("BESTANDEN (", "FEHLGESCHLAGEN (")):
            case["lines"].append(line)
    case["failures"] = sum(s.startswith("FAIL ") for s in lines)
    if code != 0 and not case["failures"]:
        case["failures"] = 1
        case["lines"].append(f"FAIL {name}: exit code {code}")
    return case


def merge(names: list[str], done: dict[str, dict]) -> dict:
    """test-results.json as tools/progress.py --record reads it, the cases in the order of the exe."""
    cases = [done[n] for n in names]
    progress = {}
    for case in cases:
        progress.update(case["progress"])
    return {"failures": sum(c["failures"] for c in cases),
            "cases": {c["name"]: not c["failures"] for c in cases if not c["skipped"]},
            "skipped": [c["name"] for c in cases if c["skipped"]],
            "progress": dict(sorted(progress.items()))}


def copy_programs(source: Path, worker: Path) -> None:
    shutil.rmtree(worker, ignore_errors=True)
    worker.mkdir(parents=True)
    for program in source.iterdir():
        if program.suffix.lower() in (".exe", ".dll"):
            shutil.copy2(program, worker / program.name)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("exe", type=Path)
    ap.add_argument("data")
    ap.add_argument("filter", nargs="?", default="")
    ap.add_argument("--changed", action="store_true", help="only what the changes against origin/master can break")
    # Half the machine: it is used on the side.
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    ap.add_argument("--missions", type=int, default=3, help="long cases running at the same time")
    a = ap.parse_args()
    exe = a.exe.resolve()
    data = os.path.abspath(a.data)
    results = exe.parent / "test-results.json"
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    # A 32 bit process ends at 4 GB anyway. The job also ends whatever a case leaves running.
    guard.limit(4, max(8, 2 * a.jobs + 4))
    listed = subprocess.run([str(exe), "--list"], capture_output=True, text=True, timeout=60)
    # A name two files share runs both cases in one process, so once.
    names = [n for n in dict.fromkeys(listed.stdout.split()) if a.filter in n]
    if listed.returncode or not names:
        print(f"FAIL no test case (filter '{a.filter}', --list exit code {listed.returncode})")
        return 1
    if a.changed:
        files = testmap.changed_files()
        picked = testmap.select(files, names)
        print(f"--changed: {len(picked)} of {len(names)} cases for "
              f"{'an unknown base' if files is None else f'{len(files)} changed files'}")
        names = picked
        if not names:
            return 0
    full = not a.filter and not a.changed
    if full:
        results.unlink(missing_ok=True)  # after a crash no old result may be recorded

    times_file = exe.parent / "test-times.json"
    times = read_times(times_file)
    limit = int(os.environ.get("FUTURECOP_TEST_TIMEOUT_S") or 3600)  # a busy machine plays a mission much slower
    env = dict(os.environ, FUTURECOP_BACKGROUND="1", FUTURECOP_TEST_TIMEOUT_S=str(limit))
    env.pop("FUTURECOP_PART", None)  # a part of a mission is not its case
    jobs = min(a.jobs, len(names))
    workers = [exe.parent / "test-workers" / str(i) for i in range(jobs)]
    for worker in workers:
        copy_programs(exe.parent, worker)
    pending = longest_first(names, times)
    long = {n for n in names if is_long(n, times)}
    running = 0  # long cases
    done: dict[str, dict] = {}
    free = threading.Condition()

    def run_case(name: str, worker: Path) -> dict:
        # The exe ends itself after `limit` seconds, this is for one that cannot even do that.
        with subprocess.Popen([str(worker / exe.name), data, "=" + name], stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, env=env,
                              creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS) as process:
            try:
                output, _ = process.communicate(timeout=limit + 60 if limit else None)
                code = process.returncode
            except subprocess.TimeoutExpired:
                process.kill()
                output, _ = process.communicate()
                code = 124
        return read_case(name, code, output.decode("utf-8", errors="replace"))

    def work(worker: Path) -> None:
        nonlocal running
        while True:
            with free:
                while pending and not (name := next_case(pending, long, running, max(1, a.missions))):
                    free.wait()
                if not pending:
                    return
                pending.remove(name)
                running += name in long
            with machine.mission_slot() if name in long else contextlib.nullcontext():
                begin = time.monotonic()
                case = run_case(name, worker)
            with free:
                running -= name in long
                done[name] = case
                if not case["skipped"]:
                    times[name] = round(time.monotonic() - begin, 1)
                print("\n".join(case["lines"]), flush=True)
                free.notify_all()

    start = time.monotonic()
    threads = [threading.Thread(target=work, args=(worker,), daemon=True) for worker in workers]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()

    times_file.write_text(json.dumps(times, indent=1), encoding="utf-8")
    merged = merge(names, done)
    slowest = sorted(((times[n], n) for n in merged["cases"]), reverse=True)[:20]
    if len(slowest) > 1:
        print("Slowest cases:")
        for seconds, name in slowest:
            print(f"{seconds:9.1f} s  {name}")
    leaks = [c["leaks"] for c in done.values() if c["leaks"]]
    if leaks:
        print(f"leaks: {sum(b for b, _ in leaks)} bytes in {sum(m for _, m in leaks)} measurements")
    print(f"{len(names)} cases in {time.monotonic() - start:.0f} s with {jobs} processes")
    print(f"{'FEHLGESCHLAGEN' if merged['failures'] else 'BESTANDEN'} "
          f"({merged['failures']} Fehler, {len(merged['skipped'])} übersprungen)")
    if full:
        results.write_text(json.dumps(merged, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
        print(f"Ergebnisse: {results}")
    return 1 if merged["failures"] else 0


if __name__ == "__main__":
    sys.exit(main())

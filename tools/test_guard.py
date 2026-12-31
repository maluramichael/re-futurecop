"""uv run --no-project python -I tools/test_guard.py      the limits of tools/guard.py on this system"""

import os
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import guard

SLEEP = "import time; time.sleep(60)"


def alive(pid):
    if sys.platform == "win32":
        listed = subprocess.run(["tasklist", "/FI", f"PID eq {pid}", "/NH"], capture_output=True, text=True,
                                errors="replace", check=True).stdout
        return str(pid) in listed.split()
    try:
        state = Path(f"/proc/{pid}/stat").read_text().rpartition(")")[2].split()[0]
        return state != "Z"
    except FileNotFoundError:
        if sys.platform == "linux":
            return False
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    return True


def run(code, **limits):
    """(exit code, stderr) of python code under guard.run."""
    with tempfile.TemporaryFile() as errors:
        done = guard.run([sys.executable, "-c", code], stderr=errors, timeout=60, **limits)
        errors.seek(0)
        return done, errors.read().decode(errors="replace")


class Run(unittest.TestCase):
    def test_the_exit_code_is_passed_on(self):
        self.assertEqual(run("raise SystemExit(7)", seconds=30), (7, ""))

    def test_a_child_past_the_time_limit_is_ended(self):
        start = time.monotonic()
        code, errors = run(SLEEP, seconds=1)
        self.assertEqual(code, guard.TIMED_OUT)
        self.assertEqual(errors.strip(), "guard: time limit of 1 s passed, process tree ended")
        self.assertLess(time.monotonic() - start, 30)

    def test_a_child_past_the_memory_limit_does_not_get_it(self):
        code, errors = run("x = bytearray(700 << 20); import time; time.sleep(5)", seconds=30, process_gb=0.5, total_gb=1)
        self.assertNotIn(code, (0, guard.TIMED_OUT), errors)
        self.assertEqual(run("x = bytearray(100 << 20)", seconds=30, process_gb=0.5, total_gb=1)[0], 0)

    def grandchild(self, then, **limits):
        """The child starts a sleeping grandchild, says its number and goes on with `then`."""
        with tempfile.TemporaryDirectory() as folder:
            note = Path(folder) / "pid"
            code = ("import subprocess, sys, time; from pathlib import Path; "
                    f"p = subprocess.Popen([sys.executable, '-c', {SLEEP!r}], stdout=subprocess.DEVNULL, "
                    f"stderr=subprocess.DEVNULL); Path({str(note)!r}).write_text(str(p.pid)); {then}")
            done = run(code, **limits)[0]
            pid = int(note.read_text())
        deadline = time.monotonic() + 5
        while alive(pid):
            self.assertLess(time.monotonic(), deadline, "the grandchild lives")
            time.sleep(0.05)
        return done

    def test_the_grandchild_dies_at_the_time_limit(self):
        self.assertEqual(self.grandchild("time.sleep(60)", seconds=3), guard.TIMED_OUT)

    def test_the_grandchild_dies_when_the_child_ends(self):
        self.assertEqual(self.grandchild("pass", seconds=30), 0)

    def test_the_command_line(self):
        done = subprocess.run([sys.executable, "-I", guard.__file__, "--seconds", "1", sys.executable, "-c", SLEEP],
                              capture_output=True, text=True, timeout=60)
        self.assertEqual(done.returncode, guard.TIMED_OUT, done.stderr)


class Limit(unittest.TestCase):
    def test_limit_holds_for_the_caller_and_its_children(self):
        folder = str(Path(__file__).resolve().parent)
        code = (f"import subprocess, sys; sys.path.insert(0, {folder!r}); import guard; guard.limit(0.5, 1); "
                "child = subprocess.run([sys.executable, '-c', 'x = bytearray(700 << 20)'], capture_output=True); "
                "assert child.returncode != 0; x = bytearray(700 << 20); import time; time.sleep(5)")
        done = subprocess.run([sys.executable, "-c", code], capture_output=True, timeout=60)
        self.assertNotEqual(done.returncode, 0)
        self.assertNotIn(b"AssertionError", done.stderr)


if __name__ == "__main__":
    unittest.main()

"""Tests of the logic in machine, build, check, build_setup, release, slice and make_icon:

    uv run --no-project --with pillow python -I tools/test_tools.py
"""
from __future__ import annotations

import contextlib
import io
import os
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import build
import build_setup
import check
import machine
import release
import slice as slice_run

try:
    import make_icon
except ImportError:  # no pillow
    make_icon = None


def git(repo: Path, *args: str) -> None:
    subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", *args], cwd=repo, check=True, capture_output=True)


class Machine(unittest.TestCase):
    def test_a_work_tree_reads_the_settings_of_the_main_one(self):
        with tempfile.TemporaryDirectory() as folder:
            repo, tree = Path(folder, "repo"), Path(folder, "tree")
            repo.mkdir()
            git(repo, "init", "-q")
            git(repo, "commit", "-q", "--allow-empty", "-m", "start")
            git(repo, "worktree", "add", "-q", str(tree))
            self.assertEqual(machine.config(tree, required=False), {})
            with self.assertRaisesRegex(SystemExit, "machine.example.json"):
                machine.config(tree)
            (repo / ".local").mkdir()
            (repo / ".local/machine.json").write_text('{"game_dir": "E:/game"}', encoding="utf-8-sig")
            self.assertEqual(machine.config(tree), {"game_dir": "E:/game"})
            self.assertEqual(machine.main_worktree(tree).resolve(), repo.resolve())

    @unittest.skipUnless(machine.WINDOWS, "named mutexes")
    def test_a_taken_mutex_stops_after_the_limit_and_a_killed_holder_frees_it(self):
        name = f"re-test-slot-{os.getpid()}"
        hold = (f"import sys, time; sys.path.insert(0, {str(TOOLS)!r}); import machine\n"
                f"with machine.mutex(({name!r},), 10, 'busy'): print('held', flush=True); time.sleep(60)")
        with subprocess.Popen([sys.executable, "-c", hold], stdout=subprocess.PIPE, encoding="utf-8") as holder:
            self.assertEqual(holder.stdout.readline().strip(), "held")
            begin = time.monotonic()
            with self.assertRaisesRegex(SystemExit, "busy"), machine.mutex((name,), 1.5, "busy"):
                pass
            self.assertLess(time.monotonic() - begin, 5)
            holder.kill()
            holder.wait()
        with machine.mutex((name,), 5, "busy"):  # abandoned: ours
            pass


class Check(unittest.TestCase):
    def test_steps(self):
        self.assertEqual(check.options([]).steps, ["format", "tidy", "xp", "asan", "linux"])
        self.assertEqual(check.options(["--full"]).steps, [step for step in check.STEPS if step != "xp"])
        self.assertEqual(check.options(["--only", "format,tidy"]).steps, ["format", "tidy"])
        self.assertEqual(check.options(["--fix"]).steps, ["format"])
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            check.options(["--only", "test"])

    def test_leaks(self):
        self.assertEqual(check.leak_problem("x\nleaks: 0 bytes in 3 measurements\n"), "")
        self.assertIn("5 bytes", check.leak_problem("leaks: 5 bytes in 3 measurements\n"))
        self.assertIn("nothing", check.leak_problem("all tests passed\n"))

    def test_settings_are_lines_that_check_sh_can_read(self):
        text = (TOOLS / "check.py").read_text(encoding="utf-8")
        for name in ("ARCH", "FOLDERS", "EXTENSIONS", "TEST_EXE", "BACKGROUND_ENV", "DATA_ENV", "BUILD_TARGET", "TIDY_SKIP"):
            self.assertRegex(text, rf'(?m)^{name} = "', name)
        self.assertRegex(text, r"(?m)^TEST_ARGS = \[")


class Release(unittest.TestCase):
    def refusal(self, answers: dict[tuple[str, ...], str], version: str = "0.6.0") -> str:
        def run(*command: str) -> str:
            return answers.get(command, "")

        with mock.patch.object(release, "run", run), self.assertRaises(SystemExit) as raised, \
                contextlib.redirect_stdout(io.StringIO()):
            release.main(["--version", version, "--dry-run"])
        return str(raised.exception)

    def test_refusals(self):
        self.assertIn("0.6.0", self.refusal({}, "v1"))
        self.assertIn("not clean", self.refusal({("git", "status", "--porcelain", "--untracked-files=no"): " M a"}))
        self.assertIn("origin/master", self.refusal({("git", "rev-parse", "HEAD"): "a", ("git", "rev-parse", "origin/master"): "b"}))
        self.assertIn("exists", self.refusal({("git", "tag", "-l", "v0.6.0"): "v0.6.0"}))

    def test_release_requires_all_three_downloads(self):
        names = release.RELEASE_FILES
        self.assertEqual(names, ["re-futurecop-setup", "re-futurecop-portable", "re-futurecop-linux"])
        self.assertEqual(release.missing_release_files(names, names), [])
        self.assertEqual(release.missing_release_files(names[:1], names), names[1:])

    def test_release_refuses_a_green_build_without_the_portable_zip(self):
        notes = "> [!WARNING]\n> Early build.\n\nFuture Cop 0.6.0\n\n## New since 0.5.0\n"
        with mock.patch.object(Path, "read_text", return_value=notes):
            reason = self.refusal({
                ("git", "tag", "-l"): "v0.5.0",
                ("git", "remote", "get-url", "--all", "--push", "origin"): "git@github.com:someone/re-futurecop.git",
                ("gh", "run", "list", "-R", "someone/re-futurecop", "-c", "", "--workflow", "build.yml",
                 "--json", "conclusion,databaseId"): '[{"databaseId": 2, "conclusion": "success"}]',
                ("gh", "api", "repos/someone/re-futurecop/actions/runs/2/artifacts?per_page=100"):
                    '{"artifacts": [{"name": "re-futurecop-setup"}, {"name": "re-futurecop-linux"}]}',
            })
        self.assertIn("has no re-futurecop-portable", reason)


class Slice(unittest.TestCase):
    def test_the_player_clicks_start_and_quits_after_the_mission(self):
        self.assertEqual(slice_run.player_route("goto 1 2\nwait 5\n"),
                         "click 430 300\nmission\ngoto 1 2\nwait 5\nwait 2000\nquit\n")


class Windows(unittest.TestCase):
    def test_elsewhere_the_windows_tools_say_so(self):
        with mock.patch.object(machine, "WINDOWS", False):
            for tool in (build.main, build_setup.main, slice_run.main):
                with self.assertRaisesRegex(SystemExit, "Windows"):
                    tool([])


@unittest.skipUnless(make_icon, "needs pillow")
class Icon(unittest.TestCase):
    def test_ico_has_all_sizes_as_bmp(self):
        from PIL import Image
        frames = [Image.new("RGBA", (size, size), (1, 2, 3, 255)) for size in make_icon.SIZES]
        data = make_icon.ico(frames)
        self.assertEqual(struct.unpack_from("<HHH", data), (0, 1, 5))
        for i, size in enumerate(make_icon.SIZES):
            width, *_, length, offset = struct.unpack_from("<BBBBHHII", data, 6 + 16 * i)
            self.assertEqual(width, size % 256)
            self.assertEqual(struct.unpack_from("<Iii", data, offset), (40, size, 2 * size))
            self.assertEqual(length, 40 + size * size * 4 + (size + 31) // 32 * 4 * size)


if __name__ == "__main__":
    unittest.main()

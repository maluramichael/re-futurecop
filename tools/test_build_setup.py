"""Tests of the portable zip in build_setup.py, with a made up repo:

    uv run --no-project python -I templates/tools/test_build_setup.py
"""
from __future__ import annotations

import contextlib
import io
import sys
import tempfile
import time
import unittest
import zipfile
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_setup
import machine

PORTABLE = ((".local/bin/game.exe", "game.exe"), (".local/bin/re-game-launcher.exe", "re-game-launcher.exe"),
            ("LICENSE", "LICENSE.txt"))
FILES = ["re-game/game.exe", "re-game/re-game-launcher.exe", "re-game/LICENSE.txt", "re-game/README.txt"]
BUILD = """import sys
from pathlib import Path
if "--version" in sys.argv:
    sys.exit("unknown switch --version")
bin_ = Path(__file__).resolve().parent.parent / ".local/bin"
bin_.mkdir(parents=True, exist_ok=True)
for name in ("game.exe", "re-game-launcher.exe"):
    (bin_ / name).write_text(name)
"""


class Portable(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.repo = Path(folder.name)
        for patch in (mock.patch.object(build_setup, "PROJECT", "re-game"),
                      mock.patch.object(build_setup, "PORTABLE", PORTABLE),
                      mock.patch.object(build_setup, "REPO", self.repo),
                      mock.patch.object(machine, "REPO", self.repo),
                      mock.patch.object(machine, "WINDOWS", True)):
            patch.start()
            self.addCleanup(patch.stop)
        self.write("LICENSE", "license")
        self.write("tools/build.py", BUILD)
        self.write("CMakeLists.txt", "cmake_minimum_required(VERSION 3.20)\nproject(game VERSION 1.2.3 LANGUAGES CXX)\n")

    def write(self, name: str, text: str) -> None:
        (self.repo / name).parent.mkdir(parents=True, exist_ok=True)
        (self.repo / name).write_text(text, encoding="utf-8")

    def built(self) -> None:
        self.write(".local/bin/game.exe", "engine")
        self.write(".local/bin/re-game-launcher.exe", "launcher")

    def test_exactly_the_listed_files_and_a_readme(self):
        self.built()
        archive = build_setup.portable("1.0.0", self.repo)
        self.assertEqual(archive, self.repo / ".local/bin/re-game-1.0.0-portable.zip")
        with zipfile.ZipFile(archive) as zipped:
            self.assertEqual(zipped.namelist(), FILES)
            readme = zipped.read("re-game/README.txt").decode()
        for words in ("your own copy", "re-game-launcher.exe", "delete the folder"):
            self.assertIn(words, readme)

    def test_the_readme_of_the_game_wins(self):
        self.built()
        self.write("setup/portable-readme.txt", "our own words")
        with zipfile.ZipFile(build_setup.portable("1.0.0", self.repo)) as zipped:
            self.assertEqual(zipped.namelist(), FILES)
            self.assertEqual(zipped.read("re-game/README.txt"), b"our own words")

    def test_two_runs_give_the_same_bytes(self):
        self.built()
        first = build_setup.portable("1.0.0", self.repo).read_bytes()
        self.built()  # newer files, same content
        with mock.patch("time.time", return_value=time.time() + 5000):
            second = build_setup.portable("1.0.0", self.repo).read_bytes()
        self.assertEqual(first, second)

    def test_a_missing_file_is_named(self):
        with self.assertRaisesRegex(SystemExit, "game.exe"):
            build_setup.portable("1.0.0", self.repo)

    def test_without_an_installer_the_zip_takes_the_version_of_cmake(self):
        self.write("setup/portable-readme.txt", "a readme alone is no installer")
        with contextlib.redirect_stdout(io.StringIO()):
            build_setup.main(["--portable"])  # returns: exit code 0
        self.assertTrue((self.repo / ".local/bin/re-game-1.2.3-portable.zip").is_file())

    def test_dev_only_without_any_version(self):
        self.write("CMakeLists.txt", "project(game LANGUAGES CXX)\n")
        with contextlib.redirect_stdout(io.StringIO()):
            build_setup.main(["--portable"])
        self.assertTrue((self.repo / ".local/bin/re-game-dev-portable.zip").is_file())

    def test_with_an_installer_the_setup_is_still_asked_for(self):
        self.write("setup/CMakeLists.txt", "")
        with self.assertRaisesRegex(SystemExit, "setup missing"):
            build_setup.main(["--portable"])


if __name__ == "__main__":
    unittest.main()

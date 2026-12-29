"""uv run --no-project python -I tools/test_test.py"""
import importlib.util
import json
import subprocess
import tempfile
import unittest
from unittest import mock
from pathlib import Path

spec = importlib.util.spec_from_file_location("runner", Path(__file__).with_name("test.py"))
runner = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runner)
testmap = runner.testmap  # test.py has put tools/ on the path
import progress  # noqa: E402


class Runner(unittest.TestCase):
    def test_merge(self):
        ok = runner.read_case("a", 0, "== a\nok   fine\n     Fortschritt k: 2 von 5\nleaks: 0 bytes in 1 measurements\n"
                                      "BESTANDEN (0 Fehler, 0 übersprungen)\n")
        self.assertEqual(ok["leaks"], (0, 1))
        self.assertNotIn("BESTANDEN (0 Fehler, 0 übersprungen)", ok["lines"])
        skipped = runner.read_case("b", 0, "== b (übersprungen, braucht Spieldaten)\n")
        failed = runner.read_case("c", 1, "== c\nFAIL one\nFAIL two\n")
        crashed = runner.read_case("d", 3221225477, "== d\nok   before the crash\n")
        got = runner.merge(["a", "b", "c", "d"], {c["name"]: c for c in (crashed, failed, skipped, ok)})
        self.assertEqual(got, {"failures": 3, "cases": {"a": True, "c": False, "d": False}, "skipped": ["b"],
                               "progress": {"k": [2, 5]}})

    def test_longest_first(self):
        self.assertEqual(runner.longest_first(["short", "new", "long"], {"short": 1, "long": 9}),
                         ["new", "long", "short"])

    def test_only_a_few_long_cases_at_once(self):
        pending, long = ["autopilot_a", "slow", "quick"], {"autopilot_a", "slow"}
        self.assertEqual(runner.next_case(pending, long, 2, 3), "autopilot_a")
        self.assertEqual(runner.next_case(pending, long, 3, 3), "quick")
        self.assertIsNone(runner.next_case(pending[:2], long, 3, 3))


class Record(unittest.TestCase):
    def record(self, names):
        with tempfile.TemporaryDirectory() as folder:
            results = Path(folder) / "test-results.json"
            results.write_text(json.dumps({"failures": 0, "cases": dict.fromkeys(names, True), "skipped": []}))
            with mock.patch.object(progress, "TEST_RESULTS", results), mock.patch("sys.platform", "win32"):
                return progress.record([], [])

    def test_a_run_of_an_older_build_is_not_taken(self):
        cases = sorted(testmap.cases())
        self.assertEqual(progress.still_in_source(set(cases)), set(cases))
        self.assertLessEqual(Map.missions, progress.required_cases())
        added = min(Map.missions)  # stands in #ifndef _DEBUG
        self.assertIsNone(self.record([c for c in cases if c != added]))  # built before a rebase that added it
        self.assertEqual(self.record(cases)[0]["cases"], cases)


class Map(unittest.TestCase):
    missions = {f"the_autopilot_wins_mission_{n}" for n in range(1, 9)}

    def picked(self, *files):
        return set(testmap.select(list(files), list(testmap.cases())))

    def test_every_case_is_in_a_group(self):
        lost = {name: groups for name, groups in testmap.cases().items() if not groups <= set(testmap.GROUPS)}
        self.assertEqual(lost, {}, "add the group of the new test file to tools/testmap.py")
        self.assertLessEqual(self.missions, set(testmap.cases()))
        for pattern, groups in testmap.RULES:
            self.assertLessEqual({g.replace("{n}", "1") for g in groups}, set(testmap.GROUPS), pattern)

    def test_drawing_hud_and_menus_play_no_mission(self):
        for path in ("engine/sim/effects.cpp", "engine/sim/debris.cpp", "engine/hud/hud.cpp", "engine/menu/menu.cpp"):
            picked = self.picked(path)
            self.assertTrue(picked, path)
            self.assertFalse(picked & self.missions, path)
            self.assertNotIn("the_secret_weapons_are_found_and_the_saved_game_keeps_them", picked, path)

    def test_play_runs_the_missions(self):
        for path in ("engine/sim/player.cpp", "engine/sim/combat_guns.cpp", "engine/sim/enemies.cpp",
                     "engine/sim/script.cpp", "app/mission.cpp"):
            self.assertLessEqual(self.missions, self.picked(path), path)

    def test_a_route_runs_its_mission(self):
        picked = self.picked("tests/playthrough/07_lax_spaceport_2.route")
        self.assertEqual(picked & self.missions, {"the_autopilot_wins_mission_7"})
        secrets = "the_secret_weapons_are_found_and_the_saved_game_keeps_them"
        self.assertNotIn(secrets, picked)
        self.assertIn(secrets, self.picked("tests/playthrough/04_venice_beach.route"))

    def test_unknown_runs_everything_and_docs_nothing(self):
        for files in (["engine/data/terrain.cpp"], ["CMakeLists.txt"], ["tools/build.py"], ["new/thing"], None):
            self.assertEqual(set(testmap.select(files, list(testmap.cases()))), set(testmap.cases()), files)
        self.assertEqual(self.picked("docs/progress.md", "README.md", "tools/test.py"), set())

    def test_since_the_passed_tree_a_docs_commit_picks_nothing(self):
        with tempfile.TemporaryDirectory() as folder, mock.patch.object(testmap, "REPO", Path(folder)):
            def git(*args):
                return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", *args], cwd=folder,
                                      check=True, capture_output=True, text=True).stdout.strip()

            def commit(path):
                Path(folder, path).write_text("x", encoding="utf-8")
                git("add", path)
                git("commit", "-q", "-m", path)

            git("init", "-q")
            commit("start")
            passed = git("rev-parse", "HEAD^{tree}")
            commit("README.md")
            self.assertEqual(testmap.changed_files(passed, since=True), ["README.md"])
            commit("CMakeLists.txt")
            self.assertIn("CMakeLists.txt", testmap.changed_files(passed, since=True))
            self.assertIsNone(testmap.changed_files("0" * 40, since=True))

    def test_comments_and_blank_lines_play_no_mission(self):
        path = "engine/sim/combat.cpp"
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, path)
            source.parent.mkdir(parents=True)

            def git(*args):
                subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", *args], cwd=folder, check=True,
                               capture_output=True)

            def changed(text):
                source.write_text(text, encoding="utf-8")
                with mock.patch.object(testmap, "REPO", Path(folder)):
                    return testmap.changed_files("HEAD")

            before = "// old\nint a = 1;\n#define B a \\\n// in the macro\n"
            source.write_text(before, encoding="utf-8")
            git("init", "-q")
            git("add", path)
            git("commit", "-q", "-m", "start")
            self.assertEqual(changed(before.replace("// old\n", "  // new\n// more\n\n")), [])
            for old, new in (("a = 1", "a = 2"), ("a = 1;", "a = 1;  // trailing"), ("// old", "/* old */"),
                             ("// old", "// */ int c;"), ("// old", "// old \\"), ("in the macro", "other"),
                             ("// old", 'auto r = R"(\n// text\n)";')):
                self.assertEqual(changed(before.replace(old, new)), [path], new)
        self.assertLessEqual(self.missions, self.picked(path))


if __name__ == "__main__":
    unittest.main()

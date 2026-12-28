"""uv run --no-project python -I tools/test_test.py"""
import importlib.util
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("runner", Path(__file__).with_name("test.py"))
runner = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runner)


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


if __name__ == "__main__":
    unittest.main()

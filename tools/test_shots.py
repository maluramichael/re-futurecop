"""uv run --no-project python -I tools/test_shots.py"""
import importlib.util
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("shots", Path(__file__).with_name("shots.py"))
shots = importlib.util.module_from_spec(spec)
spec.loader.exec_module(shots)


class Shots(unittest.TestCase):
    LIST = '# comment\n\nmenu | Main "menu" & more | M2C 3\nfight | A fight | -level M2C -play :: hold gun 4\nend | The end | OV 7\n'

    def test_list(self):
        got = shots.read_list(self.LIST)
        self.assertEqual([s[0] for s in got], ["menu", "fight", "end"])
        self.assertEqual(got[1][2], "-level M2C -play :: hold gun 4")
        for bad in ("../x | bad | M2C 1", "a | no route | XY 1", "a | nothing |"):
            self.assertRaises(SystemExit, shots.read_list, bad)

    def test_gallery_has_no_header_row_and_escapes(self):
        text = shots.gallery(shots.read_list(self.LIST))
        self.assertEqual((text.count("<tr>"), text.count("<td ")), (2, 3))
        self.assertIn("Main &quot;menu&quot; &amp; more", text)
        self.assertNotIn("|", text)

    def test_block_is_replaced_and_stays(self):
        got = shots.read_list(self.LIST)
        old = "# T\n\n<!-- gallery:start -->\nold \\1\n<!-- gallery:end -->\n\n## End\n"
        new = shots.with_gallery(old, got)
        self.assertNotIn("old", new)
        self.assertTrue(new.startswith("# T\n") and new.endswith("## End\n"))
        self.assertEqual(shots.with_gallery(new, got), new)
        self.assertIn("## Screenshots", shots.with_gallery("# T\n", got))


if __name__ == "__main__":
    unittest.main()

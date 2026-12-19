"""Regression tests for the lossless Markdown specification mirror."""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from split_spec import split_text


class SplitSpecTests(unittest.TestCase):
    def sections(self, source, expected):
        parts = split_text(source)
        self.assertEqual([title for _, title, _ in parts], ["Preamble", *expected])
        self.assertEqual("".join(body for _, _, body in parts), source)

    def test_tilde_fence_hides_example_headings(self):
        self.sections("## 1. First\n~~~text\n## Example\n~~~\n## 2. Second\n",
                      ["1. First", "2. Second"])

    def test_shorter_and_mismatched_fences_do_not_end_block(self):
        self.sections("## 1. First\n````md\n```\n## Example\n~~~\n## More\n````\n## 2. Second\n",
                      ["1. First", "2. Second"])

    def test_marker_with_trailing_text_cannot_close_a_fence(self):
        self.sections("## 1. First\n  ~~~\n~~~not a closer\n## Example\n~~~~  \n## 2. Second\n",
                      ["1. First", "2. Second"])

    def test_cli_preserves_line_endings_and_detects_a_changed_part(self):
        script = Path(__file__).with_name("split_spec.py")
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source, out = root / "source.md", root / "parts"
            original = b"Preamble\r\n## 1. First\r\nBody\n## 2. Second\r\nNo final newline"
            source.write_bytes(original)

            def run(command):
                return subprocess.run([sys.executable, str(script), command, "--spec", str(source),
                                       "--out", str(out)], capture_output=True, check=False)

            self.assertEqual(run("split").returncode, 0)
            self.assertEqual(run("check").returncode, 0)
            self.assertEqual(run("join").returncode, 0)
            self.assertEqual(source.read_bytes(), original)
            first = out / "001-first.md"
            first.write_bytes(first.read_bytes().replace(b"\r\n", b"\n"))
            self.assertEqual(run("check").returncode, 1)

            first.write_bytes(first.read_bytes().replace(b"First", b"Renamed"))
            self.assertEqual(run("join").returncode, 0)
            self.assertEqual(run("check").returncode, 0)
            index = out / "INDEX.md"
            current_index = index.read_text(encoding="utf-8")
            self.assertIn("[001-first.md](001-first.md) | 1. Renamed |", current_index)
            index.write_text(current_index.replace("1. Renamed", "1. First"), encoding="utf-8")
            self.assertEqual(run("check").returncode, 1)


if __name__ == "__main__":
    unittest.main()

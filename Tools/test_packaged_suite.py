#!/usr/bin/env python3
"""Portable tests of packaged_suite.py (no Unreal needed)."""
import os
import re
import tempfile
import unittest
from pathlib import Path

import packaged_suite as suite


class PackagedSuiteTest(unittest.TestCase):
    def test_scripts_and_options_exist(self):
        for name, (script, *options) in suite.SUITE.items():
            with self.subTest(name):
                source = (suite.TOOLS / script).read_text(encoding="utf-8")
                for option in ["--build", *(o for o in options if o.startswith("--"))]:
                    self.assertIsNotNone(re.search(rf'add_argument\(\s*"{option}"', source), option)

    def test_required_options_are_given(self):
        for name, (script, *options) in suite.SUITE.items():
            with self.subTest(name):
                source = (suite.TOOLS / script).read_text(encoding="utf-8")
                required = re.findall(r'add_argument\(\s*"(--[\w-]+)"[^\n]*required=True', source)
                self.assertEqual([o for o in required if o not in [*options, "--build"]], [])

    def test_a_new_folder_for_each_run(self):
        self.assertEqual(suite.filled(["--logs", suite.NEW_FOLDER, "--keep"], Path("a")), ["--logs", "a", "--keep"])
        self.assertEqual(suite.filled(["--case", "score"], Path("a")), ["--case", "score"])

    def test_evidence_stays_with_the_suite(self):
        """A script that writes in Saved/Logs of the project by default gets a folder of the run instead."""
        for name, (script, *options) in suite.SUITE.items():
            with self.subTest(name):
                source = (suite.TOOLS / script).read_text(encoding="utf-8")
                if re.search(r'"--logs"[^\n]*default=ROOT / "Saved"', source):
                    self.assertEqual(options[options.index("--logs") + 1] if "--logs" in options else None, suite.NEW_FOLDER)

    def test_colours_runs_both_maps_with_own_logs(self):
        for case, map_name in (("colours", "arena"), ("colours_depot", "depot")):
            script, *options = suite.SUITE[case]
            self.assertEqual(script, "colours_test.py")
            self.assertEqual(options[options.index("--map") + 1], map_name)
            self.assertEqual(options[options.index("--out") + 1], suite.NEW_FOLDER)

    def test_choice(self):
        self.assertEqual(suite.chosen(""), list(suite.SUITE))
        self.assertEqual(suite.chosen("sprint, score"), ["score", "sprint"])
        with self.assertRaises(ValueError):
            suite.chosen("sprint,nothing")

    def test_a_failure_is_never_hidden(self):
        self.assertEqual(suite.verdict([]), "NOT RUN")
        self.assertEqual(suite.verdict([0]), "PASSED")
        self.assertEqual(suite.verdict([1, 1, 1]), "FAILED")
        self.assertEqual(suite.verdict([1, 0, 0]), "UNSTABLE (1 of 3 runs failed)")
        self.assertEqual(suite.verdict([3, 0, 0]), "PASSED (1 inconclusive)")
        self.assertEqual(suite.verdict([3, 3, 3]), "INCONCLUSIVE")
        self.assertEqual(suite.verdict([3, 1, 0]), "UNSTABLE (1 of 2 runs failed) (1 inconclusive)")
        self.assertEqual(suite.verdict([1, 3, 1]), "FAILED (1 inconclusive)")

    def test_the_logs_of_a_failed_run_are_kept(self):
        with tempfile.TemporaryDirectory() as folder:
            logs, kept = Path(folder, "Logs"), Path(folder, "kept")
            (logs / "rejoin" / "host").mkdir(parents=True)
            for name, age in (("old.log", 0), ("rejoin/host/new.log", 100), ("rejoin/host/rixe_code.txt", 100)):
                (logs / name).write_text(name, encoding="utf-8")
                os.utime(logs / name, (1000 + age, 1000 + age))
            self.assertEqual(suite.keep_logs(logs, 1050, kept), 1)
            found = [p.relative_to(kept).as_posix() for p in kept.rglob("*") if p.is_file()]
            self.assertEqual(found, ["rejoin/host/new.log"])
            self.assertEqual(suite.keep_logs(logs, 5000, kept / "none"), 0)


if __name__ == "__main__":
    unittest.main()

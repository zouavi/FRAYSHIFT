#!/usr/bin/env python3
"""Portable tests of packaged_suite.py (no Unreal needed)."""
import re
import unittest

import packaged_suite as suite


class PackagedSuiteTest(unittest.TestCase):
    def test_scripts_and_options_exist(self):
        for name, (script, *options) in suite.SUITE.items():
            with self.subTest(name):
                source = (suite.TOOLS / script).read_text(encoding="utf-8")
                for option in ["--build", *(o for o in options if o.startswith("--"))]:
                    self.assertIsNotNone(re.search(rf'add_argument\(\s*"{option}"', source), option)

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


if __name__ == "__main__":
    unittest.main()

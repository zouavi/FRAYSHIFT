"""Exercise the bounded release test entry point without launching anything."""
import contextlib
import io
import subprocess
import unittest
from unittest import mock

import validate_project as v


class ReleaseTimeoutTests(unittest.TestCase):
    def run_result(self, code, output):
        result = subprocess.CompletedProcess([], code, stdout=output, stderr="")
        with mock.patch.object(v.subprocess, "run", return_value=result) as run:
            with contextlib.redirect_stdout(io.StringIO()):
                v.validate_release_tests()
            self.assertEqual(run.call_args.kwargs["timeout"], 180)
            self.assertIn("Tools/release", run.call_args.args[0])
            self.assertEqual(run.call_args.kwargs["cwd"], v.ROOT)

    def test_completed_nonempty_suite(self):
        self.run_result(0, "Ran 199 tests\nOK\n")

    def test_empty_suite_fails_closed(self):
        with self.assertRaisesRegex(SystemExit, "ran no tests"):
            self.run_result(0, "Ran 0 tests\nOK\n")

    def test_nonzero_suite_fails_closed(self):
        with self.assertRaisesRegex(SystemExit, "release checks failed"):
            self.run_result(1, "Ran 199 tests\nFAILED\n")

    def test_timeout_has_explicit_failure(self):
        with mock.patch.object(v.subprocess, "run", side_effect=subprocess.TimeoutExpired([], 180)):
            with self.assertRaisesRegex(SystemExit, "180-second timeout"):
                v.validate_release_tests()
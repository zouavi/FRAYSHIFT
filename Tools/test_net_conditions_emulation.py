"""Portable coverage of the packet-emulation evidence gate."""
import contextlib
import io
import types
import unittest
from pathlib import Path
from unittest import mock

import net_conditions_test as runner


class EmulationVerificationTests(unittest.TestCase):
    def run_scenario(self, profile, logs):
        process = types.SimpleNamespace(pid=123, poll=lambda: None)
        host = types.SimpleNamespace(alive=lambda: True, stop=lambda: None)

        def log(path):
            if path.name == "host":
                return "Match rules: first team to 20,"
            return "Welcomed by server\n" + logs.get(path.name, "")

        with contextlib.ExitStack() as stack:
            for name, value in {
                "plan_log_paths": lambda *args: tuple(map(Path, ("host", "a", "b", "a2"))),
                "text": log,
                "LocalHost": lambda *args: host,
                "wait_for": lambda *args: True,
                "suspend": lambda *args, **kwargs: True,
                "kill": lambda *args: None,
                "stats": lambda *args: {"samples": 5},
            }.items():
                stack.enter_context(mock.patch.object(runner, name, value))
            stack.enter_context(mock.patch.object(runner.sys, "argv",
                                                   ["test", "--build", "fake", "--profile", profile]))
            stack.enter_context(mock.patch.object(runner.Path, "is_file", return_value=True))
            stack.enter_context(mock.patch.object(runner.subprocess, "run",
                                                   return_value=types.SimpleNamespace(stdout="")))
            stack.enter_context(mock.patch.object(runner.subprocess, "Popen", return_value=process))
            stack.enter_context(mock.patch.object(runner.time, "sleep"))
            output = stack.enter_context(contextlib.redirect_stdout(io.StringIO()))
            result = runner.main()
        return result, output.getvalue()

    def test_bad_profile_cannot_pass_without_a_marker_on_each_simulated_client(self):
        for logs, missing in (({}, ("A", "A2")), ({"a": "Applying EmulationProfile Bad"}, ("A2",)),
                              ({"a2": "Applying EmulationProfile Bad"}, ("A",))):
            with self.subTest(missing=missing):
                result, output = self.run_scenario("bad", logs)
                self.assertEqual(result, 1)
                for role in missing:
                    self.assertIn(f"client {role} has no log evidence", output)

    def test_simulated_clients_with_markers_can_pass(self):
        result, output = self.run_scenario("bad", {"a": "Applying EmulationProfile Bad",
                                                    "a2": "Applying EmulationProfile bad"})
        self.assertEqual(result, 0)
        self.assertIn("emulation_lines_A=1 emulation_lines_A2=1", output)

    def test_different_profile_and_generic_lag_do_not_count(self):
        for log in ("Applying EmulationProfile Average", "Applying EmulationProfile BadExtra",
                    "PktLag set to 100"):
            with self.subTest(log=log):
                result, output = self.run_scenario("bad", {"a": "Applying EmulationProfile Bad", "a2": log})
                self.assertEqual(result, 1)
                self.assertIn("client A2 has no log evidence", output)

    def test_unemulated_profile_needs_no_markers(self):
        result, _ = self.run_scenario("none", {})
        self.assertEqual(result, 0)


if __name__ == "__main__":
    unittest.main()

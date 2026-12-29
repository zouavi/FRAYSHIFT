"""Portable coverage of the packet-emulation evidence gate."""
import contextlib
import io
import types
import unittest
from pathlib import Path
from unittest import mock

import net_conditions_test as runner


def world(level):
    return f"LogWorld: Bringing World {level}.{level.rsplit('/', 1)[-1]} up for play\n"


def welcome(level):
    return f"Welcomed by server (Level: {level}, Game: Test)\n"


class EmulationVerificationTests(unittest.TestCase):
    def run_scenario(self, profile, logs, map_name="arena", actual=None):
        process = types.SimpleNamespace(pid=123, poll=lambda: None)
        host = types.SimpleNamespace(alive=lambda: True, stop=lambda: None)
        level = runner.MAPS[actual or map_name]

        def log(path):
            if path.name == "host":
                return "Match rules: first team to 20,\n" + world(level) * 2
            return welcome(level) + world(level) * (1 if path.name == "a2" else 2) + logs.get(path.name, "")

        with contextlib.ExitStack() as stack:
            for name, value in {
                "plan_log_paths": lambda *args: tuple(map(Path, ("host", "a", "b", "a2"))),
                "text": log,
                "LocalHost": lambda *args: host,
                "wait_for": lambda *args: True,
                "suspend": lambda *args, **kwargs: True,
                "kill": lambda *args: None,
                "stats": lambda *args: {"samples": 5},
                "warning_problems": lambda *args: [],  # covered by test_net_conditions_warning.py
            }.items():
                stack.enter_context(mock.patch.object(runner, name, value))
            stack.enter_context(mock.patch.object(runner.sys, "argv",
                                                   ["test", "--build", "fake", "--profile", profile, "--map", map_name]))
            stack.enter_context(mock.patch.object(runner.Path, "is_file", return_value=True))
            stack.enter_context(mock.patch.object(runner.subprocess, "run",
                                                   return_value=types.SimpleNamespace(stdout=b"")))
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

    def test_depot_requires_depot_in_play(self):
        self.assertEqual(self.run_scenario("none", {}, "depot")[0], 0)
        result, output = self.run_scenario("none", {}, "depot", actual="arena")
        self.assertEqual(result, 1)
        self.assertIn("host: expected /Game/Rixe/Maps/Lvl_RixeDepot", output)

    def test_destroyed_state_on_reconnect_fails_even_without_accessed_none(self):
        warning = ("LogScript: Warning: Attempted to access BP_RixeGameState_C via property State, "
                   "but BP_RixeGameState_C is not valid (pending kill or garbage)")
        result, output = self.run_scenario("none", {"a2": warning}, "depot")
        self.assertEqual(result, 1)
        self.assertIn("SCRIPT/CRASH", output)

    def test_restart_requires_the_same_world_twice(self):
        depot, arena = runner.MAPS["depot"], runner.MAPS["arena"]
        log = welcome(depot) + world(depot) + world("/Temp/Untitled_1")
        runner.check_map(log + world(depot), depot, True, "B")
        for suffix in ("", world(arena), welcome(depot) + world(depot)):
            with self.subTest(suffix=suffix), self.assertRaises(RuntimeError):
                runner.check_map(log + suffix, depot, True, "B")

    def test_reconnect_must_load_the_expected_map(self):
        depot, arena = runner.MAPS["depot"], runner.MAPS["arena"]
        for log in (welcome(depot), welcome(arena) + world(depot), welcome(depot) + world(arena)):
            with self.subTest(log=log), self.assertRaises(RuntimeError):
                runner.check_map(log, depot, False, "A2")


if __name__ == "__main__":
    unittest.main()

"""Portable runner tests; no Windows commands or Unreal process are started."""
import contextlib
import io
import json
import re
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

import packaged_listen_restart_test as runner


class RunnerTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        exe = self.root / "build/fps/Binaries/Win64/fps.exe"
        exe.parent.mkdir(parents=True)
        exe.touch()
        self.clock = 0

    def sleep(self, seconds):
        self.clock += seconds

    def run_scenario(self, launch, expected=1, *extra):
        args = ["runner", "--build", str(self.root / "build"), "--map", "depot", "--timeout", "6", *extra]
        with (patch.object(sys, "argv", args),
              patch.object(runner.tempfile, "mkdtemp", return_value=self.root),
              patch.object(runner.subprocess, "Popen", side_effect=launch),
              patch.object(runner.subprocess, "run", return_value=Mock(stdout=b"", returncode=0)) as commands,
              patch.object(runner.time, "monotonic", lambda: self.clock),
              patch.object(runner.time, "sleep", self.sleep),
              contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO())):
            self.assertEqual(runner.main(), expected)
        return json.loads((self.root / "processes.json").read_text()), commands

    def test_client_exit_does_not_wait_or_attribute_host_cleanup(self):
        host = Mock(pid=1, returncode=1, **{"poll.return_value": None})
        client = Mock(pid=2, returncode=0, **{"poll.return_value": 0})

        def launch(command):
            path = Path(re.search(r'-abslog="([^"]+)"', command)[1])
            if "127.0.0.1" in command:
                return client
            path.write_text("listening on port 7777\n")
            return host

        evidence, commands = self.run_scenario(launch)
        self.assertEqual(self.clock, 0)
        self.assertEqual((evidence["stage"], evidence["outcome"]), ("match_restarts", "early_exit"))
        self.assertEqual(evidence["observed_exit_codes"], {"host": None, "client": 0})
        self.assertTrue(evidence["processes"]["client"]["exited_before_cleanup"])
        self.assertFalse(evidence["processes"]["host"]["exited_before_cleanup"])
        self.assertEqual(commands.call_args.args[0], ["taskkill", "/PID", "1", "/T", "/F"])

    def test_host_timeout_does_not_launch_client(self):
        evidence, _ = self.run_scenario([Mock(pid=1, returncode=1, **{"poll.return_value": None})])
        self.assertEqual(self.clock, 6)
        self.assertEqual((evidence["stage"], evidence["outcome"]), ("host_listen", "timeout"))
        self.assertIsNone(evidence["processes"]["client"])

    def test_host_launch_error_still_writes_evidence(self):
        evidence, _ = self.run_scenario(OSError("launch failed"))
        self.assertEqual((evidence["stage"], evidence["outcome"]), ("launch_host", "launch_failed"))
        self.assertEqual(evidence["processes"], {"client": None, "host": None})

    def test_successful_reconnect_still_observes_full_post_restart_window(self):
        def launch(command):
            path = Path(re.search(r'-abslog="([^"]+)"', command)[1])
            if "127.0.0.1" in command:
                path.write_text("Welcomed by server\n" * 3)
                pid = 2
            else:
                path.write_text("listening on port 7777\n" * 3
                                + "ProcessServerTravel\n" * 2
                                + "Match rules: first team to 20,\n"
                                + "Match restart: players reconnect.\n")
                pid = 1
            return Mock(pid=pid, returncode=1, **{"poll.return_value": None})

        evidence, _ = self.run_scenario(launch, 0, "--reconnect")
        self.assertEqual(self.clock, 20)
        self.assertEqual((evidence["stage"], evidence["outcome"]), ("post_restart", "complete"))
        self.assertTrue(all(not row["exited_before_cleanup"] for row in evidence["processes"].values()))

    def test_post_restart_window_stops_on_exit(self):
        client = Mock(**{"poll.side_effect": [None, 42]})
        with (patch.object(runner.time, "monotonic", lambda: self.clock),
              patch.object(runner.time, "sleep", self.sleep)):
            outcome, codes = runner.wait_for_stage({"client": client}, 20)
        self.assertEqual((outcome, codes, self.clock), ("early_exit", {"client": 42}, 2))


if __name__ == "__main__":
    unittest.main()

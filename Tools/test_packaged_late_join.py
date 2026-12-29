"""Regression checks for the packaged late-join test, including #296."""
import io
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import Mock, patch

import packaged_late_join_test as late
import packaged_listen_restart_test as restart


class LateJoinTests(unittest.TestCase):
    def test_tasklist_blocks_launch_when_busy_or_unavailable(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "fps/Binaries/Win64/fps.exe"
            exe.parent.mkdir(parents=True)
            exe.touch()
            for runner in (late, restart):
                for code, output in [(0, b"FPS.EXE   1234\xff"), (1, b"")]:
                    with (
                        self.subTest(runner=runner.__name__, code=code),
                        patch.object(sys, "argv", ["test", "--build", tmp]),
                        patch.object(subprocess, "run", return_value=Mock(returncode=code, stdout=output)),
                        patch.object(subprocess, "Popen") as launch,
                        patch.object(sys, "stderr", io.StringIO()),
                    ):
                        self.assertEqual(runner.main(), 2)
                        launch.assert_not_called()

    def scenario(self, early=None, timeout=False, wrong_map=False, cut=None):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            exe = root / "fps/Binaries/Win64/fps.exe"
            exe.parent.mkdir(parents=True)
            exe.touch()
            roles = []
            profiles = set()

            def launch(argv):
                role = ("host", "clientA", "clientB")[len(roles)]
                roles.append(role)
                profiles.add(next(a for a in argv if a.startswith("-UserDir=")))
                log = Path(next(a.split("=", 1)[1] for a in argv if a.startswith("-abslog=")))
                log.parent.mkdir(parents=True, exist_ok=True)
                name = Path(late.MAPS["depot"]).name
                mode = "host" if role == "host" else "client"
                report = f"Report: world=1 mode={mode} map={name} time=3 pawn=Player\n"
                if role == "host":
                    self.assertIn(late.MAPS["depot"] + "?listen", argv)
                    log.write_text("listening on port 7777\nMatch rules: first team to 20,\n"
                                   "Join succeeded\nJoin succeeded\nProcessServerTravel\n"
                                   + report + late.FINISHED + report)
                else:
                    log.write_text("Welcomed by server\n" + report)
                proc = Mock()
                proc.poll.return_value = None

                def kill():
                    proc.poll.return_value = 1

                proc.kill.side_effect = kill
                proc.wait.return_value = 1
                if role == "clientA":
                    proc.poll.return_value = early
                    if timeout:
                        proc.wait.side_effect = subprocess.TimeoutExpired("game", 30)
                if role == "clientB":
                    def travel(seconds):
                        if seconds == 90:
                            after = report.replace(name, "Wrong") if wrong_map else "" if cut else report
                            log.write_text(log.read_text() + late.FINISHED + after)
                        elif cut and seconds == 2 and (late.FINISHED in log.read_text()):
                            cut(log, late.FINISHED, report)
                    sleep.side_effect = travel
                return proc

            output = io.StringIO()
            with patch.object(sys, "argv", ["test", "--build", tmp, "--map", "depot"]), \
                    patch.object(late.subprocess, "run", return_value=Mock(returncode=0, stdout=b"INFO\xff")), \
                    patch.object(late.subprocess, "Popen", side_effect=launch), \
                    patch.object(late, "SETTLE", 0.2), \
                    patch.object(late.time, "sleep") as sleep, redirect_stdout(output):
                result = late.main()
            self.assertEqual(len(profiles), len(roles))
            return result, roles, output.getvalue()

    def test_completed_restart(self):
        result, roles, output = self.scenario()
        self.assertEqual(result, 0, output)
        self.assertEqual(roles, ["host", "clientA", "clientB"])

    def test_unplanned_exit_prevents_replacement(self):
        for code in (0, 1, -1073741819):
            with self.subTest(code=code):
                result, roles, output = self.scenario(early=code)
                self.assertEqual(result, 1)
                self.assertEqual(roles, ["host", "clientA"])
                self.assertIn(f"client A exited before forced stop (code {code})", output)

    def test_unconfirmed_drop_prevents_replacement(self):
        result, roles, output = self.scenario(timeout=True)
        self.assertEqual(result, 1)
        self.assertEqual(roles, ["host", "clientA"])
        self.assertIn("forced stop failed", output)

    def test_restart_just_before_the_end_is_waited_for(self):
        def report_comes(log, finished, report):
            if not log.read_text().endswith(finished + report):
                log.write_text(log.read_text() + report)
        result, _, output = self.scenario(cut=report_comes)
        self.assertEqual(result, 0, output)

    def test_restart_while_stopping_does_not_count(self):
        def report_then_restart(log, finished, report):
            # First poll: the report comes. Later (games being stopped): one more restart, without a report.
            log.write_text(log.read_text() + (finished if log.read_text().endswith(report) else report))
        result, _, output = self.scenario(cut=report_then_restart)
        self.assertEqual(result, 0, output)

    def test_round_that_never_reports_still_fails(self):
        result, _, output = self.scenario(cut=lambda *_: None)
        self.assertEqual(result, 1)
        self.assertIn("client missing playable depot", output)

    def test_wrong_map_after_restart(self):
        result, _, output = self.scenario(wrong_map=True)
        self.assertEqual(result, 1)
        self.assertIn("client missing playable depot", output)

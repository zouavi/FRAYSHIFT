"""Portable acceptance tests for the packaged career-XP runner."""
import contextlib
import io
import re
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

import packaged_kill_xp_test as runner


class PackagedXPTest(unittest.TestCase):
    def scenario(self, client_marker):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            exe = root / "fps/Binaries/Win64/fps.exe"
            exe.parent.mkdir(parents=True)
            exe.touch()
            clock = 0

            def sleep(seconds):
                nonlocal clock
                clock += seconds

            def launch(command):
                path = Path(re.search(r'-abslog="([^"]+)"', command)[1])
                host = "127.0.0.1" not in command
                page = "rixe.test.datapage: Niveau 1 : 110 XP, encore 890 pour le suivant. career kills=1 xp=110 matches=1 wins=0\n"
                closed = "rixe.test.datapage: closed\n"
                if host or client_marker == "after":
                    page += closed
                elif client_marker == "before":
                    page = closed + page
                path.write_text("listening on port 7777\n"
                                "rixe.test.aim: started\n"
                                "rixe.test.aim: target=bot clicks=1 server kills=1 career kills=1 xp=10\n"
                                + page, encoding="utf-8")
                (path.parent / "Career.txt").write_text(
                    "c\tkills\t1\nc\txp\t110\nc\tmatches_played\t1\nc\twins\t0\n", encoding="utf-8")
                (path.parent / "datapage.png").touch()
                return Mock(pid=1 if host else 2, returncode=1, **{"poll.return_value": None})

            args = ["runner", "--build", str(root), "--timeout", "6"]
            output = io.StringIO()
            with (patch.object(sys, "argv", args), patch.object(runner.tempfile, "mkdtemp", return_value=root),
                  patch.object(runner.subprocess, "Popen", side_effect=launch),
                  patch.object(runner.subprocess, "run", return_value=Mock(stdout=b"")),
                  patch.object(runner.time, "monotonic", lambda: clock),
                  patch.object(runner.time, "sleep", sleep), contextlib.redirect_stdout(output)):
                return runner.main(), output.getvalue()

    def test_complete_run_passes(self):
        code, output = self.scenario("after")
        self.assertEqual(code, 0)
        self.assertIn("PASSED", output)

    def test_timeout_without_client_close_cannot_pass(self):
        code, output = self.scenario("missing")
        self.assertEqual(code, 1)
        self.assertIn("data_pages_finished_in_time=False", output)

    def test_close_before_page_cannot_pass(self):
        code, output = self.scenario("before")
        self.assertEqual(code, 1)
        self.assertIn("data_pages_finished_in_time=False", output)


if __name__ == "__main__":
    unittest.main()

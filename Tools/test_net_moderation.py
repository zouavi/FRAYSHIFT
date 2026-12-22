"""Regression tests for isolated, packaged moderation sessions."""
import io
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import Mock, patch

import net_moderation_test as moderation


class ModerationTest(unittest.TestCase):
    def test_exit_during_report_read_invalidates_step(self):
        host = Mock()
        host.poll.side_effect = [None, 1]
        self.assertFalse(moderation.wait_for(lambda: True, 5, host))

    def test_shutdown_timeout_must_be_positive(self):
        with tempfile.TemporaryDirectory() as tmp:
            game = Path(tmp) / "fps/Binaries/Win64/fps.exe"
            game.parent.mkdir(parents=True)
            game.touch()
            with (patch.object(sys, "argv", ["test", "--build", tmp, "--shutdown-timeout", "0"]),
                  patch("sys.stderr", io.StringIO()), self.assertRaises(SystemExit) as error):
                moderation.main()
            self.assertEqual(error.exception.code, 2)

    def test_only_reports_after_the_last_refusal_count(self):
        with tempfile.TemporaryDirectory() as tmp:
            log = Path(tmp) / "host.log"
            report = "Report: players=2 [Host:pawn:team0 Bob1:pawn:team1]\n"
            for content in (report, "refused\n" + report + "refused\n"):
                log.write_text(content)
                self.assertEqual(moderation.last_names(log, after="refused"), set())
            log.write_text("refused\n" + report)
            self.assertEqual(moderation.last_names(log, after="refused"), {"Host", "Bob1"})

    def test_packaged_and_editor_launch_in_fresh_profiles(self):
        with tempfile.TemporaryDirectory(prefix="moderation evidence ") as tmp:
            root = Path(tmp)
            game = root / "fps/Binaries/Win64/fps.exe"
            game.parent.mkdir(parents=True)
            game.touch()
            editor = root / "UnrealEditor.exe"
            editor.touch()
            old = root / "moderation_admin/ServerBans.txt"
            old.parent.mkdir()
            old.write_text("previous evidence")
            profiles = set()
            admins = set()
            for option, source, binary in (("--build", root, game), ("--editor", editor, editor)):
                argv = ["test", option, str(source), "--logs", tmp]
                if binary == game:
                    argv.extend(["--map", "depot"])
                proc = Mock()
                proc.poll.return_value = 1
                with (patch.object(sys, "argv", argv),
                      patch.object(moderation.subprocess, "Popen", return_value=proc) as launch,
                      patch.object(moderation.time, "sleep"), redirect_stdout(io.StringIO())):
                    self.assertEqual(moderation.main(), 1)
                launch.assert_called_once()
                args = launch.call_args.args[0]
                self.assertEqual(args[0], str(binary))
                self.assertEqual("-game" in args, binary == editor)
                self.assertIn(moderation.MAPS["depot" if binary == game else "arena"] + "?listen", args)
                profiles.add(next(a for a in args if a.startswith("-UserDir=")))
                admins.add(next(a for a in args if a.startswith("-RixeAdminDir=")))
            self.assertEqual(len(profiles), 2)
            self.assertEqual(len(admins), 2)
            self.assertEqual(old.read_text(), "previous evidence")

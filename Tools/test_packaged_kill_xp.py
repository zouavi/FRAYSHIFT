"""Portable acceptance tests for the packaged career-XP runner."""
import contextlib
import io
import json
import re
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

import packaged_kill_xp_test as runner
from test_career_file import career_bytes


NAME = "RIXE-Statistiques-20261223-120000"
VALUES = {"matches_played": 1, "wins": 0, "kills": 1, "xp": 110, "level": 1}


def write_export(folder, in_csv, in_json):
    rows = "".join(f"team_deathmatch,{k},{v},unit,available,origin,definition\r\n" for k, v in in_csv.items())
    # The Gun Game rows have the same field names and must not be read as the team ones.
    (folder / f"{NAME}.csv").write_bytes(("\ufeffmode,field,value,unit,status,origin,definition\r\n"
                                          "export,format_version,1,,available,,\r\n" + rows
                                          + "gun_game,kills,,kills,unavailable,origin,definition\r\n").encode())
    statistics = [{"mode": "team_deathmatch", "field": k, "value": v} for k, v in in_json.items()]
    statistics.append({"mode": "gun_game", "field": "kills", "value": None})
    (folder / f"{NAME}.json").write_text(json.dumps({"statistics": statistics}), encoding="utf-8")


class PackagedXPTest(unittest.TestCase):
    def scenario(self, client_marker, clicked=1, in_csv=VALUES, in_json=VALUES, parties=0, named=True):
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
                done = f" Statistiques export\u00e9es : {NAME}.csv et {NAME}.json. Ces fichiers ne sont pas chiffr\u00e9s."
                done += f" Parties de l'historique : {NAME}-parties.csv (1)." if parties and named else ""
                closed = (f"rixe.test.datapage: export folder=1 clicked={clicked}\n"
                          f"rixe.test.datapage: export says:{done if clicked else ''}\n"
                          "rixe.test.datapage: closed\n")
                if clicked:
                    write_export(runner.export_folder(path.parent), in_csv, in_json)
                    if parties:
                        # The columns of the history are others: they must not be read as statistics.
                        (runner.export_folder(path.parent) / f"{NAME}-parties.csv").write_text(
                            "ended_at_utc,game_version,mode,kills\n20261225,0.1,team_deathmatch,9\n", encoding="utf-8")
                if host or client_marker == "after":
                    page += closed
                elif client_marker == "before":
                    page = closed + page
                path.write_text("listening on port 7777\n"
                                "rixe.test.aim: started\n"
                                "rixe.test.aim: target=bot clicks=1 server kills=1 career kills=1 xp=10\n"
                                + page, encoding="utf-8")
                (path.parent / "Career.txt").write_bytes(
                    career_bytes({"kills": 1, "xp": 110, "matches_played": 1, "wins": 0}))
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

    def test_match_history_file_is_accepted_only_when_named(self):
        self.assertEqual(self.scenario("after", parties=1)[0], 0)
        self.assertEqual(self.failed_checks(parties=1, named=False), {"export_said"})

    def test_timeout_without_client_close_cannot_pass(self):
        code, output = self.scenario("missing")
        self.assertEqual(code, 1)
        self.assertIn("data_pages_finished_in_time=False", output)

    def test_close_before_page_cannot_pass(self):
        code, output = self.scenario("before")
        self.assertEqual(code, 1)
        self.assertIn("data_pages_finished_in_time=False", output)

    def failed_checks(self, **changes):
        code, output = self.scenario("after", **changes)
        self.assertEqual(code, 1)
        return set(re.findall(r"client_(export_\w+)=False", output))

    def test_export_without_a_click_cannot_pass(self):
        self.assertEqual(self.failed_checks(clicked=0), {
            "export_clicked", "export_said", "export_same_in_both", "export_values", "export_xp_formula"})

    def test_export_files_must_agree(self):
        self.assertEqual(self.failed_checks(in_json=VALUES | {"kills": 2}), {"export_same_in_both"})

    def test_export_must_hold_the_career(self):
        fewer = VALUES | {"kills": 0, "xp": 100}
        self.assertEqual(self.failed_checks(in_csv=fewer, in_json=fewer), {"export_values"})
        more = VALUES | {"kills": 3, "xp": 130}
        self.assertEqual(self.failed_checks(in_csv=more, in_json=more), {"export_values"})

    def test_export_with_a_missing_value_cannot_pass(self):
        self.assertEqual(self.failed_checks(in_csv=VALUES | {"wins": ""}, in_json=VALUES | {"wins": None}),
                         {"export_values", "export_xp_formula"})


if __name__ == "__main__":
    unittest.main()

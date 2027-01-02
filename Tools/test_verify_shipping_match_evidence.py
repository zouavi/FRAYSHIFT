"""SYNTHETIC tests of verify_shipping_match_evidence.py: every profile, session and ZIP is made here, none comes from a
game, and the limits of the rules below are invented. They say nothing about J08.

  python -B -m unittest -v test_verify_shipping_match_evidence      (from Tools)
"""
import contextlib
import copy
import io
import json
import tempfile
import unittest
from unittest import mock
import zipfile
from pathlib import Path

import verify_shipping_match_evidence as tool
from test_career_file import career_bytes
from test_match_evidence_core import matches_file

COMMIT = "a" * 40
DOM = {"host": "m 20270101120130 1.0.0 d Lvl_ArenaShooter 0 w 1 2 0 102 600 2 8 h 1 0 8 0",
       "guest": "m 20270101120131 1.0.0 d Lvl_ArenaShooter 1 l 0 3 0 0 599 2 8 j 0 0 0 0"}
TEAM = {"host": "m 20270101122000 1.0.0 t Lvl_Synthetic 1 l 2 3 1 250 420 2 8 h",
        "guest": "m 20270101122001 1.0.0 t Lvl_Synthetic 0 w 4 1 0 400 420 2 8 j"}
CAREER_1 = {"host": {"xp": 160, "dom_matches_played": 1, "dom_wins": 1, "dom_kills": 1, "dom_deaths": 2, "dom_contribution": 102,
                     "dom_captures": 1, "dom_control_ticks": 8},
            "guest": {"xp": 100, "dom_matches_played": 1, "dom_losses": 1, "dom_deaths": 3}}
CAREER_2 = {"host": CAREER_1["host"] | {"xp": 280, "matches_played": 1, "losses": 1, "kills": 2, "deaths": 3, "assists": 1,
                                        "contribution": 250},
            "guest": CAREER_1["guest"] | {"xp": 290, "matches_played": 1, "wins": 1, "kills": 4, "deaths": 1, "contribution": 400}}


class Evidence(unittest.TestCase):
    """A complete synthetic evidence folder; each test damages it."""

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name)
        self.root = self.base / "evidence"
        self.zip = self.base / "game.zip"
        with zipfile.ZipFile(self.zip, "w") as archive:
            archive.writestr("fps.exe", b"synthetic")
            archive.writestr("fps/Binaries/Win64/fps-Win64-Shipping.exe", b"synthetic Shipping layout only")
            archive.writestr("fps/Content/Paks/a.pak", b"content")
            archive.writestr("Engine/Extras/Redist/en-us/vc_redist.x64.exe", b"synthetic runtime")
            archive.writestr("licences/third-party/INDEX.txt", b"synthetic licences")
        self.digest = tool.sha256(self.zip)
        self.runtime_mode = "bundled"
        for role in tool.ROLES:
            (self.root / role / "0-before").mkdir(parents=True)
            for stage in ("1-match", "1-restart"):
                self.profile(role, stage, [DOM[role]], CAREER_1[role])
            for stage in ("2-match", "2-restart"):
                self.profile(role, stage, [DOM[role], TEAM[role]], CAREER_2[role])
        self.session = tool.template()
        self.session["candidate"] = {"commit": COMMIT, "game_zip_sha256": self.digest, "game_version": "1.0.0"}
        self.session["topology"] = "one_pc"
        self.session["observed"] = dict.fromkeys(tool.OBSERVED, True)
        seen = {"warmup_seconds": 8.2, "observed": dict.fromkeys(tool.MATCH_OBSERVED, True), "time_limit_seconds": 600}
        self.session["matches"][0] |= copy.deepcopy(seen) | {
            "mode": "d", "map": "Lvl_ArenaShooter", "score_red_blue": [20, 11], "score_limit": 200, "ended_by": "time_limit",
            "play_seconds": 601.5, "started_utc": "2027-01-01T11:50:00Z", "left_utc": "2027-01-01T12:03:00Z"}
        self.session["matches"][1] |= copy.deepcopy(seen) | {
            "mode": "t", "map": "Lvl_Synthetic", "score_red_blue": [40, 31], "score_limit": 40, "ended_by": "score_limit",
            "play_seconds": 421, "started_utc": "2027-01-01T12:10:00Z", "left_utc": "2027-01-01T12:22:00Z"}

    def profile(self, role, stage, rows, counters):
        folder = self.root / role / stage
        folder.mkdir(parents=True, exist_ok=True)
        (folder / "Matches.txt").write_bytes(matches_file(*rows))
        (folder / "Career.txt").write_bytes(career_bytes(counters))

    def run_tool(self, *arguments):
        """(exit code, standard output, errors)."""
        out, errors = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(errors):
            code = tool.main([str(a) for a in arguments])
        return code, out.getvalue(), errors.getvalue()

    def verify(self, runtime_mode=None):
        (self.root / "session.json").write_text(json.dumps(self.session), encoding="utf-8")
        return self.run_tool("evidence", self.root, "--zip", self.zip, "--zip-sha256", self.digest,
                             "--runtime-installer", runtime_mode or self.runtime_mode, "--commit", COMMIT)

    def failed(self):
        code, out, _ = self.verify()
        names = {line.split()[2] for line in out.splitlines() if line.startswith("FAIL")}
        self.assertEqual(code, 1 if names else 0)
        return names


class Accepted(Evidence):
    def test_complete_and_never_a_certificate(self):
        code, out, _ = self.verify()
        self.assertEqual((code, [line for line in out.splitlines() if line.startswith("FAIL")]), (0, []))
        self.assertIn("This is not J08", out)
        self.assertNotIn(str(self.base), out)

    def test_changes_nothing(self):
        self.verify()
        content = lambda: {p: p.read_bytes() for p in self.base.rglob("*") if p.is_file()}  # noqa: E731
        before = content()
        self.verify()
        self.assertEqual(content(), before)

    def test_two_clocks_only_with_two_pcs(self):
        late = TEAM["guest"].replace("20270101122001", "20270101122040")
        for stage in ("2-match", "2-restart"):
            self.profile("guest", stage, [DOM["guest"], late], CAREER_2["guest"])
        self.assertEqual(self.failed(), {"match2_same_end"})
        self.session["topology"] = "two_pcs_same_network"
        self.assertEqual(self.failed(), set())


class RefusedFiles(Evidence):
    def test_profile_not_fresh(self):
        self.profile("host", "0-before", [DOM["host"]], CAREER_1["host"])
        self.assertLessEqual({"host_fresh_profile", "match1_host_one_new_row"}, self.failed())

    def test_missing_before_folder(self):
        (self.root / "guest" / "0-before").rmdir()
        self.assertIn("guest_fresh_profile", self.failed())

    def test_damaged_or_missing_save(self):
        file = self.root / "guest" / "2-match" / "Career.txt"
        file.write_bytes(file.read_bytes().replace(b"290", b"999"))
        self.assertIn("guest_2-match_readable", self.failed())
        file.unlink()
        self.assertIn("guest_2-match_readable", self.failed())

    def test_restart_changes_the_profile(self):
        self.profile("host", "2-restart", [DOM["host"], TEAM["host"], TEAM["host"]], CAREER_2["host"])
        self.assertEqual(self.failed(), {"match2_host_unchanged_by_restart"})
        self.profile("host", "2-restart", [DOM["host"], TEAM["host"]], CAREER_2["host"] | {"xp": 281})
        self.assertEqual(self.failed(), {"match2_host_unchanged_by_restart"})

    def test_wrong_career(self):
        for change, name in (({"xp": 281}, "match2_host_team_xp"), ({"kills": 3}, "match2_host_team_counters"),
                             ({"dom_kills": 2}, "match2_host_team_other_modes_unchanged")):
            for stage in ("2-match", "2-restart"):
                self.profile("host", stage, [DOM["host"], TEAM["host"]], CAREER_2["host"] | change)
            self.assertEqual(self.failed(), {name})

    def test_host_alone(self):
        alone = TEAM["host"].replace(" 420 2 8 h", " 420 1 9 h")
        for stage in ("2-match", "2-restart"):
            self.profile("host", stage, [DOM["host"], alone], CAREER_2["host"])
        self.assertEqual(self.failed(), {"match2_host_role_and_two_humans", "match2_same_version_and_bots"})

    def test_same_team_rejected(self):
        row = TEAM["guest"].replace("Lvl_Synthetic 0 w", "Lvl_Synthetic 1 l")
        career = CAREER_2["guest"] | {"wins": 0, "losses": 1, "xp": 240}
        for stage in ("2-match", "2-restart"):
            self.profile("guest", stage, [DOM["guest"], row], career)
        self.assertIn("match2_opposite_sides", self.failed())

    def test_unexpected_file_not_read(self):
        (self.root / "host" / "unknown.txt").write_bytes(b"not a profile")
        with mock.patch.object(tool, "read_profile", side_effect=AssertionError("must not read")):
            self.assertIn("only_expected_files", self.failed())

    def test_guest_profile_is_a_copy_of_the_host(self):
        for stage in ("2-match", "2-restart"):
            self.profile("guest", stage, [DOM["guest"], TEAM["host"]], CAREER_2["host"])
        self.assertIn("match2_guest_role_and_two_humans", self.failed())

    def test_private_file_refused_without_its_name(self):
        (self.root / "host" / "rixe_code.txt").write_text("synthetic", encoding="utf-8")
        _, out, _ = self.verify()
        self.assertEqual(self.failed(), {"only_expected_files"})
        self.assertNotIn("rixe_code", out)


class RefusedSession(Evidence):
    def test_cross_checks(self):
        both = lambda name: {f"match1_{role}_{name}" for role in tool.ROLES}  # noqa: E731
        good = copy.deepcopy(self.session)
        for change, names in (({"map": "Lvl_Other"}, both("mode_and_map")),
                              ({"mode": "t"}, both("mode_and_map")),
                              ({"score_red_blue": [11, 20]}, both("result_follows_score")),
                              ({"time_limit_seconds": 900}, both("normal_duration")),
                              ({"play_seconds": 480}, both("stopwatch")),
                              ({"warmup_seconds": 3}, {"match1_warmup_8_seconds"}),
                              ({"ended_by": "score_limit"}, {"match1_score_agrees_with_end"}),
                              ({"left_utc": "2027-01-01T11:55:00Z"}, both("ended_in_session") | {"match1_session_duration"}),
                              ({"left_utc": "2027-01-01T12:11:00Z"}, {"sessions_in_order"})):
            self.session = copy.deepcopy(good)
            self.session["matches"][0] |= change
            self.assertEqual(self.failed(), names, change)

    def test_one_map(self):
        self.session["matches"][1]["map"] = "Lvl_ArenaShooter"
        self.assertIn("two_maps", self.failed())

    def test_every_observation_is_needed(self):
        for name in tool.OBSERVED:
            self.session["observed"][name] = False
            self.assertEqual(self.failed(), {name})
            self.session["observed"][name] = True
        for name in tool.MATCH_OBSERVED:
            self.session["matches"][1]["observed"][name] = "yes"
            self.assertEqual(self.failed(), {f"match2_{name}"})
            self.session["matches"][1]["observed"][name] = True

    def test_other_candidate(self):
        for key, value, name in (("commit", "b" * 40, "session_names_this_commit"), ("game_version", "0.9", "one_game_version"),
                                 ("game_zip_sha256", "b" * 64, "session_names_this_zip")):
            good = self.session["candidate"][key]
            self.session["candidate"][key] = value
            self.assertEqual(self.failed(), {name})
            self.session["candidate"][key] = good

    def test_unusable_session(self):
        good = copy.deepcopy(self.session)
        self.session = tool.template()
        self.assertEqual(self.verify()[0], 2)
        for change in ({"note": "free text"}, {"topology": "lan"}, {"schema": True}, {"matches": good["matches"][:1]}):
            self.session = copy.deepcopy(good) | change
            self.assertEqual(self.verify()[0], 2, change)
        for change in ({"mode": "g"}, {"play_seconds": float("inf")}, {"play_seconds": True}, {"started_utc": "yesterday"}, {"score_red_blue": [1, -1]}):
            self.session = copy.deepcopy(good)
            self.session["matches"][0] |= change
            self.assertEqual(self.verify()[0], 2, change)


class Candidate(Evidence):
    def copy_check(self, runtime_mode=None):
        return self.run_tool("copy", self.base / "copy", "--zip", self.zip, "--zip-sha256", self.digest,
                             "--runtime-installer", runtime_mode or self.runtime_mode)[0]

    def test_explicit_separate_game_layout(self):
        # The exact test fixture only, not a real archive.
        with zipfile.ZipFile(self.zip) as source:
            entries = [(member, source.read(member)) for member in source.namelist()
                       if not member.endswith("vc_redist.x64.exe")]
        with zipfile.ZipFile(self.zip, "w") as archive:
            for name, data in entries:
                archive.writestr(name, data)
        self.digest = tool.sha256(self.zip)
        self.session["candidate"]["game_zip_sha256"] = self.digest
        self.runtime_mode = "separate"
        with zipfile.ZipFile(self.zip) as archive:
            archive.extractall(self.base / "copy")
        self.assertEqual(self.copy_check(), 0)
        code, out, _ = self.verify()
        self.assertEqual(code, 0)
        self.assertIn("runtime installer layout: separate", out)
        self.assertIn("This is not J08", out)
        self.assertEqual(self.copy_check("bundled"), 2)
        self.assertEqual(self.verify("bundled")[0], 2)

    def test_bundled_game_cannot_masquerade_as_separate(self):
        with zipfile.ZipFile(self.zip) as archive:
            archive.extractall(self.base / "copy")
        self.assertEqual(self.copy_check("separate"), 2)
        self.assertEqual(self.verify("separate")[0], 2)

    def test_runtime_mode_is_mandatory(self):
        for command, folder, extra in (("copy", self.base / "copy", ()),
                                        ("evidence", self.root, ("--commit", COMMIT))):
            with self.subTest(command=command), self.assertRaises(SystemExit) as exc:
                self.run_tool(command, folder, "--zip", self.zip, "--zip-sha256", self.digest, *extra)
            self.assertEqual(exc.exception.code, 2)

    def test_copy(self):
        folder = self.base / "copy"
        with zipfile.ZipFile(self.zip) as archive:
            archive.extractall(folder)
        self.assertEqual(self.copy_check(), 0)
        (folder / "added.dll").write_bytes(b"x")
        self.assertEqual(self.copy_check(), 1)
        (folder / "added.dll").unlink()
        (folder / "fps.exe").write_bytes(b"Synthetic")  # same size
        self.assertEqual(self.copy_check(), 1)
        (folder / "fps.exe").unlink()
        self.assertEqual(self.copy_check(), 1)

    def test_zip_windows_traversal_refused(self):
        folder = self.base / "copy"
        folder.mkdir()
        with zipfile.ZipFile(self.zip, "w") as archive:
            archive.writestr("fps.exe", b"synthetic")
            archive.writestr("..\\outside.txt", b"never read")
        self.digest = tool.sha256(self.zip)
        self.assertEqual(self.copy_check(), 2)

    def test_reparse_refused(self):
        folder = self.base / "copy"
        folder.mkdir()
        original = Path.lstat
        from types import SimpleNamespace
        def fake_stat(item, *args, **kwargs):
            if item == folder:
                return SimpleNamespace(st_mode=0o040000, st_file_attributes=0x400)
            return original(item, *args, **kwargs)
        with mock.patch.object(Path, "lstat", fake_stat):
            self.assertEqual(self.copy_check(), 2)

    def test_other_or_unreadable_zip(self):
        self.zip.write_bytes(b"not the candidate")
        self.assertEqual(self.verify()[0], 1)
        self.zip.unlink()
        code, out, errors = self.verify()
        self.assertEqual(code, 2)
        self.assertNotIn(str(self.base), out + errors)

    def test_short_commit_refused(self):
        with self.assertRaises(SystemExit):
            self.run_tool("evidence", self.root, "--zip", self.zip, "--zip-sha256", self.digest,
                          "--runtime-installer", self.runtime_mode, "--commit", "f72e2d2")


if __name__ == "__main__":
    unittest.main()

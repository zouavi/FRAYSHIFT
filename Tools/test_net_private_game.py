"""Portable checks of the packaged private-session evidence."""
import tempfile
import unittest
from pathlib import Path

import net_private_game_test as runner


class PrivateSessionTest(unittest.TestCase):
    report = "Report: players=2 [Joueur24:pawn:team0 Joueur77:nopawn:team1]\n"
    board = "Scoreboard (host, red 1, blue 2): [R Joueur24 K1 D0 local] [B Joueur77 K0 D1]\n"
    guest = board.replace("host", "client").replace("D0 local", "D0").replace("D1]", "D1 local]")
    host = report + runner.REVOKE + "\n" + runner.DENIED + "\n" + report + board

    def test_existing_guest_keeps_alias_after_revocation(self):
        self.assertTrue(runner.retained_aliases(self.host, self.guest))

    def test_missing_or_out_of_order_evidence(self):
        for log in (self.host.replace(runner.REVOKE, ""), self.host.replace(runner.DENIED, ""),
                    self.host.replace(self.report + self.board, self.board), self.host.replace(self.board, ""),
                    self.host.replace(self.report, "", 1), runner.DENIED + self.report + runner.REVOKE + self.report):
            with self.subTest(log=log):
                self.assertFalse(runner.retained_aliases(log, self.guest))

    def test_changed_duplicate_or_identifying_names(self):
        self.assertFalse(runner.retained_aliases(self.host, self.guest.replace("Joueur77", "Joueur78")))
        for name in ("LocalGuestOnly", "Joueur24"):
            self.assertFalse(runner.retained_aliases(self.host.replace("Joueur77", name),
                                                     self.guest.replace("Joueur77", name)))

    def test_local_profiles_must_exist_and_remain_private(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            logs = {"address": "", "revoked": ""}
            for role, name in runner.NAMES.items():
                logs[role] = f"Votre pseudonyme : {name}"
                profile = root / role / "Saved/RixeLocal"
                profile.mkdir(parents=True)
                (profile / "Profile.txt").write_text(("a" if role == "host" else "b") * 32, encoding="utf-8")
            self.assertTrue(runner.private_profiles(root, logs))
            for role, leaked in (("code", "A" * 32), ("host", "localguestonly"), ("revoked", "b" * 32)):
                self.assertFalse(runner.private_profiles(root, {**logs, role: logs[role] + leaked}))
            self.assertFalse(runner.private_profiles(root, {**logs, "code": ""}))
            (root / "host/Saved/RixeLocal/Profile.txt").write_text("", encoding="utf-8")
            self.assertFalse(runner.private_profiles(root, logs))

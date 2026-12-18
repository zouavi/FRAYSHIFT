import unittest

from match_rules_test import check_last_weapon_win


class LastWeaponWinTests(unittest.TestCase):
    kill = "LogRixeGunGame: Player One killed Player Two with the last weapon: match won.\n"
    win = "LogRixeGunGameDirector: Gun Game over: Player One wins.\n"

    def accepted(self, log):
        checks = {}
        check_last_weapon_win(log, checks)
        return checks["last_weapon_decided_first_match"]

    def test_confirmed_win(self):
        self.assertTrue(self.accepted(self.kill + self.win))

    def test_timeout_and_wrong_winner_are_rejected(self):
        self.assertFalse(self.accepted("Gun Game time up: winners Player One.\n" + self.win))
        self.assertFalse(self.accepted(self.kill + self.win.replace("One", "Three")))
        self.assertFalse(self.accepted(self.kill + "Gun Game time up: winners Player One.\n" + self.win))

    def test_draw_and_missing_outcome_are_rejected(self):
        self.assertFalse(self.accepted(self.kill + "Gun Game over: draw (Player One, Player Two).\n"))
        self.assertFalse(self.accepted(self.kill))

    def test_second_round_cannot_rescue_first(self):
        self.assertFalse(self.accepted(self.win + "ProcessServerTravel\n" + self.kill + self.win))


if __name__ == "__main__":
    unittest.main()

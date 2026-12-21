"""First-match evidence for Gun Game renames and last-weapon wins."""
import unittest

from match_rules_test import last_board, last_weapon_win, live_rename


class FinalWeaponTest(unittest.TestCase):
    steps = ["AR", "Pistol"]
    death = "Gun Game death: Bob by Alice with Pistol, counted 1; killer step 2, victim step 1, match over.\n"
    result = "Gun Game over: Alice wins."

    def test_decisive_kill(self):
        self.assertTrue(last_weapon_win(self.death + self.result, self.steps))

    def test_wrong_credit_or_missing_kill(self):
        for death in ("", self.death.replace("counted 1", "counted 0"), self.death.replace("Pistol", "AR"),
                      self.death.replace("step 2", "step 1"), self.death.replace(", match over", "")):
            self.assertFalse(last_weapon_win(death + self.result, self.steps))
        self.assertFalse(last_weapon_win(self.death + "Gun Game over: Bob wins.", self.steps))

    def test_timeout_and_next_round_do_not_count(self):
        for prefix in ("Gun Game time up: winners Alice.\n", "ProcessServerTravel\n", "Gun Game over: draw.\n"):
            self.assertFalse(last_weapon_win(prefix + self.death + self.result, self.steps))


class RenameTest(unittest.TestCase):
    change = "Gun Game rename: Alice -> Nova1, step 2."
    old = "[F Alice K1 D0 local]"
    new = "[F Nova1 K1 D0 local]"

    def test_server_and_local_row_agree(self):
        self.assertTrue(live_rename(self.change, self.old + self.new))

    def test_another_players_row_does_not_count(self):
        self.assertFalse(live_rename(self.change, self.old + "[F Nova1 K1 D0]"))
        self.assertFalse(live_rename(self.change, "[F Bob K1 D0 local]" + self.new))

    def test_next_match_does_not_count(self):
        self.assertFalse(live_rename("Gun Game over: draw.\n" + self.change, self.old + self.new))
        self.assertFalse(live_rename(self.change, self.old + "----SeamlessTravel finished" + self.new))

    def test_missing_server_state(self):
        self.assertFalse(live_rename("", self.old + self.new))
        self.assertFalse(live_rename(self.change.replace("step 2", "step 0"), self.old + self.new))


class LastBoardTest(unittest.TestCase):
    board = "Scoreboard (client, red 17, blue 21): [F Alice K0 D0 local] [F Bob K0 D1]\n"
    between_maps = "Scoreboard (client, red -1, blue -1):\n"

    def test_a_line_between_two_maps_is_not_a_board(self):
        expected = (17, 21, [("F", "Alice", "0", "0"), ("F", "Bob", "0", "1")])
        self.assertEqual(last_board(self.board + self.between_maps, "client"), expected)
        self.assertIsNone(last_board(self.between_maps, "client"))

    def test_an_empty_board_during_a_match_still_counts(self):
        empty = "Scoreboard (client, red 17, blue 21):\n"
        self.assertEqual(last_board(self.board + empty, "client"), (17, 21, []))

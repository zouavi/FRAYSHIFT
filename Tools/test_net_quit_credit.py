"""Portable coverage of the verdicts of net_quit_credit_test.py."""
import unittest

import net_quit_credit_test as runner

HIT = "rixe.test.hurt Quitter1: 10 from Bot_2 (team 1)\n"
QUIT = "Quit of Quitter1 credited to Bot_2 (hit 3.0 s before, silent for 0.0 s).\n"
DEATH = "LogRixeScore: Death of Host (team 0) by Bot_2 (team 1): outcome 0.\n"


def board(red, blue, kills, deaths=0):
    return f"Scoreboard (host, red {red}, blue {blue}): [R Quitter1 K0 D{deaths}] [B Bot_2 K{kills} D0]\n"


class QuitCredit(unittest.TestCase):
    def test_kill_given(self):
        self.assertTrue(runner.kill_given(HIT + board(0, 0, 0) + QUIT + board(0, 1, 1), "Quitter1"))
        self.assertTrue(runner.kill_given(HIT + board(0, 0, 0) + DEATH + QUIT + board(0, 2, 2), "Quitter1"))

    def test_kill_not_given(self):
        self.assertFalse(runner.kill_given(HIT + board(0, 0, 0) + QUIT + board(0, 1, 0), "Quitter1"))
        self.assertFalse(runner.kill_given(HIT + board(0, 0, 0) + DEATH + QUIT + board(0, 1, 1), "Quitter1"))
        self.assertFalse(runner.kill_given(HIT + board(0, 0, 0) + board(0, 1, 1), "Quitter1"))
        self.assertFalse(runner.kill_given(HIT + board(0, 0, 0) + QUIT, "Quitter1"))

    def test_quit_line(self):
        self.assertIsNotNone(runner.quit_of(HIT + QUIT, "Quitter1"))
        self.assertIsNone(runner.quit_of(QUIT + HIT, "Quitter1"))
        self.assertIsNone(runner.quit_of(HIT + QUIT + QUIT, "Quitter1"))
        self.assertIsNone(runner.quit_of(HIT + QUIT.replace("Bot_2", "Bot_3"), "Quitter1"))
        self.assertIsNone(runner.quit_of(HIT + QUIT.replace("3.0", "5.4"), "Quitter1"))

    def test_no_death(self):
        self.assertTrue(runner.no_death(board(0, 0, 0), "Quitter1"))
        self.assertFalse(runner.no_death(board(0, 0, 0) + board(0, 1, 1, deaths=1), "Quitter1"))
        self.assertFalse(runner.no_death("", "Quitter1"))

    def test_team_points(self):
        self.assertTrue(runner.team_points(HIT + QUIT + board(0, 1, 1)))
        self.assertTrue(runner.team_points(HIT + DEATH + QUIT + board(0, 2, 2)))
        self.assertTrue(runner.team_points(DEATH.replace("outcome 0", "outcome 3") + board(0, 0, 0)))
        self.assertFalse(runner.team_points(HIT + QUIT + board(0, 0, 1)))
        self.assertFalse(runner.team_points(HIT + QUIT + board(0, 2, 1)))
        self.assertFalse(runner.team_points(QUIT + board(0, 1, 1)))
        self.assertFalse(runner.team_points(""))


if __name__ == "__main__":
    unittest.main()

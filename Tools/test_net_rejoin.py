"""Portable coverage of the verdicts of net_rejoin_test.py."""
import unittest

import net_rejoin_test as runner

GONE = "Rejoin: Drop1 dropped out (team 1, 2/5), place kept for 90 s.\n"
BACK = "Rejoin: Drop1 is back after 14 s (same match, team 1 kept, 2/5).\n"
LOST = runner.LOST + "\n"
RETURN = "Rejoin: attempt 1.\nRejoin: back in the match after 1 attempts.\n"
END = "Rejoin: attempt 1.\nRejoin: given up after 3 attempts.\n"


def board(side, kills=2, deaths=5, name="Drop1"):
    return f"Scoreboard ({side}, red 3, blue 4): [B {name} K{kills} D{deaths}]\n"


class RejoinVerdicts(unittest.TestCase):
    def verdict(self, back=BACK, gone=GONE, host_board=None, client=None):
        return runner.came_back(gone + back + (host_board or board("host")),
                                client or LOST + RETURN + board("client"))

    def test_same_place(self):
        self.assertTrue(self.verdict())
        self.assertTrue(self.verdict(host_board=board("host", 2, 6)))

    def test_boards_after_the_stay_are_ignored(self):
        empty = "Scoreboard (client, red 0, blue 0):\n"
        self.assertTrue(self.verdict(client=LOST + RETURN + board("client") + LOST + empty))
        self.assertFalse(self.verdict(client=LOST + RETURN + LOST + board("client")))

    def test_something_lost(self):
        self.assertFalse(self.verdict(back=BACK.replace("Drop1", "Joueur-1")))
        self.assertFalse(self.verdict(back=BACK.replace("team 1 kept", "team balanced")))
        self.assertFalse(self.verdict(back=BACK.replace("team 1 kept", "team 0 kept")))
        self.assertFalse(self.verdict(back=BACK.replace("same match", "new match")))
        self.assertFalse(self.verdict(back=BACK.replace("2/5", "0/0")))
        self.assertFalse(self.verdict(host_board=board("host", 0, 0)))
        self.assertFalse(self.verdict(host_board=board("host", name="Other")))

    def test_nothing_to_keep_proves_nothing(self):
        self.assertFalse(self.verdict(gone=GONE.replace("2/5", "0/0"), back=BACK.replace("2/5", "0/0")))

    def test_client_must_retry_by_itself(self):
        self.assertFalse(self.verdict(client=board("client")))
        self.assertFalse(self.verdict(client=LOST + board("client")))
        self.assertFalse(self.verdict(client=RETURN + LOST + board("client")))
        self.assertFalse(self.verdict(client=LOST + RETURN))

    def test_order(self):
        self.assertFalse(runner.came_back(BACK + GONE + board("host"), LOST + RETURN + board("client")))

    def test_remote_scored(self):
        line = "Scoreboard (host, red 3, blue 4): [R Host K{} D1 local] [B Joueur11 K{} D0]\n"
        self.assertTrue(runner.remote_scored(line.format(0, 1)))
        self.assertFalse(runner.remote_scored(line.format(3, 0)))
        self.assertFalse(runner.remote_scored(line.format(0, 1) + line.format(0, 0)))
        self.assertFalse(runner.remote_scored(""))

    def test_kick(self):
        host = "Removed Kicked1.\n"
        self.assertTrue(runner.kick_is_final(host + GONE, "LogNet: closed\n"))
        self.assertFalse(runner.kick_is_final(host + GONE.replace("Drop1", "Kicked1"), ""))
        refused = LOST + "Rejoin: attempt 1.\nRejoin: given up after 1 attempts.\n"
        self.assertTrue(runner.kick_is_final(host, refused))
        self.assertFalse(runner.kick_is_final(host, LOST))
        self.assertFalse(runner.kick_is_final(host, LOST + END))
        self.assertFalse(runner.kick_is_final(host, LOST + RETURN))
        self.assertFalse(runner.kick_is_final(host, refused + refused))
        self.assertFalse(runner.kick_is_final("", ""))

    def test_waited_for_answer(self):
        frozen = LOST + RETURN + LOST + "Rejoin: attempt 1.\n"
        back = "Rejoin: attempt 2.\nRejoin: back in the match after 2 attempts.\n"
        self.assertTrue(runner.waited_for_answer(frozen, frozen + back))
        self.assertFalse(runner.waited_for_answer(frozen, frozen))
        self.assertFalse(runner.waited_for_answer(LOST + RETURN, LOST + RETURN + back))
        self.assertFalse(runner.waited_for_answer(LOST + RETURN + LOST, LOST + RETURN + LOST + back))
        self.assertFalse(runner.waited_for_answer("", back))

    def test_kept_hosting(self):
        def modes(name, n=10):
            return f"Report: world=5 mode={name} map=X\n" * n
        moved = modes("client") + LOST + modes("alone") + "Rejoin: attempt 1.\n" + runner.MOVED + "\n"
        self.assertTrue(runner.kept_hosting(moved + modes("host")))
        self.assertFalse(runner.kept_hosting(moved + modes("host", 3)))
        self.assertFalse(runner.kept_hosting(moved + modes("host") + modes("alone", 1)))
        self.assertFalse(runner.kept_hosting(moved + modes("host") + modes("client", 1)))
        self.assertFalse(runner.kept_hosting(moved + "Rejoin: attempt 2.\n" + modes("host")))
        self.assertFalse(runner.kept_hosting(modes("host")))

    def test_gave_up(self):
        self.assertTrue(runner.gave_up(LOST + RETURN + LOST + END))
        self.assertFalse(runner.gave_up(LOST + RETURN + LOST))
        self.assertFalse(runner.gave_up(LOST + END))
        self.assertFalse(runner.gave_up(LOST + RETURN + END))
        self.assertTrue(runner.gave_up(LOST + RETURN + LOST + RETURN + LOST + END))
        self.assertFalse(runner.gave_up(LOST + RETURN + LOST + END + RETURN))


if __name__ == "__main__":
    unittest.main()

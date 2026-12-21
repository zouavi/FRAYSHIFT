"""Log rules of net_lobby_gungame_test.py: a lost mode, a reconnection or a win on time must not pass."""
import unittest

from match_rules_test import ladder
from net_lobby_gungame_test import DEPOT, evaluate

T = "rixe.test.lobby: "
LAST = ladder()[-1]
MATCH = (f"Gun Game on: {len(ladder())} steps.\n"
         "Match rules: Gun Game (free-for-all, no team score limit), time limit 40 s.\n"
         f"Gun Game death: Bob by Ana with {LAST}, counted 1; killer step {len(ladder())}, victim step 1, match over.\n"
         "Gun Game over: Ana wins.\n")
HOST = (f"{T}home, creating {DEPOT}?GunGame\nJoin succeeded: Bob\nJoin succeeded: Cy\n"
        f"{T}launch 1, gungame 1, 3 members\n{MATCH}{T}launch 2, gungame 1, 3 members\n{MATCH}"
        f"{T}2 matches done, going home\n{T}home, creating {DEPOT}\n{T}launch 3, gungame 0, 1 members\n"
        "Match rules: first team to 1000, time limit 40 s.\n")
GUEST = "Welcomed by server\n" + f"{T}in lobby, gungame 1, map {DEPOT}\n" * 3


class LobbyGunGameTest(unittest.TestCase):
    def failed(self, host=HOST, guest=GUEST, win=True):
        return {k for k, ok in evaluate({"host": host, "guest1": GUEST, "guest2": guest}, 2, win).items() if not ok}

    def test_full_run(self):
        self.assertEqual(self.failed(), set())

    def test_mode_lost_after_the_first_match(self):
        host = HOST.replace("launch 2, gungame 1", "launch 2, gungame 0")
        self.assertIn("launched_with_everyone", self.failed(host))
        self.assertIn("guests_see_the_mode", self.failed(guest=GUEST.replace("gungame 1", "gungame 0")))

    def test_reconnection(self):
        self.assertIn("one_connection_each", self.failed(guest=GUEST + "Welcomed by server\n"))

    def test_guest_not_back_after_the_last_match(self):
        guest = GUEST.rsplit(T, 1)[0]
        self.assertEqual(self.failed(guest=guest), {"guests_see_the_mode"})
        self.assertEqual(self.failed(guest=guest + "NetworkFailure: ConnectionLost\n"), {"guests_see_the_mode"})

    def test_director_running_in_the_lobby(self):
        host = HOST.replace(f"{T}launch 1,", f"Gun Game on: {len(ladder())} steps.\n{T}launch 1,")
        self.assertEqual(self.failed(host), {"gun_game_every_match"})

    def test_mode_leaks_into_the_team_match(self):
        self.assertIn("team_match_after", self.failed(HOST + "Gun Game on: 8 steps.\n"))

    def test_win_on_time_is_not_a_last_weapon_win(self):
        host = HOST.replace("Gun Game over: Ana wins.", "Gun Game time up: winners Ana.\nGun Game over: Ana wins.", 1)
        self.assertEqual(self.failed(host), {"won_with_the_last_weapon"})
        self.assertEqual(self.failed(host, win=False), set())

    def test_errors(self):
        self.assertIn("no_errors", self.failed(HOST + "Accessed None\n"))
        self.assertNotIn("no_errors", self.failed(guest=GUEST + "NetworkFailure: ConnectionLost\n"))
        dropped = GUEST.replace(T, "NetworkFailure: ConnectionLost\nAccessed None\n" + T, 2)
        self.assertEqual(self.failed(guest=dropped), {"no_errors"})


if __name__ == "__main__":
    unittest.main()

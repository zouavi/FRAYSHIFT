"""Portable coverage of the verdicts of net_pings_test.py."""
import unittest

import net_pings_test as runner


def stamp(second: float) -> str:
    return f"[2026.12.23-18.{int(second) // 60:02d}.{int(second) % 60:02d}:{int(round(second % 1 * 1000)):03d}][  1]"


def shown(kind: int, *seconds: float) -> str:
    return "".join(f"{stamp(s)}LogRixeRadar: Ping {kind} shown, 1 on the screen.\n" for s in seconds)


def report(second: float, host: int = 0, ann: int = 0, flood: int = 1) -> str:
    return (f"{stamp(second)}LogRixeTest: Report: players=3 "
            f"[Joueur19:pawn:team{host} Ann1:pawn:team{ann} Flood1:pawn:team{flood}]\n")


ALONE = f"{stamp(5)}LogRixeTest: Report: players=1 [Joueur19:pawn:team0]\n"
FLOOD = (12.0, 12.5, 13.0, 13.5, 22.1, 22.6, 23.1, 23.6)


def game(**changed: str) -> dict[str, str]:
    logs = {"Host": ALONE + report(10) + report(20) + shown(4, 13, 16) + shown(5, 14, 17),
            "Ann": shown(4, 13, 16) + shown(5, 14, 17), "Flood": shown(6, *FLOOD)}
    return logs | changed


class Pings(unittest.TestCase):
    def wrong(self, logs):
        return {name for name, ok in runner.check(logs).items() if not ok}

    def test_right_game(self):
        self.assertEqual(self.wrong(game()), set())
        self.assertEqual(runner.verdict(runner.check(game()))[1], 0)

    def test_enemy_sees_a_ping(self):
        self.assertEqual(self.wrong(game(Flood=shown(6, *FLOOD) + shown(4, 13))), {"enemies_never_get_them"})
        # Before the last player had a team, nothing is judged.
        self.assertEqual(self.wrong(game(Flood=shown(4, 5) + shown(6, *FLOOD))), set())

    def test_mate_or_sender_misses_a_ping(self):
        self.assertEqual(self.wrong(game(Ann=shown(5, 14))), {"team_mates_get_them"})
        self.assertIn("own_pings_shown", self.wrong(game(Ann=shown(4, 14))))

    def test_flood(self):
        self.assertEqual(self.wrong(game(Flood=shown(6, *(12 + i / 10 for i in range(20))))), {"flood_limited"})
        self.assertEqual(self.wrong(game(Flood=shown(6, 12, 14, 16, 18, 20))), {"flood_limited"})
        self.assertEqual(self.wrong(game(Flood=shown(6, 12, 13, 14))), {"flood_limited"})   # nothing was limited

    def test_teams(self):
        self.assertEqual(self.wrong(game(Host=ALONE + report(10))) & {"three_players_in_steady_teams"}, set())
        self.assertEqual(self.wrong(game(Host=ALONE + report(10) + report(20, host=1))), {"three_players_in_steady_teams"})
        self.assertEqual(self.wrong(game(Host="")), {"three_players_in_steady_teams"})
        one = {n: shown(4, 13) + shown(5, 14) + shown(6, *FLOOD) for n in runner.KINDS}
        one["Host"] += ALONE + report(10, flood=0)
        self.assertEqual(runner.verdict(runner.check(one))[1], 3)

    def test_host_keeps_its_own_name(self):
        self.assertEqual(runner.last_teams(ALONE), {"Host": 0})
        joining = f"{stamp(8)}LogRixeTest: Report: players=2 [Joueur19:pawn:team0 Joueur42:pawn:team1]\n"
        self.assertEqual(runner.last_teams(ALONE + joining), {"Host": 0})     # not renamed yet
        self.assertEqual(runner.last_teams(ALONE + report(10)), {"Host": 0, "Ann": 0, "Flood": 1})
        self.assertEqual(runner.last_teams(""), {})

    def test_errors(self):
        self.assertEqual(self.wrong(game(Ann=game()["Ann"] + "Accessed None\n")), {"no_errors"})


if __name__ == "__main__":
    unittest.main()

"""First-match evidence for Gun Game renames and last-weapon wins."""
import contextlib
import io
import unittest

from match_rules_test import (assists_match, check_careers, check_spawns, distinctions_agree, last_board, last_weapon_win,
                              live_rename, settled_places, shorter)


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


class ShortLadderTest(unittest.TestCase):
    steps = ["AR", "SMG", "Sniper", "Pistol"]

    def test_removes_only_the_other_weapons(self):
        self.assertEqual(shorter(self.steps, self.steps), [])
        self.assertEqual([o.rsplit(":", 1)[1] for o in shorter(self.steps, ["AR", "Pistol"])],
                         ["-WeaponSequence=SMG", "-WeaponSequence=Sniper"])

    def test_refuses_another_order_or_unknown_weapon(self):
        for kept in (["Pistol", "AR"], ["AR", "Bow"], ["AR", "AR"], ["AR"]):
            with self.assertRaises(ValueError):
                shorter(self.steps, kept)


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


class AssistsTest(unittest.TestCase):
    rows = "[R Alice K2 D0{0}] assists 1 points {2} [B Bob K0 D1{1}] assists 0 points 0\n"
    host = ("LogRixeScore: Assist of Alice on BP_ShooterNPC_C_7.\n"
            "Scoreboard (host, red 3, blue 1): " + rows)
    client = "Scoreboard (client, red 3, blue 1): " + rows

    def match(self, host_points, client_points):
        with contextlib.redirect_stdout(io.StringIO()):
            return assists_match(self.host.format(" local", "", host_points), self.client.format("", " local", client_points))

    def test_both_sides_agree_with_the_host_log(self):
        self.assertTrue(self.match(260, 260))
        self.assertTrue(self.match(410, 410))  # with the team win

    def test_wrong_points_or_different_boards(self):
        self.assertFalse(self.match(260, 200))
        self.assertFalse(self.match(300, 300))

    def test_an_assist_the_host_never_logged(self):
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertFalse(assists_match(self.host.split("\n", 1)[1].format(" local", "", 260),
                                           self.client.format("", " local", 260)))
            self.assertFalse(assists_match("", ""))


class DistinctionsTest(unittest.TestCase):
    board = "Scoreboard ({0}, red 9, blue 1): [R Alice K6 D0] assists 0 points 0 [B Bob K0 D1] assists 4 points 0\n"
    lines = ("DISTINCTIONS | MEILLEUR SOUTIEN : Bob, 4 assistances retenues | SANG-FROID : Alice, 6 éliminations retenues sans mourir | "
             "ESPRIT D'ÉQUIPE : équipe rouge, 4 éliminations faites à plusieurs sur 10 retenues | Calculées par l'hôte")

    def agree(self, given: list[str], host: str, clients: list[str]) -> bool:
        text = self.board.format("host") + "".join(f"Distinctions given: {g}\n" for g in given) + f"Distinctions (host): {host}\n"
        with contextlib.redirect_stdout(io.StringIO()):
            return distinctions_agree(text + "ProcessServerTravel\nDistinctions given: other\n",
                                      [f"Distinctions (client): none\nDistinctions (client): {c}\n----SeamlessTravel\n" for c in clients])

    def test_same_lines_everywhere(self):
        self.assertTrue(self.agree([self.lines], self.lines, [self.lines, self.lines]))
        self.assertTrue(self.agree(["none"], "none", ["none"]))

    def test_missing_twice_or_different(self):
        self.assertFalse(self.agree([], "none", ["none"]))
        self.assertFalse(self.agree(["none", "none"], "none", ["none"]))
        self.assertFalse(self.agree([self.lines], self.lines, [self.lines, "none"]))
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertFalse(distinctions_agree(self.board.format("host") + "Distinctions given: none\nDistinctions (host): none\n", [""]))

    def test_one_player_named_twice_or_unknown(self):
        for name in ("Bob", "BP_ShooterNPC_C_7"):
            lines = self.lines.replace("Alice", name)
            self.assertFalse(self.agree([lines], lines, [lines]))


class CareerTest(unittest.TestCase):
    # First match: A kills B and a bot, a bot kills B. Second match: B falls just after A hit them, then B kills A.
    HOST = ("LogRixeScore: Death of B (team 3) by A (team 2): outcome 0.\n"
            "LogRixeScore: Death of BP_ShooterNPC_C_7 (team 1) by A (team 2): outcome 0.\n"
            "LogRixeScore: Death of B (team 3) by - (team 1): outcome 0.\nGun Game over: A wins.\n"
            "ProcessServerTravel\nLogRixeScore: Death of B (team 3) by - (team -1): outcome 1.\n"
            "LogRixeScore: Death of A (team 2) by B (team 3): outcome 0.\n")
    WINNER = {"gungame_matches_played": 1, "gungame_wins": 1, "gungame_kills": 2}
    LOSER = {"gungame_matches_played": 1, "gungame_losses": 1, "gungame_deaths": 1}

    def result(self, *careers: dict) -> list[str]:
        checks: dict[str, bool] = {}
        with contextlib.redirect_stdout(io.StringIO()):
            check_careers(list(careers), self.HOST, checks)
        return [name for name, ok in checks.items() if not ok]

    def test_own_counters(self):
        self.assertEqual(self.result(self.WINNER, self.LOSER), [])
        self.assertEqual(self.result(self.WINNER, {**self.LOSER, "gungame_kills": 1}), [])  # kill of the next match

    def test_career_or_xp_changed(self):
        self.assertEqual(self.result({**self.WINNER, "xp": 10}, self.LOSER), ["career_and_xp_untouched"])

    def test_match_kill_or_winner_missing(self):
        self.assertIn("gun_game_match_counted", self.result(self.WINNER, {}))
        for wrong in (1, 5):  # the bot missing, more than the whole log
            self.assertEqual(self.result({**self.WINNER, "gungame_kills": wrong}, self.LOSER), ["gun_game_kills_counted"])
        self.assertEqual(self.result(self.WINNER, {"gungame_matches_played": 1, "gungame_wins": 1}), ["one_winner_counted"])


class SpawnTest(unittest.TestCase):
    host = ("LogRixeSpawn: Spawn: player team 1, PlayerStart_3 -> PlayerStart_7, score 100, enemy 5200 cm, seen 0, "
            "hidden starts 5 of 8, at (1200 -340) yaw 179.\n"
            "LogRixeSpawn: Spawn: bot team 0, PlayerStart_1 -> PlayerStart_1, score -80, enemy 900 cm, seen 1, "
            "hidden starts 0 of 8, at (0 0) yaw 90.\n")

    @staticmethod
    def report(place: str, world: int = 4) -> str:
        return f"LogRixeTest: Report: world={world} mode=client map=Arena time=3 pawn=BP team=1 widgets[A=1 B=2] at={place}\n"

    def result(self, client: str, host: str | None = None) -> dict:
        checks: dict = {}
        check_spawns(self.host if host is None else host, [client], checks)
        return checks

    def test_player_on_the_chosen_start(self):
        # 179 and -180 degrees are one degree apart.
        self.assertEqual(self.result(self.report("1210,-338,-180") * 2), {"spawns_chosen": True, "client1_on_chosen_start": True})

    def test_wrong_place_or_view(self):
        for place in ("1300,-340,179", "1200,-340,90"):
            self.assertFalse(self.result(self.report(place) * 2)["client1_on_chosen_start"])

    def test_the_start_of_a_bot_does_not_count(self):
        self.assertFalse(self.result(self.report("0,0,90") * 2)["client1_on_chosen_start"])

    def test_nothing_reported_or_chosen(self):
        self.assertFalse(self.result(self.report("none") * 3)["client1_on_chosen_start"])
        self.assertFalse(self.result(self.report("1200,-340,179") * 2, "")["spawns_chosen"])

    def test_only_settled_places_count(self):
        moving = self.report("0,0,0") + self.report("1200,-340,179") * 3 + self.report("5,5,5")
        self.assertEqual(settled_places(moving), [(1200, -340, 179)])


if __name__ == "__main__":
    unittest.main()

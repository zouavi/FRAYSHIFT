"""The rules of the team colours test, on made-up readings."""
import copy
import unittest

from colours_test import (ASKED, BAR_ALLY, BAR_ENEMY, BLUE, CUSTOM, PALETTES, RED, SAVED, check, custom, readings,
                          verdict, map_verified)

WHITE = (1.0, 1.0, 1.0)
DESIGN = (1.0, 0.2, 0.12)  # a bar that was never shown


def plain(mode="alone", preset=0, team=0):
    own, other = (RED, BLUE) if team == 0 else (BLUE, RED)
    return {"mode": mode, "preset": preset, "active": False, "team": team, "ally": [own], "enemy": [other],
            "ally_bars": [BAR_ALLY], "ally_hidden": [], "enemy_bars": [BAR_ENEMY], "enemy_hidden": [DESIGN, BAR_ALLY],
            "TxtTeam": [own], "LblRed": [RED], "LblBlue": [BLUE]}


def tinted(pair, preset, mode="alone", team=0):
    ally, enemy = pair
    return {"mode": mode, "preset": preset, "active": True, "team": team, "ally": [ally], "enemy": [enemy],
            "ally_bars": [ally], "ally_hidden": [], "enemy_bars": [enemy], "enemy_hidden": [enemy], "TxtTeam": [ally],
            "LblRed": [enemy if team else ally], "LblBlue": [ally if team else enemy]}


def good():
    return {"alone": [plain(), *(tinted(PALETTES[i], i) for i in (1, 2, 3)), tinted(custom(CUSTOM), 4), plain(preset=4),
                      plain(), tinted(PALETTES[3], 3)],
            "host": [plain("host"), plain("host")],
            "client": [tinted(PALETTES[SAVED], SAVED, "client", 1), tinted(PALETTES[SAVED], SAVED, "client", 1)]}


class ColourRulesTest(unittest.TestCase):
    def failed(self, runs):
        return {name for name, ok in check(**runs).items() if not ok}

    def test_right_colours_pass(self):
        self.assertEqual(self.failed(good()), set())
        self.assertEqual(len(good()["alone"]), len(ASKED))

    def test_each_fault_is_seen(self):
        for run, index, part, wrong, name in (
                ("alone", 0, "ally", [WHITE], "new_player_official"),
                ("alone", 1, "enemy", [RED], "palette_1"),
                ("alone", 0, "enemy_bars", [BAR_ALLY], "new_player_official"),
                ("alone", 2, "enemy_bars", [BAR_ENEMY], "palette_2"),
                ("alone", 2, "enemy_hidden", [DESIGN], "palette_2"),
                ("alone", 3, "LblBlue", [BLUE], "palette_3"),
                ("alone", 4, "preset", 1, "custom_pair"),
                ("alone", 5, "active", True, "close_pair_refused"),
                ("alone", 6, "TxtTeam", [PALETTES[3][0]], "official_restored"),
                ("client", 1, "preset", 0, "kept_after_a_restart"),
                ("client", 0, "enemy", [PALETTES[SAVED][1], BLUE], "client_sees_its_choice"),
                ("client", 1, "team", 0, "client_sees_its_choice"),
                ("host", 1, "enemy", [PALETTES[SAVED][1]], "host_unchanged")):
            runs = copy.deepcopy(good())
            runs[run][index][part] = wrong
            self.assertEqual(self.failed(runs), {name}, (run, index, part))

    def test_labels_not_found_fail(self):
        runs = good()
        for index in (0, 6):
            runs["alone"][index]["LblRed"] = []
        self.assertEqual(self.failed(runs), {"new_player_official"})

    def test_bars_that_are_not_shown(self):
        """Not judged with the official colours, but one reading at least must have shown a bar of each side."""
        runs = good()
        runs["alone"][0]["enemy_bars"] = []
        runs["client"][0]["enemy_bars"] = []
        self.assertEqual(self.failed(runs), set())
        for reading in (*runs["alone"], *runs["host"]):
            reading["enemy_bars"] = []
        self.assertEqual(self.failed(runs), {"official_bars_seen"})
        runs = good()
        for reading in runs["client"]:
            reading["ally_bars"], reading["ally_hidden"] = [], reading["ally_bars"]
        self.assertEqual(self.failed(runs), {"client_bars_seen"})

    def test_no_hurt_enemy_in_sight_is_inconclusive(self):
        def said(runs: dict) -> int:
            return verdict(check(**runs), *runs.values())[1]
        self.assertEqual(said(good()), 0)
        runs = good()
        for reading in runs["client"]:
            reading["enemy_bars"] = []
        self.assertEqual(self.failed(runs), {"client_bars_seen"})
        self.assertEqual(said(runs), 3)
        runs["client"][0]["ally"] = [WHITE]  # something else is wrong too
        self.assertEqual(said(runs), 1)
        runs = good()
        for reading in runs["client"]:
            reading["ally_bars"] = []  # a teammate's bar always shows: this one is a defect
        self.assertEqual(said(runs), 1)
        runs["client"] = []
        self.assertEqual(said(runs), 1)

    def test_a_missing_reading_fails(self):
        for run in ("alone", "host", "client"):
            runs = good()
            runs[run] = runs[run][:-1] if run == "alone" else []
            self.assertEqual(check(**runs), {"every_reading_made": False})

    def test_map_proof_is_required_per_role(self):
        def report(mode, level, pawn="BP_ShooterCharacter_C"):
            return f"Report: world=1 mode={mode} map={level} time=6 pawn={pawn} team=0"
        depot = report("host", "Lvl_RixeDepot")
        self.assertTrue(map_verified(depot, "host", "depot"))
        self.assertFalse(map_verified(depot, "client", "depot"))
        self.assertFalse(map_verified(depot, "host", "arena"))
        self.assertFalse(map_verified("", "host", "depot"))
        self.assertFalse(map_verified(report("host", "Lvl_RixeDepot", "none"), "host", "depot"))
        self.assertFalse(map_verified(depot + "\n" + report("host", "Lvl_ArenaShooter"), "host", "depot"))
        self.assertTrue(map_verified(report("alone", "Lvl_ArenaShooter"), "alone", "arena"))

    def test_reads_the_log_line(self):
        line = ("LogRixeTest: rixe.test.colours: client, preset 3, active 1, team 1; ally bodies [0.00/0.60/0.65 x8] bars "
                "[none] hidden [none]; enemy bodies [0.90/0.05/0.25 x6, 1.00/1.00/1.00 x2] bars [0.90/0.05/0.25 x3] "
                "hidden [1.00/1.00/1.00 x2]; TxtTeam [0.00/0.60/0.65 x1] LblRed [0.90/0.05/0.25 x1] LblBlue [0.00/0.60/0.65 x1]")
        self.assertEqual(readings(line + "\nrixe.test.colours: 3 asked, save done\nrixe.test.colours: no team yet"),
                         [{"mode": "client", "preset": 3, "active": True, "team": 1, "ally": [PALETTES[3][0]], "ally_bars": [],
                           "ally_hidden": [], "enemy": [PALETTES[3][1], WHITE], "enemy_bars": [PALETTES[3][1]],
                           "enemy_hidden": [WHITE], "TxtTeam": [PALETTES[3][0]], "LblRed": [PALETTES[3][1]],
                           "LblBlue": [PALETTES[3][0]]}])


if __name__ == "__main__":
    unittest.main()

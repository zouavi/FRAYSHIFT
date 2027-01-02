"""Portable tests of the readers and comparisons of the packaged match-history test."""
import contextlib
import io
import json
import tempfile
import unittest
from dataclasses import replace
from pathlib import Path

import packaged_match_history_test as runner
from test_career_file import sealed

ROW = "m 20261225101112 0.1 t Lvl_ArenaShooter 0 w 7 3 2 970 95 2 6 h"
GUN = "m 20261225111112 0.1 g Lvl_ArenaShooter - l 4 5 0 - 80 2 6 j"
BOARD = "LogRixeScore: Scoreboard (host, red 20, blue 11): [R Bot 1 K9 D1] assists 0 points 1050 [R A [x] K7 D3 local] assists 2 points 970 [B Foe K1 D9] assists 0 points 100"
GUN_BOARD = "LogRixeScore: Scoreboard (client, red 0, blue 0): [F Foe K5 D1] step 3 [F Me K4 D5 local] step 2"


def quiet(call, *args):
    with contextlib.redirect_stdout(io.StringIO()):
        return call(*args)


def said(row):
    return f"LogTemp: [RIXE Matches] finished: {row}"


class MatchHistoryTest(unittest.TestCase):
    def setUp(self):
        self.team, self.gun = runner.finished("\n".join((said(ROW), "other", said(GUN))))

    def test_rows_of_the_log(self):
        self.assertEqual((self.team.side, self.team.result, self.team.kills, self.team.contribution, self.team.hosted), (0, "w", 7, 970, True))
        self.assertEqual((self.gun.gun_game, self.gun.side, self.gun.contribution, self.gun.hosted), (True, None, None, False))
        with self.assertRaises(ValueError):
            runner.finished(said(ROW + " extra"))

    def test_stored_rows(self):
        with tempfile.TemporaryDirectory() as temp:
            user = Path(temp)
            self.assertEqual(quiet(runner.stored, user), [])
            body = "RIXE-MATCHES 1\non\t1\n" + ROW.replace(" ", "\t") + "\n"
            (user / "Matches.txt").write_bytes(sealed(body))
            self.assertEqual(runner.stored(user), [self.team])
            (user / "Matches.txt").write_text(body + "SHA256 00\n", encoding="utf-8")
            with self.assertRaises(ValueError):
                runner.stored(user)

    def test_board_after_each_row(self):
        old = BOARD.replace("K7", "K6")
        boards = runner.final_boards("\n".join((old, said(ROW), BOARD, old, said(GUN), GUN_BOARD, said(GUN))))
        self.assertEqual(boards, [(20, 11, "R", 7, 3, 2, 970), (0, 0, "F", 4, 5, 0, 0), None])

    def test_row_against_board(self):
        board, gun_board, _ = runner.final_boards("\n".join((said(ROW), BOARD, said(GUN), GUN_BOARD, said(GUN))))
        self.assertTrue(runner.row_matches_board(self.team, board))
        self.assertTrue(runner.row_matches_board(self.gun, gun_board))
        self.assertFalse(runner.row_matches_board(self.team, None))
        for wrong in ({"kills": 8}, {"deaths": 2}, {"assists": 1}, {"contribution": 0}, {"side": 1}, {"result": "l"}):
            self.assertFalse(runner.row_matches_board(replace(self.team, **wrong), board), wrong)
        self.assertFalse(runner.row_matches_board(replace(self.gun, contribution=5), gun_board))

    def test_career(self):
        rows = [self.team, self.gun]
        good = {"matches_played": 1, "wins": 1, "contribution": 970, "kills": 8, "deaths": 3, "assists": 2, "xp": 230,
                "gungame_matches_played": 1, "gungame_losses": 1, "gungame_kills": 4}
        self.assertEqual({k for k, ok in quiet(runner.career_checks, "host", good, rows).items() if not ok}, set())
        for name, value, failed in (("contribution", 1, "host_career_is_sum_of_team_rows"), ("xp", 220, "host_xp_formula"),
                                    ("kills", 6, "host_career_not_below_history"), ("gungame_losses", 0, "host_gun_game_apart"),
                                    ("gungame_xp", 10, "host_no_gun_game_xp")):
            self.assertFalse(quiet(runner.career_checks, "host", good | {name: value}, rows)[failed], name)

    def test_career_grew(self):
        grew = lambda *args, exact: quiet(lambda: runner.career_grew(*args, exact=exact))  # noqa: E731
        self.assertTrue(grew({"kills": 2}, {"kills": 9, "deaths": 3}, [self.team], exact=True))
        self.assertFalse(grew({}, {"kills": 7, "deaths": 2}, [self.team], exact=True))  # the deciding death was missed
        self.assertFalse(grew({}, {"kills": 8, "deaths": 3}, [self.team], exact=True))
        self.assertTrue(grew({}, {"kills": 8, "deaths": 3}, [self.team], exact=False))
        self.assertTrue(grew({"deaths": 9}, {"deaths": 9, "gungame_kills": 4, "gungame_deaths": 5}, [self.gun], exact=True))

    def test_career_grew_with_the_next_match(self):
        host = "\n".join([
            "LogRixeScore: Death of Foe (team 1) by Me (team 0): outcome 0.", said(ROW), "LogWorld: SeamlessTravel to: /Game/X",
            "LogRixeScore: Scoreboard (host, red 0, blue 0): [R Me K0 D0 local] assists 0 points 0 [B Foe K0 D0] assists 0 points 0"])
        quit_line = "\nLogRixeScore: Quit of Foe credited to Me (hit 0.0 s before, silent for 0.0 s)."
        self.assertEqual(runner.next_match_counts(host, host), {"kills": 0, "deaths": 0})  # the kill of the recorded match
        later = runner.next_match_counts(host + quit_line, host)
        self.assertEqual(later, {"kills": 1, "deaths": 0})
        self.assertEqual(runner.next_match_counts(host + quit_line, host.replace("Me K0", "Foe K0")), {"kills": 0, "deaths": 0})
        grew = lambda kills, later: quiet(lambda: runner.career_grew({}, {"kills": kills, "deaths": 3}, [self.team], True, later))  # noqa: E731
        self.assertTrue(grew(8, later))
        self.assertTrue(grew(7, later))
        self.assertFalse(grew(9, later))
        self.assertFalse(grew(6, later))
        self.assertFalse(grew(8, runner.next_match_counts(host, host)))

    def test_export(self):
        rows = [self.team, self.gun]
        columns = ("mode", "map", "side", "result", "kills", "deaths", "assists", "contribution")
        lines = [("team_deathmatch", "Lvl_ArenaShooter", "red", "win", 7, 3, 2, 970), ("gun_game", "Lvl_ArenaShooter", "", "loss", 4, 5, "", "")]
        total = dict(wins=1, losses=0, draws=0)
        document = {"matches": [{c: None if v == "" else v for c, v in zip(columns, line)} for line in lines],
                    "map_totals": [dict(map="Lvl_ArenaShooter", mode="team_deathmatch", matches=1, kills=7, deaths=3, **total),
                                   dict(map="Lvl_ArenaShooter", mode="gun_game", matches=1, kills=4, deaths=5, wins=0, losses=1, draws=0)]}
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            self.assertEqual(runner.export_checks(folder, rows), {"export_three_files": False})
            (folder / "X.csv").touch()
            (folder / "X-parties.csv").write_text("\n".join(",".join(map(str, line)) for line in (columns, *lines)), encoding="utf-8")
            (folder / "X.json").write_text(json.dumps(document), encoding="utf-8")
            self.assertTrue(all(runner.export_checks(folder, rows).values()))
            self.assertFalse(any(runner.export_checks(folder, [replace(self.team, kills=1)])[k] for k in ("export_csv_rows", "export_json_rows", "export_map_totals")))

    def test_pages(self):
        tests = "\n".join(f"output test side={s} voice=1 channels=2 level=0.80 muted=0" for s in (1, 2, 0))
        log = f"rixe.test.matches: clicked=1 shown=1\nrixe.test.matches: totals: a | b\nrixe.test.matches: list: 25/12/2026 02:23 one | 24/12/2026 23:05 two\n{tests}"
        self.assertTrue(all(quiet(runner.page_checks, log, [self.team, self.gun]).values()))
        self.assertFalse(quiet(runner.page_checks, log, [self.team])["history_page_lists_every_match"])
        self.assertFalse(quiet(runner.page_checks, log.replace("24/12/2026 23:05", "12/24/26, 11:05 PM"), [])["history_page_french_dates"])
        self.assertFalse(quiet(runner.page_checks, log.replace("voice=1", "voice=0"), [])["sound_tests_really_played"])


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""Portable tests of the judgement of net_convergence_test.py: made-up matches, no game."""
from __future__ import annotations

import contextlib
import io
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import net_convergence_test as conv

STEP = 0.1


def line(clock: float, world: float, characters: dict, doors: str = "", own: str = "1") -> str:
    parts = " ".join(f"c{n},{team},{hp:.0f},{weapon},{x:.0f},{y:.0f},{z:.0f}" for n, (team, hp, weapon, (x, y, z)) in characters.items())
    return f"[2026.12.23]LogRixeTest: Where: clock={clock:.3f} time={world:.2f} {parts} o{own} {doors}"


def runner(t: float) -> tuple[float, float, float]:
    """Runs along a square, 6 m/s."""
    side, k = divmod(t * 600, 1000)
    a, b = [((0, 0), (1, 0)), ((1000, 0), (0, 1)), ((1000, 1000), (-1, 0)), ((0, 1000), (0, -1))][int(side) % 4]
    return a[0] + b[0] * k, a[1] + b[1] * k, 90.0


def game(delay: float = 0.0, matches: int = 2, length: float = 30.0, change=None, start: float = 0.0, own: str = "1", crate=None, gun=None) -> str:
    """The log of one game. "change" may modify what it sees: change(match, time, characters, door).
    "crate" gives the place of a prop: crate(match, time). "gun": is a weapon of the map shown: gun(match, time)."""
    out = []
    for match in range(matches):
        for i in range(int(length / STEP)):
            t = i * STEP
            if match * length + t < start:
                continue
            seen = max(0.0, t - delay)
            hurt = 100.0 if seen < 10 else 60.0
            characters = {"1": (0, hurt, "Rifle", runner(seen)), "2": (1, 100.0, "Pistol", (500.0, 500.0, 90.0))}
            opened = 12 <= seen < 20
            door = [opened, min(1.0, (seen - 12) / 0.25) if opened else max(0.0, 1 - (seen - 20) / 0.25) if seen >= 20 else 0.0]
            if change:
                change(match, t, characters, door)
            others = f"dDoor,{int(door[0])},{door[1]:.1f}"
            if crate:
                others += " pCrate,{:.0f},{:.0f},{:.0f}".format(*crate(match, t))
            if gun:
                others += f" kGun,{int(gun(match, t))}"
            out.append(line(1000 + match * (length + 5) + t, t, characters, others, own))
        out.append(f"LogRixeTest: Where: clock={1000 + match * (length + 5) + length:.3f} time={length:.2f} ")    # travelling
    return "\n".join(out)


def judge(player: str, host: str | None = None, round_trip: float = 0.0):
    with contextlib.redirect_stdout(io.StringIO()):
        return conv.judge({"host": game() if host is None else host, "Axolotl": player}, round_trips={"Axolotl": round_trip})


class SamplesTest(unittest.TestCase):
    def test_line_and_matches(self):
        read = conv.samples(game(matches=3))
        self.assertEqual({0, 1, 2}, {s.match for s in read})
        self.assertEqual(conv.Character(0, 100.0, "Rifle", (0.0, 0.0, 90.0)), read[0].characters["1"])
        self.assertEqual((False, 0.0), read[0].doors["Door"])
        self.assertEqual("1", read[0].own)

    def test_restart_between_two_lines(self):
        there = {"1": (0, 100, "Rifle", (0, 0, 0))}
        log = "\n".join([conv.TRAVELLED, line(1, 1, there), conv.TRAVELLED, line(2, 2, there), line(3, 3, {}), conv.TRAVELLED,
                         line(4, 4, {}), line(5, 5, there), line(6, 6, there)])
        self.assertEqual([0, 1, 2, 2], [s.match for s in conv.samples(log)])

    def test_old_characters_after_travel_do_not_create_an_extra_match(self):
        old = {"1": (0, 100, "Rifle", (0, 0, 0))}
        new = {"2": (1, 100, "Pistol", (0, 0, 0))}
        log = "\n".join([line(1, 1, old), conv.TRAVELLED, line(1.1, 1.1, old),
                         line(1.2, 1.2, {}), line(1.3, 1.3, {}), line(1.4, 1.4, new),
                         conv.TRAVELLED, line(2, 2, old)])
        self.assertEqual([(1, 0), (1.1, 1), (1.4, 1), (2, 2)], [(s.clock, s.match) for s in conv.samples(log)])

    def test_empty_line_after_new_characters_still_separates_unmarked_restart(self):
        old = {"1": (0, 100, "Rifle", (0, 0, 0))}
        new = {"2": (1, 100, "Pistol", (0, 0, 0))}
        log = "\n".join([line(1, 1, old), conv.TRAVELLED, line(2, 2, new), line(3, 3, {}), line(4, 4, old)])
        self.assertEqual([0, 1, 2], [s.match for s in conv.samples(log)])

    def test_negative_places_and_no_weapon(self):
        read = conv.samples("Where: clock=1.000 time=2.00 c17,1,-1,none,-12,-3400,88")
        self.assertEqual(conv.Character(1, -1.0, "none", (-12.0, -3400.0, 88.0)), read[0].characters["17"])

    def test_why_no_own_character(self):
        read = conv.samples("Where: clock=1.000 time=2.00 c17,1,100,none,0,0,88 uSpectating,none,0,0")
        self.assertEqual(("", "Spectating,none,0,0"), (read[0].own, read[0].alone))

    def test_distance_to_a_path(self):
        self.assertAlmostEqual(3.0, conv.off_the_path((50, 3, 0), [(0, 0, 0), (100, 0, 0)]))
        self.assertAlmostEqual(5.0, conv.off_the_path((103, 4, 0), [(0, 0, 0), (100, 0, 0)]))
        self.assertAlmostEqual(5.0, conv.off_the_path((3, 4, 0), [(0, 0, 0), (0, 0, 0)]))


class JudgeTest(unittest.TestCase):
    def assert_problem(self, wanted: str, change, match: int | None = None):
        problems, _ = judge(game(0.2, change=change))
        self.assertTrue(any(wanted in p for p in problems), problems)
        if match is not None:
            self.assertTrue(all(f"match {match + 1}:" in p for p in problems), problems)

    def test_delay_is_not_a_difference(self):
        for delay in (0.0, 0.2, 0.6):
            self.assertEqual(([], []), judge(game(delay)))

    def test_player_who_came_in_the_second_match(self):
        self.assertEqual([], judge(game(0.2, matches=3, start=32), game(matches=3))[0])

    def test_wrong_place(self):
        def shifted(match, t, characters, door):
            team, hp, weapon, (x, y, z) = characters["1"]
            characters["1"] = (team, hp, weapon, (x, y, z + 150))
        self.assert_problem("the character of the player away from the path", shifted)

    def test_own_character_ahead_on_a_slow_network(self):
        def shifted(every: int):
            def change(match, t, characters, door):
                if round(t / STEP) % every < 10:    # for one second
                    team, hp, weapon, (x, y, z) = characters["1"]
                    characters["1"] = (team, hp, weapon, (x, y, z + 150))
            return change
        self.assertEqual([], judge(game(0.2, change=shifted(30)), round_trip=0.37)[0])
        self.assertIn("99 % within 150 cm, wanted 84", " ".join(judge(game(0.2, change=shifted(30)), round_trip=0.03)[0]))
        self.assertIn("more than 84 cm away", " ".join(judge(game(0.2, change=shifted(1)), round_trip=0.37)[0]))
        # 0.16 s of round trip and 0.1 s between two lines: 156 cm. A perfect network does not get more than the body.
        self.assertEqual([], judge(game(0.2, change=shifted(30)), round_trip=0.16)[0])
        self.assertIn("wanted 144", " ".join(judge(game(0.2, change=shifted(30)), round_trip=0.14)[0]))

    def test_wrong_place_of_another_player(self):
        def shifted(match, t, characters, door):
            team, hp, weapon, (x, y, z) = characters["2"]
            characters["2"] = (team, hp, weapon, (x, y, z + 150))
        self.assert_problem("the other characters away from the path", shifted)

    def test_player_who_does_not_walk(self):
        def still(match, t, characters, door):
            characters["1"] = (*characters["1"][:3], (0.0, 0.0, 90.0))
        problems, unsure = judge(game(0.2, change=still), game(change=still))
        self.assertEqual([], problems)
        self.assertIn("only walked 0 m", " ".join(unsure))

    def test_wrong_place_only_after_the_restart(self):
        def still(match, t, characters, door):
            if match == 1:
                characters["2"] = (1, 100.0, "Pistol", (540.0, 500.0, 90.0))
        self.assert_problem("at rest elsewhere", still, match=1)

    def test_missing_character(self):
        self.assert_problem("character 2 of the host is missing", lambda m, t, c, d: c.pop("2") if t > 15 else None)

    def test_character_removed_by_the_host(self):
        def gone(at: float):
            return game(change=lambda m, t, c, d: c.pop("2") if t > at else None)
        self.assertEqual([], judge(gone(15.2), gone(15.0))[0])
        self.assertIn("character 2 of the host is missing", " ".join(judge(gone(10.0), gone(15.0))[0]))

    def test_one_character_away_among_many(self):
        """One wrong character of 21 for two seconds is less than 1 % of the places."""
        def crowd(wrong: bool):
            def change(match, t, characters, door):
                for n in range(3, 23):
                    characters[str(n)] = (1, 100.0, "Pistol", (100.0 * n, 3000.0, 90.0 + 400 * (wrong and n == 7 and 15 <= t < 17)))
            return change
        problems, _ = judge(game(0.2, change=crowd(True)), game(change=crowd(False)))
        self.assertEqual({"character 7 more than 84 cm away"}, {p.split(": ")[1].split(" from")[0] for p in problems}, problems)

    def test_two_characters_away_one_after_the_other(self):
        def away(match, t, characters, door):
            for name, first in (("1", 14), ("2", 15)):
                if first <= t < first + 1:
                    team, hp, weapon, (x, y, z) = characters[name]
                    characters[name] = (team, hp, weapon, (x, y, z + 50000))
        self.assertNotIn("more than 84 cm", " ".join(judge(game(change=away), round_trip=0.37)[0]))

    def test_match_lost_before_its_end(self):
        def lost(first: float, last: float, where: int):
            return lambda m, t, c, d: c.clear() if m == where and first <= t < last else None
        for match in (0, 1):
            self.assert_problem("no character during", lost(24, 99, match), match=match)
        self.assertIn("no character during", " ".join(judge(game(0.2, change=lost(12, 16, 1)))[0]))
        self.assertEqual([], judge(game(0.2, change=lost(28.5, 99, 1)))[0])

    def test_game_that_stops_writing(self):
        with contextlib.redirect_stdout(io.StringIO()):
            problems, _ = conv.judge({"host": game(), "Axolotl": "\n".join(game(0.2).split("\n")[:-60]), "Quetzal": game(own="2")})
        self.assertEqual(["Axolotl, match 2: no character during 5.9 s while the match went on"], problems)

    def test_character_the_host_does_not_have(self):
        self.assert_problem("character 9 is not on the host", lambda m, t, c, d: c.update({"9": c["2"]}))

    def test_team_weapon_and_health(self):
        for i, (wanted, value) in enumerate((("team", 1), ("health", 40.0), ("weapon", "Shotgun"))):
            def other(match, t, characters, door):
                values = list(characters["1"])
                values[i] = value
                characters["1"] = tuple(values)
            self.assert_problem(f"{wanted} of 1", other)

    def test_health_loss_never_received(self):
        self.assert_problem("health of 1", lambda m, t, c, d: c.update({"1": (0, 100.0, *c["1"][2:])}))

    def test_health_of_a_bot_is_not_judged(self):
        self.assertEqual([], judge(game(0.2), game(change=lambda m, t, c, d: c.update({"2": (1, 30.0, *c["2"][2:])})))[0])

    def test_health_of_another_player(self):
        def hurt(match, t, characters, door):
            characters["2"] = (1, 30.0, *characters["2"][2:])
        with contextlib.redirect_stdout(io.StringIO()):
            problems, _ = conv.judge({"host": game(), "Axolotl": game(0.2, change=hurt), "Quetzal": game(own="2")})
        self.assertIn("Axolotl, match 1: health of 2", " ".join(problems))

    def test_player_hurt_while_appearing(self):
        def seen(first: float, hp: float):
            def change(match, t, characters, door):
                if t < first:
                    characters.pop("1")
                elif t < first + 0.2:
                    characters["1"] = (0, hp, *characters["1"][2:])
            return change
        self.assertEqual([], judge(game(change=seen(12.0, 100.0)), game(change=seen(12.0, 60.0)))[0])

    def test_doors(self):
        self.assert_problem("door Door open or closed", lambda m, t, c, d: d.__setitem__(slice(None), [False, 0.0]))
        self.assert_problem("door Door not at the end", lambda m, t, c, d: d.__setitem__(1, 0.5))

    def test_props(self):
        still = lambda m, t: (-457.0, -1239.0, 150.0)
        pushed = lambda m, t: (-457.0, -1239.0 - 100 * min(max(t - 10, 0), 3), 150.0)
        late = lambda m, t: pushed(m, t - 0.5)
        self.assertEqual({"Crate": still(0, 0)}, conv.samples(game(crate=still))[0].props)
        self.assertEqual([], judge(game(crate=still), game(crate=still))[0])
        self.assertEqual([], judge(game(crate=late), game(crate=pushed))[0])        # a delay
        self.assertIn("prop Crate elsewhere than on the host", " ".join(judge(game(crate=still), game(crate=pushed))[0]))
        self.assertIn("prop Crate is missing", " ".join(judge(game(), game(crate=still))[0]))

    def test_weapons_of_the_map(self):
        taken = lambda m, t: not 8 <= t < 18
        late = lambda m, t: taken(m, t - 0.5)
        self.assertEqual({"Gun": True}, conv.samples(game(gun=taken))[0].pickups)
        self.assertEqual(([], []), judge(game(0.2, gun=late), game(gun=taken)))     # a delay
        problems = judge(game(gun=lambda m, t: True), game(gun=taken))[0]
        self.assertIn("weapon of the map Gun shown, not as on the host", " ".join(problems))
        self.assertIn("match 2: weapon of the map", " ".join(judge(game(gun=lambda m, t: m or taken(m, t)), game(gun=taken))[0]))
        self.assertIn("Gun taken, not as on the host", " ".join(judge(game(gun=lambda m, t: t < 8), game(gun=taken))[0]))
        self.assertIn("weapon of the map Gun is missing", " ".join(judge(game(), game(gun=taken))[0]))
        always = lambda m, t: True
        self.assertIn("no weapon of the map was taken", " ".join(judge(game(gun=always), game(gun=always))[1]))

    def test_weapon_taken_again_as_soon_as_it_is_back(self):
        def seen(length: float):
            return game(gun=lambda m, t: not 10 < t < 18 or 14 <= t < 14 + length)
        host = seen(0.0)
        self.assertEqual([], judge(seen(0.5), host)[0])
        self.assertIn("weapon of the map Gun shown", " ".join(judge(seen(1.5), host)[0]))

    def test_player_who_joins_later(self):
        def look(player: str, host: str):
            with contextlib.redirect_stdout(io.StringIO()):
                return conv.judge({"host": host, "Ocelot": player}, late=("Ocelot",))
        taken = lambda m, t: not (8 <= t < 18 or 22 <= t < 26)
        def took(match, t, characters, door):
            if t >= 8:
                characters["1"] = (*characters["1"][:2], "Shotgun", characters["1"][3])
        good = game(gun=taken, change=took)
        self.assertEqual(([], []), look(game(0.1, start=12, gun=taken, change=took), good))
        self.assertIn("Gun shown, not as on the host", " ".join(look(game(start=10, gun=lambda m, t: m or t < 8 or t >= 10, change=took), good)[0]))
        self.assertIn("weapon of 1", " ".join(look(game(start=12, gun=taken), good)[0]))
        unsure = " ".join(look(game(start=4, gun=taken, change=took), good)[1])
        self.assertIn("no weapon of the map was taken at that moment", unsure)
        self.assertIn("every character had their first weapon", unsure)

    def test_player_put_elsewhere_did_not_walk(self):
        def put(match, t, characters, door):
            characters["1"] = (*characters["1"][:3], (3000.0 * (int(t) % 2), 0.0, 90.0))
        self.assertIn("only walked 0 m", " ".join(judge(game(change=put), game(change=put))[1]))

    def test_nothing_to_judge(self):
        self.assertTrue(judge("")[1])
        self.assertTrue(judge(game(), "")[1])
        self.assertIn("1 matches could be compared", " ".join(judge(game(matches=1))[1]))

    def test_what_happens_before_the_player_comes_does_not_count(self):
        log = game(0.2, start=22)       # the door closes at 20 s and the player is hurt at 10 s
        with contextlib.redirect_stdout(io.StringIO()) as shown:
            conv.judge({"host": game(), "Axolotl": log})
        first, second = (ln for ln in shown.getvalue().split("\n") if ln.startswith("Axolotl, match"))
        self.assertIn(" 0 losses of health by players, 0 door uses", first)
        self.assertIn(" 1 losses of health by players, 2 door uses", second)

    def test_no_door_used_and_nobody_hurt(self):
        def calm(match, t, characters, door):
            door[:] = [False, 0.0]
            characters["1"] = (0, 100.0, *characters["1"][2:])
        problems, unsure = judge(game(0.2, change=calm), game(change=calm))
        self.assertEqual([], problems)
        self.assertEqual({"no door was used", "no player lost health"}, set(unsure))


class ReadAgainTest(unittest.TestCase):
    COMMAND = f'Command Line: -ExecCmds="rixe.test.where, {conv.SHOW_CORRECTIONS}, rixe.net.LogStats 2"\n'
    NETWORK = "LogRixeNet: NetStats role=client conn=1 rtt_ms={} jitter_ms=1 in_loss_pct=0 out_loss_pct=0 in_lost=0 out_lost=0 in_pkts=99 out_pkts=99\n"
    PUT_BACK = "LogNetPlayerMovement: Warning: *** Client: Error for BP_ShooterCharacter_C_1 at 1.0 is 90.0\n"

    def read(self, change=lambda folder: None) -> tuple[int, str]:
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            for player, log in (("host", game()), ("Axolotl", game(0.2)), ("Quetzal", game(0.02)), ("Ocelot", game(0.1, start=12))):
                header = "" if player == "host" else self.COMMAND + self.NETWORK.format(300 if player == "Axolotl" else 20) * 5
                (folder / f"{player}.log").write_text(header + log + "\n", encoding="utf-8")
            change(folder)
            shown = io.StringIO()
            with patch("sys.argv", ["x", "--read", name]), contextlib.redirect_stdout(shown), contextlib.redirect_stderr(shown):
                return conv.main(), shown.getvalue()

    @staticmethod
    def append(name: str, content: str):
        def change(folder: Path) -> None:
            with (folder / name).open("a", encoding="utf-8") as log:
                log.write(content)
        return change

    def replace(self, player: str, old: str, new: str):
        def change(folder: Path) -> None:
            path = folder / f"{player}.log"
            log = path.read_text(encoding="utf-8")
            self.assertIn(old, log)
            path.write_text(log.replace(old, new), encoding="utf-8")
        return change

    def test_good_run(self):
        code, shown = self.read()
        self.assertEqual(0, code, shown)

    def test_missing_log(self):
        for player in ("host", *conv.EVERYONE):
            with self.subTest(player=player):
                code, shown = self.read(lambda folder: (folder / f"{player}.log").unlink())
                self.assertEqual(conv.INCONCLUSIVE, code, shown)
                self.assertIn(f"{player} wrote no line", shown)

    def test_missing_perfect_network_correction_count(self):
        for command in ("", "p.NetShowCorrections 0", "p.NetShowCorrections 10"):
            with self.subTest(command=command):
                code, shown = self.read(self.replace("Quetzal", conv.SHOW_CORRECTIONS, command))
                self.assertEqual(conv.INCONCLUSIVE, code, shown)
                self.assertIn("Quetzal: corrections not recorded", shown)

    def test_every_player_needs_client_stats(self):
        for player in conv.EVERYONE:
            with self.subTest(player=player):
                code, shown = self.read(self.replace(player, "role=client", "role=server"))
                self.assertEqual(conv.INCONCLUSIVE, code, shown)
                self.assertIn(f"{player}: no usable client NetStats", shown)

    def test_missing_warmup_only_or_invalid_stats_are_inconclusive(self):
        row = self.NETWORK.format(20)
        for bad in ("", row * 3, self.NETWORK.format("1..2") * 5, self.NETWORK.format("9" * 400) * 5):
            with self.subTest(sample=bad[:65]):
                code, shown = self.read(self.replace("Ocelot", row * 5, bad))
                self.assertEqual(conv.INCONCLUSIVE, code, shown)
                self.assertIn("Ocelot: no usable client NetStats", shown)

    def test_invalid_stats_do_not_hide_a_failure(self):
        def change(folder: Path) -> None:
            self.replace("Ocelot", "jitter_ms=1", "jitter_ms=.")(folder)
            self.append("Quetzal.log", self.PUT_BACK * 101)(folder)
        code, shown = self.read(change)
        self.assertEqual(1, code, shown)
        self.assertIn("Quetzal: put back at another place by the host 101 times", shown)
        self.assertIn("Ocelot: no usable client NetStats", shown)

    def test_line_cut_when_the_game_was_closed(self):
        code, shown = self.read(self.append("Quetzal.log", "LogRixeTest: Where: clock=1064.900 time=29.90 c1,0,60,Ri"))
        self.assertEqual(0, code, shown)

    def test_run_that_failed_stays_failed(self):
        code, shown = self.read(self.append(conv.FAILURE, "not reached: both players followed a restart"))
        self.assertEqual(1, code, shown)
        self.assertIn("not reached: both players followed a restart", shown)

    def test_lost_connection(self):
        code, shown = self.read(self.append("Quetzal.log", "LogNet: Warning: UNetConnection::Tick: Connection TIMED OUT.\n"))
        self.assertEqual(1, code, shown)
        self.assertIn("Quetzal lost the connection", shown)

    def test_corrected_places_are_counted_only_when_the_game_wrote_them(self):
        self.assertIsNone(conv.corrections(self.PUT_BACK))
        self.assertEqual(0, conv.corrections(self.COMMAND))
        self.assertEqual(2, conv.corrections(f"Command Line: -ExecCmds={conv.SHOW_CORRECTIONS}\n" + 2 * self.PUT_BACK))

    def test_player_with_a_perfect_network_put_back_too_often(self):
        def often(name: str, times: int) -> tuple[int, str]:
            return self.read(self.append(f"{name}.log", times * self.PUT_BACK))
        code, shown = often("Quetzal", conv.MAX_CORRECTIONS + 1)
        self.assertEqual(1, code, shown)
        self.assertIn("Quetzal: put back at another place", shown)
        self.assertEqual(0, often("Quetzal", conv.MAX_CORRECTIONS)[0])
        self.assertEqual(0, often("Axolotl", conv.MAX_CORRECTIONS + 1)[0])      # the bad network explains it


if __name__ == "__main__":
    unittest.main()

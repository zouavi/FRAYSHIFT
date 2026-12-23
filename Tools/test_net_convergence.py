#!/usr/bin/env python3
"""Portable tests of the judgement of net_convergence_test.py: made-up matches, no game."""
from __future__ import annotations

import contextlib
import io
import unittest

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


def game(delay: float = 0.0, matches: int = 2, length: float = 30.0, change=None, start: float = 0.0, own: str = "1") -> str:
    """The log of one game. "change" may modify what it sees: change(match, time, characters, door)."""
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
            out.append(line(1000 + match * (length + 5) + t, t, characters, f"dDoor,{int(door[0])},{door[1]:.1f}", own))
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

    def test_negative_places_and_no_weapon(self):
        read = conv.samples("Where: clock=1.000 time=2.00 c17,1,-1,none,-12,-3400,88")
        self.assertEqual(conv.Character(1, -1.0, "none", (-12.0, -3400.0, 88.0)), read[0].characters["17"])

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

    def test_nothing_to_judge(self):
        self.assertTrue(judge("")[1])
        self.assertTrue(judge(game(), "")[1])
        self.assertIn("1 matches could be compared", " ".join(judge(game(matches=1))[1]))

    def test_no_door_used_and_nobody_hurt(self):
        def calm(match, t, characters, door):
            door[:] = [False, 0.0]
            characters["1"] = (0, 100.0, *characters["1"][2:])
        problems, unsure = judge(game(0.2, change=calm), game(change=calm))
        self.assertEqual([], problems)
        self.assertEqual({"no door was used", "no player lost health"}, set(unsure))


if __name__ == "__main__":
    unittest.main()

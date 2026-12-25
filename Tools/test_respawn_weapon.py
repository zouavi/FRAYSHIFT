"""Portable coverage of the verdicts of respawn_weapon_test.py."""
import unittest

import respawn_weapon_test as runner


def hands(pawn, name="Victim1", local=1, alive=1, weapon="BP_Rifle_C", owned=1, shown=1, arms=1, body=1):
    return (f"LogRixeTest: Hands: {name} pawn={pawn} local={local} alive={alive} weapon={weapon} "
            f"owned={owned} shown={shown} arms={arms} body={body}\n")


class RespawnWeapon(unittest.TestCase):
    def test_verdict_needs_the_race(self):
        self.assertEqual(runner.verdict(True, 2), ("PASSED", 0))
        self.assertEqual(runner.verdict(True, 0)[1], 3)
        self.assertEqual(runner.verdict(False, 2), ("FAILED", 1))

    def test_weapon_in_every_life(self):
        log = hands(1) * 3 + hands(1, alive=0, weapon="none") + hands(2, weapon="none", owned=0) + hands(2) * 2
        self.assertEqual(runner.empty_hands(log, True), [])
        self.assertEqual(runner.seen_lives(log), 2)

    def test_empty_hands(self):
        for bad in ({"weapon": "none"}, {"owned": 0}, {"shown": 0}, {"arms": 0}, {"body": 0}):
            log = hands(1) * 3 + hands(2, **bad) * 3
            self.assertEqual(len(runner.empty_hands(log, True)), 1, bad)

    def test_others(self):
        log = hands(1) + hands(5, "Bot 2", 0, arms=0) * 2
        self.assertEqual(runner.empty_hands(log, False), [])
        self.assertEqual(len(runner.empty_hands(log + hands(6, "Bot 3", 0, body=0) * 2, False)), 1)

    def test_short_life_is_not_counted(self):
        self.assertEqual(runner.seen_lives(hands(1) + hands(2) * 2), 1)

    def test_early_weapon(self):
        self.assertEqual(len(runner.EARLY.findall(
            "LogRixeWeapon: BP_Rifle_C_3 arrived before its player BP_ShooterCharacter_C_4: owner set\n")), 1)


if __name__ == "__main__":
    unittest.main()

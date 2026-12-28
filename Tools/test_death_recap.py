"""Portable coverage of the verdicts of death_recap_test.py and of the recap check of match_rules_test.py."""
import unittest

import death_recap_test as runner
import match_rules_test as rules

HITS = ("rixe.test.hurt Victim1: 30 from Bot_2 (team 1)\n"
        "rixe.test.hurt Victim1: 5000 from Bot_3 (team 1)\n")
DEATH = "LogRixeScore: Death of Victim1 (team 0) by Bot_3 (team 1): outcome 0.\n"
SHOWN = ("LogRixeRecap: Death recap shown: Dernier coup : Bot_3 (arme inconnue) | "
         "-3.0 s   Bot_2 (arme inconnue)   -30 PV   ~14 m | -0.0 s   Bot_3 (arme inconnue)   -70 PV   ~9 m | "
         "PV perdus : Bot_3 70, Bot_2 30\n")


class DeathRecap(unittest.TestCase):
    def ok(self, shown=SHOWN, host=HITS + DEATH):
        return bool(runner.victim_recap(host, shown))

    def test_true_recap(self):
        self.assertTrue(self.ok())
        # An earlier death of the victim has its own recap.
        self.assertTrue(self.ok("Death recap shown: Dernier coup : chute ou décor\n" + SHOWN,
                                DEATH.replace("Bot_3", "-") + HITS + DEATH))

    def test_wrong_recap(self):
        self.assertFalse(self.ok(""))
        self.assertFalse(self.ok(SHOWN.replace("coup : Bot_3", "coup : Bot_2")))
        self.assertFalse(self.ok(SHOWN.replace("coup : Bot_3 (arme inconnue)", "coup : Bot_3 (AR)")))
        self.assertFalse(self.ok(SHOWN.replace("-30 PV", "-31 PV")))
        self.assertFalse(self.ok(SHOWN.replace("-70 PV", "-5000 PV")))
        self.assertFalse(self.ok(SHOWN.replace("-3.0 s", "-0.1 s")))
        self.assertFalse(self.ok(host=HITS + DEATH.replace("by Bot_3", "by Bot_2")))
        self.assertFalse(self.ok(host=HITS))

    def test_localized_recaps_preserve_semantics(self):
        en = SHOWN.replace("Dernier coup : ", "Final hit: ").replace("arme inconnue", "unknown weapon").replace(" PV", " HP").replace("PV perdus", "HP lost")
        zh = SHOWN.replace("Dernier coup : Bot_3 (arme inconnue)", "最后一击：Bot_3（未知武器）").replace("arme inconnue", "未知武器").replace(" PV", " 生命值").replace("PV perdus", "损失生命值")
        for shown in (en, zh):
            with self.subTest(shown=shown):
                self.assertTrue(self.ok(shown))
                self.assertFalse(self.ok(shown.replace("-30", "-31")))
                self.assertFalse(self.ok(shown.replace("Bot_3", "Bot_X")))

    def test_one_recap_per_death(self):
        self.assertTrue(runner.one_recap_per_death(DEATH, SHOWN, "Victim1"))
        self.assertTrue(runner.one_recap_per_death(DEATH, "", "Witness1"))
        self.assertFalse(runner.one_recap_per_death(DEATH, SHOWN, "Witness1"))
        self.assertFalse(runner.one_recap_per_death(DEATH, SHOWN * 2, "Victim1"))


class RecapWeapons(unittest.TestCase):
    MATCH = ("Gun Game death: Ana by Bob with AR, counted 1; killer step 2,\n"
             "Gun Game death: Ana by - with None, counted 0; killer step 0,\n")
    CLIENT = ("[F Ana K0 D1 local]\nDeath recap shown: Dernier coup : Bob (AR) | -0.0 s   Bob (AR)   -40 PV\n"
              "Death recap shown: Dernier coup : Bot_1 (SMG) | -0.0 s   Bot_1 (SMG)   -40 PV\n")

    def test_the_weapon_of_the_kill_is_shown(self):
        self.assertTrue(rules.recaps_agree(self.MATCH, [self.CLIENT]))

    def test_hit_zone_preserves_weapon_check(self):
        for suffix in ("tête", "corps", "explosion"):
            with self.subTest(suffix=suffix):
                client = self.CLIENT.replace("Bob (AR)", f"Bob (AR, {suffix})")
                self.assertTrue(rules.recaps_agree(self.MATCH, [client]))
                self.assertFalse(rules.recaps_agree(self.MATCH, [client.replace("AR,", "SMG,")]))

    def test_localized_zones_preserve_weapon_check(self):
        en = self.CLIENT.replace("Dernier coup : ", "Final hit: ")
        zh = self.CLIENT.replace("Dernier coup : Bob (AR)", "最后一击：Bob（AR）").replace("Dernier coup : Bot_1 (SMG)", "最后一击：Bot_1（SMG）")
        for client, before, after in ((en,"Bob (AR)","Bob (AR, body)"),(en,"Bob (AR)","Bob (AR, headshot)"),(zh,"Bob（AR）","Bob（AR，身体）"),(zh,"Bob（AR）","Bob（AR，爆头）")):
            with self.subTest(after=after):
                self.assertTrue(rules.recaps_agree(self.MATCH,[client.replace(before,after)]))
                self.assertFalse(rules.recaps_agree(self.MATCH,[client.replace(before,after.replace("AR","SMG"))]))

    def test_wrong_weapon_missing_recap_or_no_kill(self):
        self.assertFalse(rules.recaps_agree(self.MATCH, [self.CLIENT.replace("Bob (AR)", "Bob (SMG)")]))
        self.assertFalse(rules.recaps_agree(self.MATCH * 2, [self.CLIENT]))
        self.assertFalse(rules.recaps_agree("", [self.CLIENT]))


if __name__ == "__main__":
    unittest.main()

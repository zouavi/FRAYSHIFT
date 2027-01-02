"""Synthetic log-only tests: no game or network needed."""
import unittest
import check_live_class_timing as proof


def log(t, body):
    return f"[2027.01.01-14.02.{t}][  4]LogRixeTest: {body}\n"


def hands(t, pawn="10", item="Old", alive="1", local="1", owned="1"):
    return log(t, f"Hands: Synthetic pawn={pawn} local={local} alive={alive} weapon={item} owned={owned} shown=1 arms=1 body=1")


def click(t="19:276"):
    return log(t, "rixe.test.ui: click Class 02 -> done")


class TimingProofTests(unittest.TestCase):
    def evaluate(self, events):
        return proof.evaluate(events, "Class 02", "Old", "New")

    def test_same_live_pawn_change(self):
        self.assertEqual(self.evaluate([hands("18:352"), click(), hands("19:361", item="New")]), (proof.SAME_LIFE, .085))

    def test_actual_different_pawn_observation(self):
        self.assertEqual(self.evaluate([hands("18:352"), click(), hands("19:361"), hands("20:361", alive="0"),
                                        hands("21:276", pawn="11", item="New")]), (proof.DIFFERENT_LIFE, 2.0))

    def test_same_pawn_after_reported_death_not_same_life_proof(self):
        self.assertEqual(self.evaluate([hands("18:352"), click(), hands("19:361", alive="0"),
                                        hands("20:361", item="New")])[0], proof.INCONCLUSIVE)

    def test_duplicate_click_or_no_prior_refused(self):
        for events in ([click(), hands("19:361", item="New")],
                       [hands("18:352"), click(), hands("19:361", item="New"), click("20:000")]):
            self.assertEqual(self.evaluate(events)[0], proof.INCONCLUSIVE)

    def test_nonlocal_and_ownership_not_evidence(self):
        for report in (hands("19:361", item="New", local="0"), hands("19:361", item="New", owned="0")):
            self.assertEqual(self.evaluate([hands("18:352"), click(), report])[0], proof.INCONCLUSIVE)

    def test_sparse_or_out_of_order_not_evidence(self):
        for report in (hands("23:361", item="New"), hands("19:100", item="New")):
            self.assertEqual(self.evaluate([hands("18:352"), click(), report])[0], proof.INCONCLUSIVE)

    def test_different_previous_or_intermediate_item_refused(self):
        self.assertEqual(self.evaluate([hands("18:352", item="Other"), click(), hands("19:361", item="New")])[0], proof.INCONCLUSIVE)
        self.assertEqual(self.evaluate([hands("18:352"), click(), hands("19:361", item="Other"),
                                        hands("20:100", item="New")])[0], proof.INCONCLUSIVE)


class NaturalBotRespawnTests(unittest.TestCase):
    @staticmethod
    def event(t, category, text):
        return f"[2027.01.01-14.02.{t}][  4]{category}: {text}\n"

    def valid(self):
        return [log("18:352", "Report: world=10 mode=alone map=Lvl_Synthetic time=18 pawn=Pawn_C team=0 widgets[] at=0,0,0"),
                log("18:352", "Report: players=1 [Synthetic:pawn:team0]"), hands("18:352"), click(), hands("19:361"),
                self.event("20:000", "LogRixeWeapon", "BP_ShooterCharacter_C_1 took Pistol_30: index 1 -> 2 for everybody"),
                hands("20:361", item="Pistol"),
                self.event("21:000", "LogRixeScore", "Death of Synthetic (team 0) by - (team 1): outcome 0."),
                hands("21:276", item="Pistol", alive="0"),
                self.event("22:000", "LogRixeSpawn", "Spawn: player team 0, Synthetic location"),
                hands("22:276", pawn="11", item="New")]

    def evaluate(self, events):
        return proof.evaluate_natural(events, "Class 02", "Old", "New")

    def test_natural_death_with_explicit_pickup(self):
        self.assertEqual(self.evaluate(self.valid()), (proof.NATURAL_RESPAWN, 3.0))
        events = [row for row in self.valid() if "LogRixeWeapon:" not in row]
        events = [row.replace("weapon=Pistol", "weapon=Old") for row in events]
        self.assertEqual(self.evaluate(events), (proof.NATURAL_RESPAWN, 3.0))

    def test_no_pickup_no_death_no_spawn_is_inconclusive(self):
        for marker in ("LogRixeWeapon:", "LogRixeScore:", "LogRixeSpawn:", "alive=0", "weapon=Old owned=1 shown=1 arms=1 body=1"):
            with self.subTest(marker=marker):
                self.assertEqual(self.evaluate([r for r in self.valid() if marker not in r])[0], proof.INCONCLUSIVE)

    def test_wrong_pickup_or_wrong_death_actor_or_team(self):
        for old, new in (("took Pistol_30", "took Other_30"), ("Death of Synthetic", "Death of SomebodyElse"),
                         ("by - (team 1)", "by - (team 0)"), ("Spawn: player team 0", "Spawn: player team 1")):
            self.assertEqual(self.evaluate([r.replace(old, new) for r in self.valid()])[0], proof.INCONCLUSIVE)

    def test_remote_or_multiplayer_refused(self):
        for old, new in (("mode=alone", "mode=client"), ("players=1", "players=2")):
            self.assertEqual(self.evaluate([r.replace(old, new) for r in self.valid()])[0], proof.INCONCLUSIVE)
        changed = self.valid()
        changed.insert(6, log("20:100", "Report: world=99 mode=alone map=Lvl_Synthetic time=20 pawn=Pawn_C team=0 widgets[] at=0,0,0"))
        self.assertEqual(self.evaluate(changed)[0], proof.INCONCLUSIVE)

    def test_early_target_duplicate_click_artificial_damage_and_restart_refused(self):
        for extra in (hands("19:500", item="New"), click("19:500"), log("19:500", "rixe.test.after 2: rixe.test.hurt Synthetic 1"),
                      self.event("19:500", "LogRixeMatch", "Match restart: players stay connected")):
            changed = self.valid()
            changed.insert(5, extra)
            self.assertEqual(self.evaluate(changed)[0], proof.INCONCLUSIVE)

    def test_sample_gap_or_other_local_name_refused(self):
        for old, new in (("22:276", "24:900"), ("Hands: Synthetic pawn=11", "Hands: Other pawn=11")):
            self.assertEqual(self.evaluate([r.replace(old, new) for r in self.valid()])[0], proof.INCONCLUSIVE)


if __name__ == "__main__":
    unittest.main()

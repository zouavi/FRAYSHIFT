#!/usr/bin/env python3
"""Portable tests of Tools/packaged_join_restart_test.py: reading the logs and the verdict."""
import unittest

from packaged_join_restart_test import Join, client_parts, host_joins, judge, read_client

REPORT = "LogRixeTest: Report: world=1 mode=client map=Arena time=9 pawn={} team=1 widgets[{}] at=1,2,3"
CONTROLLER = "LogRixeTest: Controller: BP_PC_C_1 player=1 play=1 pawn=1 widgets=2"


def good(delay: float, orphans: int = 0) -> Join:
    return Join(delay, orphans=orphans, pawn=True, controllers=1, widgets=frozenset({"HUD=1", "Score=1"}))


class Reading(unittest.TestCase):
    def test_race_belongs_to_the_last_login(self):
        log = "\n".join(["rixe.test.restartonjoin: login 1, restart after -1.00 s",
                         "rixe.test.restartonjoin: login 2, restart after 0.10 s",
                         "LogNet: Client joined but was sent to another level."])
        self.assertEqual([(j.delay, j.race) for j in host_joins(log)], [(-1.0, False), (0.1, True)])

    def test_client_log_is_cut_at_each_welcome(self):
        self.assertEqual(client_parts("x\nWelcomed by server\na\nb\nWelcomed by server\nc"), [["a", "b"], ["c"]])

    def test_the_last_report_counts(self):
        join = Join(0.1)
        read_client(join, ["Controller A was replaced by B before it began play: kept.",
                           "Widget HUD_1 was built for a controller replaced by B: removed.", "Error: Accessed None trying",
                           CONTROLLER, CONTROLLER, REPORT.format("none", ""),
                           CONTROLLER, REPORT.format("BP_C", "HUD=1 Score=1")])
        self.assertEqual((join.orphans, join.old_huds, len(join.errors), join.pawn, join.controllers), (1, 1, 1, True, 1))
        self.assertEqual(join.widgets, {"HUD=1", "Score=1"})


class Verdict(unittest.TestCase):
    def test_passed_needs_the_race(self):
        self.assertEqual(judge([good(-1), good(0.1, 1)], 2, 1)[0], "PASSED")
        self.assertEqual(judge([good(-1), good(0.1)], 2, 1)[0], "INCONCLUSIVE")

    def test_the_old_hud_can_be_wanted(self):
        seen = good(0.1, 1)
        seen.old_huds = 2
        self.assertEqual(judge([good(-1), seen], 2, 1, 1)[0], "PASSED")
        self.assertEqual(judge([good(-1), good(0.1, 1)], 2, 1, 1)[0], "INCONCLUSIVE")

    def test_defects_fail(self):
        for change in ({"pawn": False}, {"controllers": 2}, {"widgets": frozenset({"HUD=1"})},
                       {"widgets": frozenset({"HUD=2", "Score=1"})}, {"errors": ["x"]},
                       {"net_errors": ["x"]}):
            bad = good(0.1, 1)
            for name, value in change.items():
                setattr(bad, name, value)
            self.assertEqual(judge([good(-1), bad], 2, 1)[0], "FAILED", change)

    def test_a_missing_join_or_control_fails(self):
        self.assertEqual(judge([good(-1)], 2, 0)[0], "FAILED")
        self.assertEqual(judge([good(0.1, 1)], 1, 1)[0], "FAILED")

    def test_a_passing_widget_of_one_control_is_not_wanted(self):
        control = good(-1)
        control.widgets |= {"Message=1"}
        self.assertEqual(judge([control, good(0.1, 1), good(-1)], 3, 1)[0], "PASSED")


if __name__ == "__main__":
    unittest.main()

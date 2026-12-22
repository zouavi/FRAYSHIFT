"""The rules of the field-of-view test, on made-up measures."""
import math
import unittest

from fov_test import RUNS, check, views


def view(value, aspect=16 / 9, sideways=None):
    """A right screen: the setting is the sideways field at 16:9, and the height stays the same on other shapes."""
    half = math.tan(math.radians(sideways or value) / 2) / (16 / 9)
    return {"value": value, "camera": value, "sideways": math.degrees(2 * math.atan(half * aspect)),
            "height": math.degrees(2 * math.atan(half)), "width": 540 * aspect, "lines": 540}


def good():
    return {"new_player": [view(70), view(120)], "wide": [view(120), view(120, sideways=60), view(120)],
            "ultrawide": [view(120, 1260 / 540)], "square": [view(120, 4 / 3), view(120, 4 / 3), view(70, 4 / 3)],
            "after_low": [view(70), view(70, sideways=40), view(70)]}


class FovRulesTest(unittest.TestCase):
    def failed(self, runs):
        return {name for name, ok in check(runs).items() if not ok}

    def test_right_screens_pass(self):
        self.assertEqual(self.failed(good()), set())
        self.assertEqual(set(good()), {name for name, *_ in RUNS})

    def test_each_fault_is_seen(self):
        for run, index, wrong, name in (
                ("new_player", 0, view(90), "new_player_70"),
                ("wide", 0, view(70), "120_kept_after_a_restart"),
                ("wide", 1, view(120), "aiming_narrows"),
                ("wide", 2, view(120, sideways=60), "aiming_off_restores"),
                ("ultrawide", 0, view(120, 1260 / 540, 100), "same_height_on_21_9"),
                ("square", 0, view(120, 4 / 3, 100), "same_height_on_4_3"),
                ("square", 1, view(200 - 21, 4 / 3), "200_becomes_120"),
                ("after_low", 0, view(10), "10_becomes_70"),
                ("after_low", 1, view(70, sideways=75), "aiming_narrows_at_70"),
                ("after_low", 2, view(70, sideways=40), "aiming_off_restores_at_70"),
                ("ultrawide", 0, view(120), "window_shapes")):
            runs = good()
            runs[run][index] = wrong
            self.assertIn(name, self.failed(runs), name)

    def test_a_missing_measure_fails(self):
        runs = good()
        runs["wide"].pop()
        self.assertEqual(check(runs), {"every_measure_made": False})

    def test_reads_the_log_line(self):
        line = "LogRixeTest: rixe.test.fov: value 120.00, camera 120.00, sideways 120.00, height 88.51, screen 960x540"
        self.assertEqual(views(line + "\nrixe.test.fov: value 70.00, no view"),
                         [{"value": 120, "camera": 120, "sideways": 120, "height": 88.51, "width": 960, "lines": 540}])


if __name__ == "__main__":
    unittest.main()

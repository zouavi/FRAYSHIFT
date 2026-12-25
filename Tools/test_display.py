"""The rules of the display-change test, on made-up logs."""
import unittest

from display_test import KEPT, LARGER, RESTORED, START, check, runs, states

SCREEN = "1920 1080"


def line(screen, saved, waiting=0):
    return f"LogRixeTest: rixe.test.display: screen {screen}, settings {saved}, waiting {waiting}"


def good():
    borderless, full = f"borderless {SCREEN}", f"fullscreen {SCREEN}"
    return {
        "no_answer": [line(START, full), line(START, full, 1), line(LARGER, START, 1), line(START, START)],
        "keep": [line(START, START, 1), line(KEPT, KEPT), line(KEPT, KEPT)],
        "restart": [line(KEPT, KEPT), line(KEPT, KEPT, 1), line(borderless, KEPT, 1)],
        "after_stop": [RESTORED, line(KEPT, KEPT)],
        "refuse": [line(KEPT, KEPT, 1), line(full, KEPT, 1), line(KEPT, KEPT), line(KEPT, KEPT)],
    }


class DisplayRulesTest(unittest.TestCase):
    def failed(self, logs):
        return {name for name, ok in check({k: "\n".join(v) for k, v in logs.items()}, SCREEN).items() if not ok}

    def test_right_runs_pass(self):
        self.assertEqual(self.failed(good()), set())
        self.assertEqual(set(good()), {name for name, *_ in runs(SCREEN)})

    def test_each_fault_is_seen(self):
        for run, index, wrong, name in (
                ("no_answer", 0, line(LARGER, START), "starts_in_the_window"),
                ("no_answer", 2, line(START, START, 1), "attempt_is_shown"),
                ("no_answer", 2, line(LARGER, LARGER, 1), "attempt_is_not_saved"),
                ("no_answer", 3, line(LARGER, LARGER), "no_answer_brings_the_old_one_back"),
                ("no_answer", 3, line(START, LARGER), "no_answer_brings_the_old_one_back"),
                ("keep", 2, line(KEPT, START), "kept_is_saved"),
                ("restart", 0, line(START, START), "kept_after_a_restart"),
                ("restart", 2, line(KEPT, KEPT, 1), "borderless_fills_the_screen"),
                ("after_stop", 1, line(f"borderless {SCREEN}", KEPT), "old_one_after_a_stop"),
                ("after_stop", 0, "", "old_one_after_a_stop"),
                ("refuse", 1, line(KEPT, KEPT, 1), "fullscreen_is_shown"),
                ("refuse", 3, line(f"fullscreen {SCREEN}", KEPT), "refused_brings_the_old_one_back")):
            with self.subTest(name=name, wrong=wrong):
                logs = good()
                logs[run][index] = wrong
                self.assertEqual(self.failed(logs), {name})

    def test_a_repair_on_a_normal_start_is_a_fault(self):
        logs = good()
        logs["restart"].append(RESTORED)
        self.assertEqual(self.failed(logs), {"no_repair_on_a_normal_start"})

    def test_a_missing_measure_fails(self):
        logs = good()
        logs["keep"].pop()
        self.assertEqual(self.failed(logs), {"every_measure_made"})
        self.assertEqual(self.failed({}), {"every_measure_made"})

    def test_a_measure_is_read(self):
        self.assertEqual(states(line(START, KEPT, 1)), [(START, KEPT, True)])


if __name__ == "__main__":
    unittest.main()

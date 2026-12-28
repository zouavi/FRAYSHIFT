"""Portable tests for the connection warning checks of net_conditions_test.py (no Unreal needed)."""
import unittest

from net_conditions_test import warning_problems, warnings

LOSS = "LogRixeNet: Connection warning: CONNEXION INSTABLE : DONNÉES PERDUES"
END = "LogRixeNet: Connection warning: none"
SILENT = "LogRixeNet: Connection warning: L'HÔTE NE RÉPOND PLUS"


class ConnectionWarning(unittest.TestCase):
    def test_reads_warnings_in_a_part_of_the_log(self):
        log = "\n".join([LOSS, END, SILENT])
        self.assertEqual(warnings(log, 0, 2), ["CONNEXION INSTABLE : DONNÉES PERDUES"])
        self.assertEqual(warnings(log, 2), ["L'HÔTE NE RÉPOND PLUS"])

    def test_expected_run(self):
        self.assertEqual(warning_problems("bad", ["x"], [], ["L'HÔTE NE RÉPOND PLUS"]), [])

    def test_localized_silent_host(self):
        for warning in ("HOST NOT RESPONDING", "房主无响应"):
            with self.subTest(warning=warning):
                self.assertEqual(warning_problems("bad", ["x"], [], [warning]), [])
                self.assertTrue(warning_problems("bad", ["x"], [], [warning + "? "]))

    def test_missing_or_wrong_warnings(self):
        self.assertEqual(len(warning_problems("bad", [], ["x"], [])), 3)

    def test_no_warning_required_without_bad_network(self):
        self.assertEqual(warning_problems("none", [], [], ["L'HÔTE NE RÉPOND PLUS"]), [])


if __name__ == "__main__":
    unittest.main()

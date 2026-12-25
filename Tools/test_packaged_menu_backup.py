"""Portable checks of the readings of packaged_menu_backup_test.py (no game needed)."""
import unittest

import packaged_menu_backup_test as menu

LOG = """\
[x]LogRixeTest: rixe.test.ui: menu -> done
[x]LogRixeTest: rixe.test.ui: crosshair (Shape=Cross,Size=6)
[x]LogRixeTest: rixe.test.ui: sounds Choices=(0,1) bIndicator=True
[x]LogRixeTest: rixe.test.ui: prefs -> done
[x]LogRixeTest: rixe.test.ui: reads: Mot de passe incorrect ou code modifie.
[x]LogRixeTest: rixe.test.ui: until Mot de passe incorrect -> done
[x]LogRixeTest: rixe.test.ui: click Retour -> FAILED
"""


class Readings(unittest.TestCase):
    def test_a_refused_step_is_seen(self):
        self.assertEqual(menu.failed_steps(LOG), ["click Retour"])

    def test_reads_the_settings(self):
        self.assertEqual(menu.prefs(LOG), [("(Shape=Cross,Size=6)", "Choices=(0,1) bIndicator=True")])

    def test_reads_what_the_page_says(self):
        self.assertEqual(menu.shown(LOG), ["Mot de passe incorrect ou code modifie."])

    def test_a_step_holds_no_comma(self):
        """A comma would end the command on the command line of the game."""
        for step in menu.ui(*menu.page(menu.NAME, f"{menu.FRIEND}~{menu.FRIEND_ID}")):
            self.assertNotIn(",", step)


if __name__ == "__main__":
    unittest.main()

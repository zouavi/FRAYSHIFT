import re
import unittest
from net_capacity_test import MATCH_FULL_MESSAGE


class MatchFullMessage(unittest.TestCase):
    def test_exact_localized_message(self):
        for message in ("Partie complète : il n'y a plus de place.", "Match full.", "对局已满。"):
            with self.subTest(message=message):
                self.assertEqual(len(re.findall(MATCH_FULL_MESSAGE, "LogRixeCode: Network error shown to the player: " + message + "\nother")), 1)

    def test_unrelated_or_missing_message_rejected(self):
        for line in ("Server full.", "Network error shown to the player: Match full. Other error", "Network error shown to the player: Match not full.", "Network error shown to the player: Server unavailable."):
            self.assertFalse(re.findall(MATCH_FULL_MESSAGE,line))

"""Synthetic match-evidence fixtures and isolation regression, no game process."""
import hashlib
import subprocess
import sys
import unittest
from pathlib import Path

def matches_file(*rows: str) -> bytes:
    body = "RIXE-MATCHES 2\non\t1\n" + "".join(row.replace(" ", "\t") + "\n" for row in rows)
    return (body + "SHA256 " + hashlib.sha256(body.encode()).hexdigest() + "\n").encode()


class OfflineIsolation(unittest.TestCase):
    def test_j08_import_does_not_load_runners(self):
        code = """
import sys
import verify_shipping_match_evidence as tool
assert tool.template()['schema'] == 1
assert not ({'net_domination_xp_test', 'packaged_match_history_test', 'packaged_kill_xp_test', 'match_rules_test'} & set(sys.modules))
"""
        result = subprocess.run([sys.executable, '-B', '-c', code], cwd=Path(__file__).parent,
                                capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stderr)

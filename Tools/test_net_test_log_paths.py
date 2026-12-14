"""Portable regressions for network-test log path allocation."""
import tempfile
import unittest
from pathlib import Path

from net_test_log_paths import plan_log_paths


class LogPathTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.logs = Path(self.tmp.name)

    def test_automatic_tags_are_distinct(self):
        first = plan_log_paths(self.logs, None)
        second = plan_log_paths(self.logs, None)
        self.assertEqual(len(set(first + second)), 8)
        self.assertTrue(all(p.parent == self.logs for p in first + second))

    def test_explicit_tag(self):
        self.assertEqual([p.name for p in plan_log_paths(self.logs, "run-01")],
                         ["run-01_host.log", "run-01_clientA.log", "run-01_clientB.log", "run-01_clientA2.log"])

    def test_existing_evidence_is_preserved(self):
        for index in range(4):
            tag = f"old-{index}"
            path = plan_log_paths(self.logs, tag)[index]
            with self.subTest(path=path.name):
                path.write_bytes(b"previous evidence")
                with self.assertRaises(ValueError):
                    plan_log_paths(self.logs, tag)
                self.assertEqual(path.read_bytes(), b"previous evidence")

    def test_invalid_tags(self):
        for tag in ("", "../outside", "a/b", "a\\b", "a b", "a:stream", "é", "x" * 65):
            with self.subTest(tag=tag), self.assertRaises(ValueError):
                plan_log_paths(self.logs, tag)

    def test_remote_existing_host_log_is_preserved(self):
        host = self.logs / "vm_host.log"
        host.write_bytes(b"remote evidence")
        self.assertEqual(plan_log_paths(self.logs, "fresh", host)[0], host)
        self.assertEqual(host.read_bytes(), b"remote evidence")

    def test_remote_host_alias_is_rejected(self):
        for name in ("clientA", "clientB", "clientA2"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                plan_log_paths(self.logs, "fresh", self.logs / f"fresh_{name}.log")

    def test_existing_directory_is_rejected(self):
        (self.logs / "fresh_clientB.log").mkdir()
        with self.assertRaises(ValueError):
            plan_log_paths(self.logs, "fresh")


if __name__ == "__main__":
    unittest.main()

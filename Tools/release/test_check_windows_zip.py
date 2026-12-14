"""Portable regression tests: python -m unittest discover -s Tools/release -p test_check_windows_zip.py"""
import hashlib
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from zipfile import ZipFile, ZipInfo

from check_windows_zip import audit_entries


SCRIPT = Path(__file__).with_name("check_windows_zip.py")


class PathsTest(unittest.TestCase):
    def audit(self, *names):
        return audit_entries(map(ZipInfo, names))

    def test_win64_staging(self):
        self.assertFalse(self.audit("Windows/fps.exe", "Windows/fps/Content/Paks/fps.pak",
                                    "Windows/Engine/Binaries/Win64/runtime.dll",
                                    "Windows/PLAYER_NOTICE.txt"))

    def test_private_artifacts(self):
        problems = self.audit("fps.exe", "fps/Saved/Config/a.ini", "trace.log",
                              "archive/.env.local", "archive/Career.TXT")
        self.assertEqual(problems["private or development-only path"], 4)

    def test_windows_spelling_and_duplicates(self):
        problems = self.audit("fps.exe", "Game/Data.bin", "game\\DATA.BIN", "notes. ")
        self.assertEqual(problems["duplicate Windows path"], 1)
        self.assertEqual(problems["invalid Windows path"], 1)

    def test_file_also_used_as_directory(self):
        self.assertIn("file also used as directory",
                      self.audit("fps.exe", "Game", "Game/Content/a.pak"))

    def test_cooked_parts_without_launcher(self):
        self.assertIn("missing fps.exe at archive root or inside one wrapper",
                      self.audit("fps/Binaries/Win64/fps-Win64-Shipping.exe"))

    def test_symbolic_link(self):
        entry = ZipInfo("linked-file")
        entry.external_attr = 0o120777 << 16
        self.assertEqual(audit_entries([ZipInfo("fps.exe"), entry])["symbolic link"], 1)


class CliTest(unittest.TestCase):
    def run_zip(self, entries, digest_matches=True):
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "release.zip"
            with ZipFile(path, "w") as archive:
                for name in entries:
                    archive.writestr(name, b"fixture")
            sha = hashlib.sha256(path.read_bytes()).hexdigest() if digest_matches else "0" * 64
            return subprocess.run([sys.executable, str(SCRIPT), str(path), "--sha256", sha],
                                  capture_output=True, text=True, check=False)

    def test_cli_pass(self):
        result = self.run_zip(["fps.exe"])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("payload contents and startup not checked", result.stdout)

    def test_cli_wrong_digest(self):
        result = self.run_zip(["fps.exe"], digest_matches=False)
        self.assertEqual(result.returncode, 1)
        self.assertIn("SHA-256 mismatch", result.stderr)

    def test_cli_no_paths_in_failure(self):
        result = self.run_zip(["fps.exe", "Saved/ExampleName.log"])
        self.assertEqual(result.returncode, 1)
        self.assertNotIn("ExampleName", result.stdout + result.stderr)

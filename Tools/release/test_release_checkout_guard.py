"""Windows regression of the release checkout boundaries, with no Unreal or live repo.

Each test creates a tiny independent Git repo and fake engine. The final checksum
test invokes only the actual PowerShell function ASTs, not the intervening gates.
No package, download, game, real key, publishing or shared lock is involved.
"""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import unittest

HERE = Path(__file__).resolve().parent
POWERSHELL = shutil.which("powershell.exe")
GIT = shutil.which("git")


@unittest.skipUnless(os.name == "nt" and POWERSHELL and GIT, "Windows PowerShell and Git required")
class CheckoutGuard(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.folder = Path(self.tmp.name)
        self.repo = self.folder / "repo"
        self.repo.mkdir()
        self.env = {**os.environ, "GIT_ALLOW_PROTOCOL": "none", "GIT_TERMINAL_PROMPT": "0",
                    "GIT_NO_LAZY_FETCH": "1"}
        self.release = self.repo / "Tools/release/make_release.ps1"
        self.release.parent.mkdir(parents=True)
        self.release.write_bytes((HERE / "make_release.ps1").read_bytes())
        (self.repo / "Tools/ue_lock.ps1").write_bytes((HERE.parent / "ue_lock.ps1").read_bytes())
        (self.repo / "fps.uproject").write_text("{}", encoding="ascii")
        (self.repo / ".gitignore").write_text("Saved/\n", encoding="ascii")
        self.git("init", "-q")
        self.git("add", ".")
        self.commit("initial")
        self.head = self.git("rev-parse", "HEAD")
        self.git("update-ref", "refs/remotes/origin/main", self.head)
        self.short = self.git("rev-parse", "--short=7", self.head)
        self.engine = self.folder / "fake-engine"
        self.batch = self.engine / "Engine/Build/BatchFiles/RunUAT.bat"
        self.batch.parent.mkdir(parents=True)
        python = self.engine / "Engine/Binaries/ThirdParty/Python3/Win64/python.exe"
        python.parent.mkdir(parents=True)
        python.write_bytes(b"not an executable; must never be reached")
        self.marker = self.folder / "fake-uat.txt"
        self.env.update(FIXTURE_REPO=str(self.repo), FIXTURE_MARKER=str(self.marker))
        self.out = self.folder / "output"
        self.lock = self.repo / "Saved/RixeTeam/ue.lock"

    def git(self, *args):
        return subprocess.run([GIT, "-C", str(self.repo), "-c", "core.autocrlf=false", *args],
                              check=True, capture_output=True, text=True, env=self.env).stdout.strip()

    def commit(self, message):
        self.git("-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
                 "-c", "commit.gpgsign=false", "commit", "-q", "--allow-empty", "-m", message)

    def run_release(self, *extra):
        return subprocess.Popen([POWERSHELL, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                                 str(self.release), "-Repo", str(self.repo), "-Engine", str(self.engine),
                                 "-OutRoot", str(self.out), "-LockTimeoutMin", "1", *extra],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                env=self.env, creationflags=subprocess.CREATE_NO_WINDOW)

    def finish(self, proc, seconds=45):
        try:
            output, _ = proc.communicate(timeout=seconds)
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
        return proc.returncode, output

    def assert_no_checksum(self):
        self.assertFalse(list(self.out.glob("**/*.sha256")))

    def test_runtime_mode_must_be_explicit_only_for_shipping(self):
        for args, message in ((('-Config', 'Shipping'), 'Shipping requires -RuntimeInstaller'),
                              (('-RuntimeInstaller', 'Separate'), 'RuntimeInstaller is only for Shipping')):
            with self.subTest(args=args):
                code, output = self.finish(self.run_release(*args))
                self.assertNotEqual(code, 0)
                self.assertIn(message, output)
                self.assertFalse(self.marker.exists())
                self.assertFalse(self.out.exists())

    def test_head_moves_while_waiting_for_real_isolated_lock(self):
        self.batch.write_text('@echo off\n> "%FIXTURE_MARKER%" echo called\nexit /b 9\n', encoding="ascii")
        self.lock.mkdir(parents=True)  # Manual lock without owner.txt; only this fixture may remove it.
        proc = self.run_release()
        try:
            deadline = time.monotonic() + 15
            while not (self.out / f"pub-{self.short}").is_dir():
                self.assertIsNone(proc.poll(), "release ended before the synthetic lock")
                self.assertLess(time.monotonic(), deadline, "release did not reach synthetic lock")
                time.sleep(0.1)
            self.assertFalse(self.marker.exists())
            self.commit("moved while waiting")
            self.assertNotEqual(self.git("rev-parse", "HEAD"), self.head)
            self.lock.rmdir()
            code, output = self.finish(proc)
            self.assertEqual(code, 1, output)
            self.assertIn("checkout HEAD changed at after Unreal lock", output)
            self.assertFalse(self.marker.exists(), "fake RunUAT must never run")
            self.assertFalse(self.lock.exists(), "lock must be released on refusal")
            self.assert_no_checksum()
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()

    def test_dirty_checkout_after_successful_fake_package(self):
        self.batch.write_text('@echo off\n> "%FIXTURE_MARKER%" echo called\n'
                              '> "%FIXTURE_REPO%\\untracked.txt" echo synthetic\n'
                              'echo BUILD SUCCESSFUL\nexit /b 0\n', encoding="ascii")
        code, output = self.finish(self.run_release(), 15)
        self.assertEqual(code, 1, output)
        self.assertIn("uncommitted files at after packaging", output)
        self.assertTrue(self.marker.exists())
        self.assertFalse(self.lock.exists())
        self.assert_no_checksum()

    def test_head_moves_during_successful_fake_package(self):
        self.batch.write_text('@echo off\n> "%FIXTURE_MARKER%" echo called\n'
                              'git -C "%FIXTURE_REPO%" -c user.name=Fixture -c user.email=fixture@example.invalid '
                              '-c commit.gpgsign=false commit -q --allow-empty -m "synthetic package race"\n'
                              'if errorlevel 1 exit /b 7\necho BUILD SUCCESSFUL\nexit /b 0\n', encoding="ascii")
        code, output = self.finish(self.run_release(), 15)
        self.assertEqual(code, 1, output)
        self.assertIn("checkout HEAD changed at after packaging", output)
        self.assertTrue(self.marker.exists())
        self.assertFalse(self.lock.exists())
        self.assert_no_checksum()

    def checksum_only(self, *, changed_archive=False):
        # Invoke exact functions from the script's AST. Nothing else from make_release runs.
        zip_path = self.folder / "invented.zip"
        zip_path.write_bytes(b"synthetic bytes, not a game archive")
        digest = hashlib.sha256(zip_path.read_bytes()).hexdigest()
        if changed_archive:
            zip_path.write_bytes(b"changed synthetic archive")
        runner = self.folder / "checksum-only.ps1"
        runner.write_text(r'''
param($release, $repo, $head, $baseline, $zip, $hash)
$ErrorActionPreference = 'Stop'
# Use the built-in Windows PowerShell module explicitly: a Python host can
# inherit a module path from another PowerShell version.
Import-Module (Join-Path $PSHOME 'Modules\Microsoft.PowerShell.Utility\Microsoft.PowerShell.Utility.psd1') -ErrorAction Stop
$tokens = $null; $errors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile($release, [ref]$tokens, [ref]$errors)
if ($errors.Count -ne 0) { throw 'source parse failure' }
foreach ($name in 'Fail','Assert-ReleaseCheckout','Write-Checksum') {
    $nodes = @($ast.FindAll({param($n) $n -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq $name}, $true))
    if ($nodes.Count -ne 1) { throw "missing or duplicate function $name" }
    . ([scriptblock]::Create($nodes[0].Extent.Text))
}
Write-Checksum
''', encoding="ascii")
        result = subprocess.run([POWERSHELL, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                                 str(runner), str(self.release), str(self.repo), self.head, self.head,
                                 str(zip_path), digest], capture_output=True, text=True, env=self.env,
                                timeout=15, creationflags=subprocess.CREATE_NO_WINDOW)
        return result, Path(str(zip_path) + ".sha256"), digest

    def test_no_checksum_on_head_change(self):
        self.commit("changed after previous gates")
        result, checksum, _ = self.checksum_only()
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn("checkout HEAD changed at before checksum", result.stdout, result.stderr)
        self.assertFalse(checksum.exists())

    def test_no_checksum_on_dirty_checkout(self):
        (self.repo / "untracked.txt").write_bytes(b"synthetic")
        result, checksum, _ = self.checksum_only()
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn("uncommitted files at before checksum", result.stdout, result.stderr)
        self.assertFalse(checksum.exists())

    def test_no_checksum_if_fetched_ref_moves(self):
        self.commit("new fetched commit")
        self.git("update-ref", "refs/remotes/origin/main", self.git("rev-parse", "HEAD"))
        self.git("checkout", "-q", "--detach", self.head)
        result, checksum, _ = self.checksum_only()
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn("fetched origin/main changed at before checksum", result.stdout, result.stderr)
        self.assertFalse(checksum.exists())

    def test_existing_archive_digest_guard_still_refuses_drift(self):
        result, checksum, _ = self.checksum_only(changed_archive=True)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn("archive changed after validation", result.stdout, result.stderr)
        self.assertFalse(checksum.exists())

    def test_unchanged_checkout_writes_conventional_checksum(self):
        result, checksum, digest = self.checksum_only()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(checksum.read_bytes(), f"{digest}  invented.zip\n".encode("ascii"))


if __name__ == "__main__":
    unittest.main()

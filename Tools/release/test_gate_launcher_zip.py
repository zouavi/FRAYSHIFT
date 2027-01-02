"""Synthetic launcher-gate tests. No real signature, executable, network or upload."""
import contextlib
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
import zipfile

sys.dont_write_bytecode = True
import gate_launcher_zip as gate


def result(facts, marker, *, extra="", stderr="", code=0):
    return subprocess.CompletedProcess([], code, json.dumps(facts, indent=2) + "\n"
                                       + extra + marker + "\n", stderr)


class LauncherGate(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.archive = self.root / "FRAYSHIFT-launcher.zip"
        self.ref = self.root / "vc_redist.x64.exe"
        self.repo = self.root / "repo"
        self.repo.mkdir()
        (self.repo / "LICENSE").write_bytes(b"synthetic licence")
        (self.repo / "THIRD_PARTY_NOTICES.md").write_bytes(b"synthetic notices")
        self.ref.write_bytes(b"MZ synthetic installer; no Authenticode signature")
        self.archive.write_bytes(b"synthetic archive bytes")
        self.pin = hashlib.sha256(self.archive.read_bytes()).hexdigest()
        self.ref_pin = hashlib.sha256(self.ref.read_bytes()).hexdigest()
        self.evidence = self.root / "private-proof"
        self.sidecar = self.root / (self.archive.name + ".sha256")
        self.installer = {"zip_sha256": self.pin, "member": "vc_redist.x64.exe", "size": self.ref.stat().st_size,
                          "reference": {"sha256": self.ref_pin, "version": "fixture",
                                        "product": "fixture", "signer": "fixture", "root": "fixture",
                                        "root_sha256": "f" * 64}}
        self.contents = {k: 1 for k in gate.CONTENT_KEYS}

    def call(self, runner, **extra):
        options = {"run": runner, "lock": lambda p: p.open("rb")}
        options.update(extra)
        return gate.preflight(self.archive, self.pin, self.repo, self.ref, self.evidence, **options)

    def good(self):
        return mock.Mock(side_effect=[result(self.installer, gate.INSTALLER_OK),
                                      result(self.contents, gate.CONTENTS_OK)])

    def no_outputs(self):
        self.assertFalse(self.sidecar.exists())
        self.assertFalse(self.evidence.exists())

    def test_both_checks_required_and_exactly_same_digest(self):
        runner = self.good()
        self.assertEqual(self.call(runner), self.pin)
        self.assertEqual(runner.call_count, 2)
        installer, contents = [call.args[0] for call in runner.call_args_list]
        self.assertEqual(Path(installer[4]).name, "verify_runtime_installer.py")
        self.assertEqual(Path(contents[4]).name, "verify_release_contents.py")
        for command in installer, contents:
            self.assertEqual(command[command.index("--sha256") + 1], self.pin)
            self.assertEqual(command[command.index("--kind") + 1], "launcher")
            self.assertIn(str(self.archive), command)
        self.assertEqual(installer[installer.index("--reference") + 1], str(self.ref))
        self.assertEqual(contents[contents.index("--runtime-installer") + 1], str(self.ref))
        self.assertEqual(self.sidecar.read_bytes(), f"{self.pin}  {self.archive.name}\n".encode("ascii"))
        for name, marker in (("verify-release-contents.log", gate.CONTENTS_OK),
                             ("verify-runtime-installer.log", gate.INSTALLER_OK)):
            log = (self.evidence / name).read_text(encoding="utf-8")
            self.assertIn("zip sha256: " + self.pin, log)
            self.assertIn(marker, log)
            self.assertTrue(log.endswith("exit code: 0\n"))

    def test_digest_mismatch_runs_nothing(self):
        self.archive.write_bytes(b"changed")
        runner = self.good()
        with self.assertRaisesRegex(gate.Refused, "trusted SHA"):
            self.call(runner)
        runner.assert_not_called()
        self.no_outputs()

    def test_failed_installer_prevents_contents(self):
        for bad in (result(self.installer, gate.INSTALLER_OK, code=1),
                    result(self.installer, "NOT PROVEN: no signature"),
                    result(self.installer, gate.INSTALLER_OK, stderr="unknown message"),
                    result(self.installer, gate.INSTALLER_OK, extra="WARNING: uncertain\n"),
                    result(self.installer, gate.INSTALLER_OK, extra="UNKNOWN: extra\n"),
                    result({**self.installer, "zip_sha256": "a" * 64}, gate.INSTALLER_OK),
                    result({**self.installer, "reference": dict(self.installer["reference"], sha256="a" * 64)},
                           gate.INSTALLER_OK)):
            with self.subTest(bad=bad.stdout, code=bad.returncode):
                runner = mock.Mock(return_value=bad)
                with self.assertRaises(gate.Refused):
                    self.call(runner)
                self.assertEqual(runner.call_count, 1)
                self.no_outputs()

    def test_contents_warn_even_with_pass_and_zero_is_refused(self):
        good = result(self.installer, gate.INSTALLER_OK)
        for bad in (result(self.contents, gate.CONTENTS_OK, extra="WARNING: e-mail address to read by hand\n"),
                    result(self.contents, gate.CONTENTS_OK, extra="UNKNOWN future marker\n"),
                    result(self.contents, gate.CONTENTS_OK, code=1),
                    result(self.contents, gate.CONTENTS_OK, stderr="unexpected stderr"),
                    result(self.contents, "PASS: changed meaning"),
                    result({**self.contents, "Rust programs": 0}, gate.CONTENTS_OK),
                    result({**self.contents, "unexpected": 1}, gate.CONTENTS_OK),
                    subprocess.CompletedProcess([], 0, "", ""),
                    subprocess.CompletedProcess([], 0, "not json\n" + gate.CONTENTS_OK + "\n", "")):
            with self.subTest(bad=bad.stdout, code=bad.returncode):
                runner = mock.Mock(side_effect=[good, bad])
                with self.assertRaises(gate.Refused):
                    self.call(runner)
                self.assertEqual(runner.call_count, 2)
                self.no_outputs()

    def test_duplicate_keys_and_success_marker_refused(self):
        for output in ('{"x": 1, "x": 2}\n' + gate.CONTENTS_OK,
                       '{}\n' + gate.CONTENTS_OK + '\n' + gate.CONTENTS_OK,
                       '{}\n' + gate.CONTENTS_OK + '\n\n',
                       '{"nonstandard": NaN}\n' + gate.CONTENTS_OK):
            refusal = subprocess.CompletedProcess([], 0, output, "")
            with self.subTest(output=output), self.assertRaises(gate.Refused):
                gate.parse_result(refusal, gate.CONTENTS_OK, "contents")

    def test_archive_changes_after_both_checks_prevents_outputs(self):
        # The real Windows lock prevents this replacement; the final digest
        # comparison is still a fail-closed safeguard.
        def runner(command, **kwargs):
            if "verify_release_contents.py" in Path(command[4]).name:
                self.archive.write_bytes(b"changed after check")
                return result(self.contents, gate.CONTENTS_OK)
            return result(self.installer, gate.INSTALLER_OK)
        with self.assertRaisesRegex(gate.Refused, "changed"):
            self.call(runner)
        self.no_outputs()

    def test_reference_changes_after_both_checks_prevents_outputs(self):
        def runner(command, **kwargs):
            if "verify_release_contents.py" in Path(command[4]).name:
                self.ref.write_bytes(b"changed after check")
                return result(self.contents, gate.CONTENTS_OK)
            return result(self.installer, gate.INSTALLER_OK)
        with self.assertRaisesRegex(gate.Refused, "changed"):
            self.call(runner)
        self.no_outputs()

    def test_preexisting_checksum_is_never_overwritten(self):
        self.sidecar.write_bytes(b"existing checksum evidence")
        runner = self.good()
        with self.assertRaisesRegex(gate.Refused, "already exists"):
            self.call(runner)
        runner.assert_not_called()
        self.assertEqual(self.sidecar.read_bytes(), b"existing checksum evidence")
        self.assertFalse(self.evidence.exists())

    def test_preexisting_evidence_is_never_overwritten(self):
        self.evidence.mkdir()
        existing = self.evidence / "proof.log"
        existing.write_bytes(b"existing private evidence")
        runner = self.good()
        with self.assertRaisesRegex(gate.Refused, "already exists"):
            self.call(runner)
        runner.assert_not_called()
        self.assertEqual(existing.read_bytes(), b"existing private evidence")
        self.assertFalse(self.sidecar.exists())

    def test_invalid_rust_notice_reference_refused(self):
        runner = self.good()
        with self.assertRaisesRegex(gate.Refused, "notice reference"):
            self.call(runner, rust_notices=self.root / "missing")
        runner.assert_not_called()
        self.no_outputs()

    def test_validator_exception_writes_nothing(self):
        runner = mock.Mock(side_effect=OSError("test only"))
        with self.assertRaises(OSError):
            self.call(runner)
        self.no_outputs()

    def test_real_contents_validator_protocol_and_warning(self):
        # Only the installer result is mocked: the ZIP contents verifier is
        # executed against tiny invented files. No real signature is proved.
        files = {"frayshift-launcher.exe": b"MZ fictitious launcher",
                 "vc_redist.x64.exe": self.ref.read_bytes(),
                 "LICENSE": (self.repo / "LICENSE").read_bytes(),
                 "THIRD_PARTY_NOTICES.md": (self.repo / "THIRD_PARTY_NOTICES.md").read_bytes(),
                 "Rust-stdlib-COPYRIGHT-library.html": b"synthetic stdlib notice",
                 "NOTICES-frayshift-launcher.txt": b"synthetic tool notice",
                 "note.txt": b"synthetic note; contact sample@example.invalid"}
        def build(with_warning):
            with zipfile.ZipFile(self.archive, "w") as archive:
                for name, content in files.items():
                    if with_warning or name != "note.txt":
                        archive.writestr(name, content)
            self.pin = hashlib.sha256(self.archive.read_bytes()).hexdigest()
            self.installer["zip_sha256"] = self.pin
        def runner(command, **kwargs):
            if Path(command[4]).name == "verify_runtime_installer.py":
                return result(self.installer, gate.INSTALLER_OK)
            return subprocess.run(command, **kwargs)

        build(True)
        with self.assertRaisesRegex(gate.Refused, "WARNING"):
            # Exercise the actual Windows read lock for synthetic inputs too.
            self.call(runner, **({"lock": gate.open_locked} if sys.platform == "win32" else {}))
        self.no_outputs()
        build(False)
        self.assertEqual(self.call(runner, **({"lock": gate.open_locked}
                                             if sys.platform == "win32" else {})), self.pin)
        self.assertTrue(self.sidecar.exists())

    def test_main_invalid_digest_exit_two(self):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err), \
                self.assertRaises(SystemExit) as caught:
            gate.main([str(self.archive), "--sha256", "bad", "--repo", str(self.repo),
                       "--reference", str(self.ref), "--evidence-dir", str(self.evidence)])
        self.assertEqual(caught.exception.code, 2)
        self.no_outputs()


if __name__ == "__main__":
    unittest.main()

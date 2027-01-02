"""Fictitious: tiny ZIP files and an invented signature reader. They prove the rules, not a real file.
Real: RealReference reads Microsoft's file and runs only with FRAYSHIFT_REAL_VC_REDIST=its path.
"""
import contextlib
import hashlib
import io
import os
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest import mock
import warnings
import zipfile

import verify_runtime_installer as v

GOOD = b"MZ fictitious installer"
SHA = hashlib.sha256(GOOD).hexdigest()
ROOT = "ab" * 32
IDENTITY = {"status": 0, "signer": v.MICROSOFT, "organisation": v.MICROSOFT, "root_sha256": ROOT,
            "product": "Microsoft Visual C++ v14 Redistributable (x64) - 1.2.3",
            "original_name": "VC_redist.x64.exe", "version": "1.2.3.0"}
REAL = os.environ.get("FRAYSHIFT_REAL_VC_REDIST")


def write_zip(path, members):
    with warnings.catch_warnings():
        warnings.simplefilter("ignore")  # duplicate names are made on purpose
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
            for name, data in members:
                archive.writestr(name, data)
    return hashlib.sha256(path.read_bytes()).hexdigest()


def delivery(installer=GOOD, folder=""):
    return [(folder + "frayshift-launcher.exe", b"MZ launcher"), (folder + "LICENSE", b"text"),
            (folder + v.INSTALLER, installer)]


def fictitious_pe_dll():
    data = bytearray(88)
    data[:2] = b"MZ"
    data[60:64] = (64).to_bytes(4, "little")
    data[64:68] = b"PE\x00\x00"
    data[86:88] = (0x2000).to_bytes(2, "little")
    return bytes(data)


def game(installer=GOOD, folder="", without=()):
    members = [("fps.exe", b"MZ start"), ("FPS/Binaries/Win64/FPS-Win64-Shipping.exe", b"MZ game"),
               ("FPS/Binaries/Win64/library.dll", fictitious_pe_dll()), ("FPS/Content/Paks/a.pak", b"pak"),
               ("Licences/third-party/INDEX.txt", b"text"), (v.GAME_INSTALLER, installer)]
    return [(folder + name, data) for name, data in members if name not in without]


class Fictitious(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)
        self.reference = self.folder / "reference.exe"
        self.reference.write_bytes(GOOD)

    def prove(self, members=None, sha=None, identity=None, **options):
        path = self.folder / "a.zip"
        actual = write_zip(path, delivery() if members is None else members)
        options = {"open_reference": lambda p: p.open("rb"), "approved": {SHA: "1.2.3.0"}, "roots": {ROOT: "root"},
                   "read_identity": lambda source, p: IDENTITY | (identity or {})} | options
        return v.prove(path, sha or actual, self.reference, **options)

    def refused(self, message, *args, **options):
        with self.assertRaisesRegex(v.NotProven, message):
            self.prove(*args, **options)

    def test_same_file_is_proven(self):
        for folder in ("", "FRAYSHIFT-launcher/"):
            facts = self.prove(delivery(folder=folder))
            self.assertEqual((facts["member"], facts["reference"]["sha256"]), (folder + v.INSTALLER, SHA))
        self.assertEqual(self.prove(), self.prove())

    def test_name_and_mz_are_not_enough(self):
        self.refused("differs from the reference .size", delivery(b"MZ"))
        self.refused("differs from the reference .content", delivery(b"MZ" + b"x" * (len(GOOD) - 2)))

    def test_wrong_zip_sha(self):
        self.refused("SHA-256 of the ZIP", sha="0" * 64)

    def test_modified_reference(self):
        self.reference.write_bytes(GOOD + b"!")
        self.refused("not an approved version")
        # The same change in the ZIP does not help.
        self.refused("not an approved version", delivery(GOOD + b"!"))

    def test_reference_changed_during_the_check(self):
        def read(source, path):
            path.write_bytes(GOOD + b"!")
            return IDENTITY
        self.refused("changed during the check", read_identity=read)

    def test_signature_of_the_reference(self):
        for change, message in (({"status": 0x800B0100}, "0x800B0100"),
                                ({"signer": "Microsoft Corp"}, "not signed by Microsoft"),
                                ({"organisation": "Other"}, "not signed by Microsoft"),
                                ({"root_sha256": "cd" * 32}, "approved Microsoft root"),
                                ({"original_name": "notepad.exe"}, "not the x64"),
                                ({"product": "Microsoft Visual C++ v14 Redistributable (arm64)"}, "not the x64"),
                                ({"version": "1.2.4.0"}, "version of the reference")):
            with self.subTest(change=change):
                self.refused(message, identity=change)

    def test_missing_installer_or_launcher(self):
        self.refused("0 members named", delivery()[:2])
        self.refused("0 launcher programs", delivery()[1:])

    def test_ambiguous_names(self):
        for name, message in (("copy/" + v.INSTALLER, "2 members named"),
                              (v.INSTALLER, "duplicate Windows path"),
                              ("VC_REDIST.x64.exe", "duplicate Windows path"),
                              ("x/VC_redist.x64.exe", "ambiguous name"),
                              ("vc_redist.x64 (1).exe", "ambiguous name"),
                              ("vc_redist.x64.exe.txt", "ambiguous name"),
                              ("vc_redist.x64.exe ", "invalid Windows path"),
                              ("redist/", "ambiguous name"),
                              ("vc_r\u0435dist.x64.exe", "ambiguous content"),
                              ("setup.msi", "ambiguous content"),
                              ("readme.txt", "ambiguous content"),
                              ("other/frayshift-launcher.exe", "2 launcher programs")):
            with self.subTest(name=name):
                self.refused(message, delivery() + [(name, GOOD)])

    def test_only_another_spelling(self):
        for name in ("VC_redist.x64.exe", "vc_redist.x64.exe.exe", "vc_redist.arm64.exe"):
            self.refused("ambiguous name", delivery()[:2] + [(name, GOOD)])

    def test_installer_in_another_folder(self):
        self.refused("not in the folder", delivery()[:2] + [("runtime/" + v.INSTALLER, GOOD)])

    def test_game_same_file_is_proven(self):
        for folder in ("", "FRAYSHIFT-Windows/"):
            with self.subTest(folder=folder):
                facts = self.prove(game(folder=folder), kind="game")
                self.assertEqual((facts["member"], facts["kind"], facts["reference"]["sha256"]),
                                 (folder + v.GAME_INSTALLER, "game", SHA))
        parents = [("Engine/", b""), ("Engine/Extras/Redist/", b""), ("Engine/Extras/Redist/en-us/", b"")]
        self.prove(parents + game(), kind="game")

    def test_launcher_stays_the_default(self):
        self.assertEqual(self.prove(), self.prove(kind="launcher"))
        self.assertNotIn("kind", self.prove())
        self.refused("ambiguous|launcher programs", game())
        self.refused("missing fps.exe", delivery(), kind="game")
        with self.assertRaises(KeyError):
            self.prove(kind="other")

    def test_game_missing_or_misplaced_installer(self):
        absent = game(without=(v.GAME_INSTALLER,))
        self.refused("missing or empty Visual C", absent, kind="game")
        self.refused("missing or empty Visual C", game(b""), kind="game")
        for name in (v.INSTALLER, "FPS/" + v.GAME_INSTALLER, "Engine/Extras/Redist/" + v.INSTALLER,
                     "Engine/Extras/Redist/fr-fr/" + v.INSTALLER, "Other/" + v.GAME_INSTALLER):
            with self.subTest(name=name):
                self.refused("missing or empty Visual C", absent + [(name, GOOD)], kind="game")
        # Right place for Windows, but not the exact spelling.
        for name in (v.GAME_INSTALLER.lower(), v.GAME_INSTALLER.replace("vc_", "VC_")):
            with self.subTest(name=name):
                self.refused("not at the exact path", absent + [(name, GOOD)], kind="game")

    def test_game_wrapper_must_match(self):
        inside = game(folder="Game/", without=(v.GAME_INSTALLER,))
        for folder in ("", "Other/", "Game/Game/"):
            with self.subTest(folder=folder):
                self.refused("missing or empty Visual C", inside + [(folder + v.GAME_INSTALLER, GOOD)], kind="game")
        self.refused("not at the exact path", inside + [("game/" + v.GAME_INSTALLER, GOOD)], kind="game")
        self.refused("missing fps.exe", game(folder="a/b/"), kind="game")
        self.refused("multiple Windows launcher", game() + game(folder="Game/"), kind="game")

    def test_game_layout(self):
        for name, message in (("FPS/Binaries/Win64/FPS-Win64-Shipping.exe", "missing Shipping"),
                              ("Licences/third-party/INDEX.txt", "licence index"),
                              ("fps.exe", "missing fps.exe")):
            with self.subTest(name=name):
                self.refused(message, game(without=(name,)), kind="game")
        for name, message in (("FPS/Binaries/Win64/FPS.exe", "Development executable"),
                              ("frayshift-launcher.exe", "Rust launcher"),
                              ("Engine/Extras/Redist/en-us/vc_redist.arm64.exe", "another processor")):
            with self.subTest(name=name):
                self.refused(message, game() + [(name, b"MZ x")], kind="game")

    def test_game_ambiguous(self):
        for name, data, message in (
                (v.GAME_INSTALLER, GOOD, "duplicate Windows path"),
                (v.GAME_INSTALLER.upper(), GOOD, "duplicate Windows path"),
                (v.GAME_INSTALLER + " ", GOOD, "invalid Windows path"),
                ("../" + v.GAME_INSTALLER, GOOD, "invalid Windows path"),
                (v.INSTALLER, b"MZ x", "ambiguous name"),
                ("Other/" + v.GAME_INSTALLER, b"MZ x", "ambiguous name"),
                ("Engine/Extras/Redist/en-us/setup.exe", b"MZ x", "ambiguous name"),
                ("Redist/", b"", "ambiguous name"),
                ("FPS/setup.exe", GOOD, "copy of the installer"),
                ("FPS/vc_r\u0435dist.x64.exe", b"MZ x", "unexpected name or type"),
                ("FPS/setup.msi", b"x", "unexpected name or type"),
                ("FPS/readme.txt", b"MZ x", "unexpected name or type")):
            with self.subTest(name=name):
                self.refused(message, game() + [(name, data)], kind="game")

    def test_game_allowed_redistributable_notices_and_xaudio(self):
        names = ["licences/third-party/microsoft-visual-c-redistributable.txt",
                 "licences/third-party/microsoft-xaudio-2-9-redistributable.txt",
                 "Engine/Binaries/ThirdParty/Windows/XAudio2_9/x64/xaudio2_9redist.dll"]
        for folder in ("", "FRAYSHIFT-Windows/"):
            entries = [(folder + name, b"text" if name.endswith(".txt") else b"MZ audio") for name in names]
            self.prove(game(folder=folder) + entries, kind="game")
        for name in names:
            self.refused("copy of the installer", game() + [(name, GOOD)], kind="game")
        self.refused("unexpected name or type", game() + [(names[0], b"MZ text")], kind="game")
        self.refused("ambiguous name", game() + [("Other/" + names[0], b"text")], kind="game")

    def test_game_keeps_hash_and_signature_rules(self):
        self.refused("SHA-256 of the ZIP", game(), sha="0" * 64, kind="game")
        self.refused("differs from the reference .size", game(b"MZ"), kind="game")
        self.refused("differs from the reference .content", game(b"MZ" + b"x" * (len(GOOD) - 2)), kind="game")
        self.refused("not an approved version", game(), approved=v.APPROVED, kind="game")
        self.refused("0x800B0100", game(), identity={"status": 0x800B0100}, kind="game")
        self.refused("not signed by Microsoft", game(), identity={"signer": "Other"}, kind="game")
        self.refused("approved Microsoft root", game(), identity={"root_sha256": "cd" * 32}, kind="game")

    def test_game_separate(self):
        clean = game(without=(v.GAME_INSTALLER,))
        facts = self.prove(clean, kind="game-separate")
        self.assertEqual((facts["member"], facts["kind"], facts["reference"]["sha256"]),
                         (None, "game-separate", SHA))
        self.refused("declared without one", game(), kind="game-separate")
        for name, data, message in (("FPS/setup.exe", GOOD, "unexpected executable"),
                                    ("FPS/setup.dll", GOOD, "not a PE DLL"),
                                    ("FPS/data.bin", GOOD, "unexpected name or type"),
                                    ("Redist/", b"", "ambiguous name"),
                                    ("FPS/setup.msi", b"x", "unexpected name or type")):
            with self.subTest(name=name):
                self.refused(message, clean + [(name, data)], kind="game-separate")
        for change, message in (({"status": 0x800B0100}, "0x800B0100"), ({"signer": "Other"}, "not signed"),
                                ({"root_sha256": "cd" * 32}, "approved Microsoft root"),
                                ({"version": "1.2.4.0"}, "version of the reference")):
            with self.subTest(change=change):
                self.refused(message, clean, identity=change, kind="game-separate")
        self.refused("not an approved version", clean, approved=v.APPROVED, kind="game-separate")
        self.refused("SHA-256 of the ZIP", clean, sha="0" * 64, kind="game-separate")

    def test_command_kind(self):
        path = self.folder / "a.zip"
        sha = write_zip(path, game())
        for extra, kind in (((), "launcher"), (("--kind", "launcher"), "launcher"), (("--kind", "game"), "game"),
                            (("--kind", "game-separate"), "game-separate")):
            with self.subTest(extra=extra), mock.patch.object(sys, "platform", "win32"), \
                    mock.patch.object(v, "prove", return_value={}) as prove:
                code, out, _ = self.run_main(path, "--sha256", sha, "--reference", self.reference, *extra)
                self.assertEqual((code, prove.call_args.kwargs["kind"]), (0, kind))
                self.assertEqual("other programs" in out, kind != "launcher")
        code, out, _ = self.run_main(path, "--sha256", sha, "--reference", self.reference, "--kind", "game")
        self.assertEqual((code, out), (1, ""))  # a fictitious file is still refused
        with self.assertRaises(SystemExit) as stop:
            self.run_main(path, "--sha256", sha, "--reference", self.reference, "--kind", "other")
        self.assertEqual(stop.exception.code, 2)

    def run_main(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = v.main([str(a) for a in args])
        return code, out.getvalue(), err.getvalue()

    def test_command_without_a_real_reference(self):
        path = self.folder / "a.zip"
        sha = write_zip(path, delivery())
        # The command has no way to accept a fictitious file.
        code, out, err = self.run_main(path, "--sha256", sha, "--reference", self.reference)
        self.assertEqual((code, out), (1, ""))
        code, out, err = self.run_main(path, "--sha256", sha, "--reference", self.folder / "absent.exe")
        self.assertEqual((code, out), (1, ""))
        self.assertIn("missing" if sys.platform == "win32" else "only be checked on Windows", err)
        self.assertNotIn(str(self.folder), err)
        with self.assertRaises(SystemExit) as stop, contextlib.redirect_stderr(io.StringIO()):
            v.main([str(path), "--sha256", sha])
        self.assertEqual(stop.exception.code, 2)

    def test_command_refuses_when_the_check_breaks(self):
        path = self.folder / "a.zip"
        path.write_bytes(b"not a zip")
        sha = hashlib.sha256(b"not a zip").hexdigest()
        self.assertEqual(self.run_main(path, "--sha256", sha, "--reference", self.reference)[:2], (1, ""))
        with mock.patch.object(sys, "platform", "linux"):
            code, _, err = self.run_main(path, "--sha256", sha, "--reference", self.reference)
        self.assertEqual(code, 1)
        self.assertIn("only be checked on Windows", err)

    @unittest.skipUnless(sys.platform == "win32", "Windows only")
    def test_windows_refuses_an_unsigned_file_and_locks_it(self):
        with v.open_locked(self.reference) as source:
            self.assertNotEqual(v.windows_identity(source, self.reference)["status"], 0)
            with self.assertRaises(OSError):
                self.reference.write_bytes(b"other")
        with self.assertRaisesRegex(v.NotProven, "local disk"):
            v.open_locked(Path(r"\\server\share\vc_redist.x64.exe"))


@unittest.skipUnless(REAL and sys.platform == "win32", "FRAYSHIFT_REAL_VC_REDIST is not set")
class RealReference(unittest.TestCase):
    def test_real_file(self):
        with v.open_locked(Path(REAL)) as source:
            facts = v.check_reference(source, Path(REAL), v.windows_identity, v.APPROVED, v.MICROSOFT_ROOTS)
        self.assertIn(facts["sha256"], v.APPROVED)

    def test_one_changed_byte_breaks_the_real_signature(self):
        with tempfile.TemporaryDirectory() as folder:
            copy = Path(folder) / "changed.bin"
            shutil.copyfile(REAL, copy)
            with copy.open("r+b") as stream:
                stream.seek(copy.stat().st_size // 2)
                byte = stream.read(1)
                stream.seek(-1, os.SEEK_CUR)
                stream.write(bytes([byte[0] ^ 1]))
            with v.open_locked(copy) as source:
                self.assertEqual(v.windows_identity(source, copy)["status"], 0x80096010)  # TRUST_E_BAD_DIGEST


if __name__ == "__main__":
    unittest.main()

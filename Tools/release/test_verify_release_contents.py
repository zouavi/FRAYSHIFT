"""Fixtures only: tiny ZIP files made in a temporary folder, invented names."""
import contextlib
import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest import mock
import zipfile
import zlib

import check_windows_zip
import verify_release_contents as v

# In the repository this file is in Tools/release; in the delivery folder the export is in base/.
HERE = Path(__file__).resolve()
REPO = HERE.parents[2] if HERE.parent.name == "release" else HERE.parents[1] / "base"
RUST = b"MZ /rustc/" + b"a" * 40 + b"/library/std/src/x.rs "


def game():
    files = {"fps.exe": b"MZ", "fps/Binaries/Win64/fps-Win64-Shipping.exe": b"MZ VCRUNTIME140.dll",
             "Engine/Extras/Redist/en-us/vc_redist.x64.exe": b"MZ", "README_FIRST.txt": b"read me",
             "licences/third-party/INDEX.txt": b"index", "fps/Content/Paks/a.pak": b"x"}
    for name in v.REPO_LICENCES:
        files["licences/" + name] = (REPO / name).read_bytes()
    return files


# The label of the first file added after the nine of game().
ADDED = "entry #10"


def launcher(folder=""):
    files = {n: (REPO / n).read_bytes() for n in ("LICENSE", "THIRD_PARTY_NOTICES.md")}
    files |= {"FRAYSHIFT-launcher.exe": RUST, "NOTICES-frayshift-launcher.txt": b"n", v.STD_NOTICE: b"std",
              v.RUNTIME_INSTALLER: b"MZ fictitious installer"}
    return {folder + name: data for name, data in files.items()}


class Contents(unittest.TestCase):
    def run_zip(self, files, *extra, sha=None, encrypted=()):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "a.zip"
            with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
                for name, data in files.items():
                    z.writestr(name, data)
                for name in encrypted:  # only the flag, written in the central directory on close
                    z.getinfo(name).flag_bits |= 1
            sha = sha or hashlib.sha256(path.read_bytes()).hexdigest()
            out, err = io.StringIO(), io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                code = v.main([str(path), "--sha256", sha, "--repo", str(REPO), *extra])
            return code, out.getvalue(), err.getvalue()

    def refused(self, change, message, *extra):
        files = game()
        change(files)
        code, _, err = self.run_zip(files, *extra)
        self.assertEqual(code, 1)
        self.assertIn(message, err)
        return err

    def test_complete_zip_passes(self):
        code, out, err = self.run_zip(game())
        self.assertEqual((code, err), (0, ""))
        self.assertIn("PASS", out)

    def test_separate_game_preserves_full_content_gate(self):
        files = game()
        installer = "Engine/Extras/Redist/en-us/vc_redist.x64.exe"
        del files[installer]
        with tempfile.TemporaryDirectory() as folder:
            reference = Path(folder) / "reference.exe"
            reference.write_bytes(b"supposed installer fixture")
            extra = ("--runtime-mode", "separate", "--runtime-installer", str(reference))
            code, out, err = self.run_zip(files, *extra)
            self.assertEqual((code, err), (0, ""))
            self.assertIn('"runtime mode": "separate"', out)
            code, _, err = self.run_zip(files, "--runtime-mode", "separate")
            self.assertEqual(code, 1)
            self.assertIn("trusted local runtime reference", err)
            for name in (installer, "other.exe", "misnamed.bin"):
                code, _, err = self.run_zip(files | {name: reference.read_bytes()}, *extra)
                self.assertEqual(code, 1)
                self.assertIn("copy of the runtime reference", err)
            code, _, err = self.run_zip(files | {"fps/DRIFT.WAV": b"fixture"}, *extra)
            self.assertEqual(code, 1)
            self.assertIn("private-preview-only media", err)

    def test_private_preview_audio_refused_before_open(self):
        err = self.refused(lambda f: f.update({"Windows/fps/Content/Trial/DRIFT.WAV": b"placeholder"}),
                           "private-preview-only media")
        self.assertIn("contents not checked", err)
        self.assertNotIn("DRIFT.WAV", err)

    def test_private_preview_refused_with_older_checkout_path_gate(self):
        original = check_windows_zip.audit_entries

        def older(*args, **kwargs):
            problems = original(*args, **kwargs)
            problems.pop("private-preview-only media", None)
            return problems

        with mock.patch.object(check_windows_zip, "audit_entries", older):
            err = self.refused(lambda f: f.update({"fps/DRIFT.WAV": b"placeholder"}),
                               "private-preview-only media")
        self.assertIn(ADDED, err)
        self.assertNotIn("DRIFT.WAV", err)

    def test_private_preview_hash_is_pinned_and_refuses_renamed_bytes(self):
        manifest = json.loads((REPO / "ASSET_PROVENANCE_MANIFEST.json").read_text(encoding="utf-8-sig"))
        group = manifest["trial_audio_private_preview"]
        self.assertEqual(group["status"], "PRIVATE_PREVIEW_ONLY_PENDING_DISTRIBUTION_REVIEW")
        self.assertEqual(v.PRIVATE_PREVIEW_MEDIA_SHA256, {f["sha256"] for f in group["files"]})
        data = b"synthetic private media, not audio"
        with mock.patch.object(v, "PRIVATE_PREVIEW_MEDIA_SHA256", {hashlib.sha256(data).hexdigest()}):
            err = self.refused(lambda f: f.update({"fps/Content/random.bin": data}), "private-preview-only media")
        self.assertNotIn("random.bin", err)

    def test_wrong_sha(self):
        self.assertEqual(self.run_zip(game(), sha="0" * 64)[0], 1)

    def test_each_licence_file_is_required(self):
        for name in v.REPO_LICENCES:
            self.refused(lambda f: f.pop("licences/" + name), "missing licence file: " + name)

    def test_changed_licence(self):
        self.refused(lambda f: f.update({"licences/LICENSE": b"other"}), "differs from the checkout")

    def test_player_notice(self):
        self.refused(lambda f: f.update({"README_FIRST.txt": b""}), "README_FIRST")

    def test_layout_check_is_reused(self):
        self.refused(lambda f: f.pop("fps/Binaries/Win64/fps-Win64-Shipping.exe"), "missing Shipping executable")
        self.refused(lambda f: f.update({"Saved/x.txt": b"x"}), "private or development-only path")

    def test_pdb(self):
        self.refused(lambda f: f.update({"fps/a.pdb": b"x"}), "build-only file")

    def test_user_path_utf8_and_utf16_without_printing_the_name(self):
        text = "C:\\Users\\fictif\\.cargo\\registry\\x.rs"
        for data in (text.encode(), text.replace("\\", "/").encode(), text.encode("utf-16-le"),
                     b"z" + text.encode("utf-16-le"), text.replace("\\", "\\\\").encode()):
            err = self.refused(lambda f: f.update({"a.dll": b"MZ" + data}), "Windows user path: " + ADDED)
            self.assertNotIn("fictif", err)
            self.assertNotIn("a.dll", err)

    def test_user_path_across_two_chunks(self):
        for before in range(v.CHUNK - 24, v.CHUNK + 2, 5):
            self.refused(lambda f: f.update({"a.dll": b"." * before + rb"C:\Users\fictif\x"}), "Windows user path")

    def test_user_path_that_ends_the_text_or_has_an_accent(self):
        for data in (rb"C:\Users\fictif", "C:\\Users\\\u00c9lodie F\\x".encode(), "c:\\users\\\u00c9lodie\\x".encode("utf-16-le")):
            self.refused(lambda f: f.update({"a.txt": data}), "Windows user path")

    def test_user_path_other_separators_and_scripts(self):
        for end in (b";", b",", b"\t", b" <b>"):
            self.refused(lambda f: f.update({"a.txt": rb"C:\Users\fictif" + end}), "Windows user path")
        self.refused(lambda f: f.update({"a.txt": rb"C:\\\\Users\\\\fictif\\\\x"}), "Windows user path")
        for name in ("\u0418\u0432\u0430\u043d", "\u5f20\u4f1f"):
            wide = f"C:\\Users\\{name}\\x".encode("utf-16-le")
            for data in (wide, b"z" + wide):
                self.refused(lambda f: f.update({"a.dll": b"MZ" + data}), "Windows user path")

    def test_line_endings_of_a_licence_do_not_matter(self):
        files = game()
        text = files["licences/LICENSE"].replace(b"\r\n", b"\n")
        for data in (text, text.replace(b"\n", b"\r\n")):
            self.assertEqual(self.run_zip(files | {"licences/LICENSE": data})[0], 0)

    def test_neutral_accounts_are_accepted(self):
        files = game() | {"a.dll": rb"C:\Users\runneradmin\x C:\Users\Public\x"}
        self.assertEqual(self.run_zip(files)[0], 0)

    def test_secrets(self):
        key = b"-----BEGIN " + b"PRIVATE KEY-----\nAAAA"
        pgp = b"-----BEGIN PGP " + b"PRIVATE KEY BLOCK-----\n\nAAAA"
        for data in (key, key.replace(b"\n", b"\\n"), key.replace(b"\n", b"\\r\\n"), pgp, key.decode().encode("utf-16-le")):
            self.refused(lambda f: f.update({"a.txt": data}), "private key: " + ADDED)
        self.refused(lambda f: f.update({"a.txt": b"ghp_" + b"a" * 36}), "GitHub token")

    def test_email_is_only_a_warning(self):
        code, out, _ = self.run_zip(game() | {"note.txt": b"a@example.org"})
        self.assertEqual(code, 0)
        self.assertIn("WARNING: e-mail", out)

    def test_game_zip_refuses_every_rust_program(self):
        for name, data in (("frayshift-launcher.exe", RUST), ("Tools/RIXE-Integrity.exe", b"MZ"),
                           ("rixe-bugreport-1.0.exe", b"MZ"), ("rixe-netcheck.exe", b""), ("renamed.exe", RUST)):
            leaf = name.rsplit("/", 1)[-1]
            # Complete notices do not make it acceptable.
            notices = {f"licences/NOTICES-{leaf[:-4]}.txt": b"n", "licences/" + v.STD_NOTICE: b"std"}
            with self.subTest(name=name):
                self.refused(lambda f: f.update({name: data} | notices), "Rust program in the game ZIP: " + ADDED)

    def test_game_zip_accepts_other_programs(self):
        self.assertEqual(self.run_zip(game() | {"Tools/other.exe": b"MZ plain"})[0], 0)

    def test_the_two_checks_use_the_same_names(self):
        self.assertEqual(v.RUST_TOOL_NAME, check_windows_zip.RUST_TOOL_NAME)

    def test_game_zip_cannot_pass_as_a_tools_zip(self):
        files = game() | launcher()
        for kind in ("game", "tools", "launcher"):
            code, _, err = self.run_zip(files, "--kind", kind)
            self.assertEqual(code, 1)
            self.assertIn("Rust launcher or tool in the game ZIP", err)

    def test_rust_program_needs_its_notices(self):
        for name, notice in (("rixe-integrity.exe", "NOTICES-rixe-integrity.txt"),
                             ("renamed.exe", "NOTICES-<name of entry #3>.txt")):
            files = {n: (REPO / n).read_bytes() for n in ("LICENSE", "THIRD_PARTY_NOTICES.md")} | {name: RUST}
            code, _, err = self.run_zip(files, "--kind", "tools")
            self.assertEqual(code, 1)
            self.assertIn(f"Rust program without {notice}: entry #3", err)
            self.assertNotIn("renamed", err)
            self.assertIn(v.STD_NOTICE, err)

    def test_rust_notice_is_compared_with_the_reference(self):
        with tempfile.TemporaryDirectory() as ref:
            (Path(ref) / "NOTICES-rixe-integrity.txt").write_bytes(b"good")
            (Path(ref) / v.STD_NOTICE).write_bytes(b"std")
            files = {n: (REPO / n).read_bytes() for n in ("LICENSE", "THIRD_PARTY_NOTICES.md")}
            files |= {"rixe-integrity.exe": RUST, "licences/" + v.STD_NOTICE: b"std",
                      "licences/NOTICES-rixe-integrity.txt": b"good"}
            self.assertEqual(self.run_zip(files, "--kind", "tools", "--rust-notices", ref)[0], 0)
            for name in (v.STD_NOTICE, "NOTICES-rixe-integrity.txt"):
                for data, message in ((b"old", "differs from the reference: "), (b"", "Rust program without ")):
                    code, _, err = self.run_zip(files | {"licences/" + name: data}, "--kind", "tools",
                                                "--rust-notices", ref)
                    self.assertEqual(code, 1)
                    self.assertIn(message + name, err)
            (Path(ref) / v.STD_NOTICE).unlink()
            code, _, err = self.run_zip(files, "--kind", "tools", "--rust-notices", ref)
            self.assertEqual(code, 1)
            self.assertIn("no reference for " + v.STD_NOTICE, err)

    def test_tools_bundle_warns_about_the_runtime(self):
        files = {n: (REPO / n).read_bytes() for n in ("LICENSE", "THIRD_PARTY_NOTICES.md")}
        files |= {"rixe-netcheck.exe": RUST + b"VCRUNTIME140.dll", "NOTICES-rixe-netcheck.txt": b"std only",
                  v.STD_NOTICE: b"std"}
        code, out, err = self.run_zip(files, "--kind", "tools")
        self.assertEqual((code, err), (0, ""))
        self.assertIn("Visual C++ runtime", out)

    def test_launcher_zip_passes_with_its_separate_installer(self):
        for folder in ("", "FRAYSHIFT-launcher/"):
            code, out, err = self.run_zip(launcher(folder), "--kind", "launcher")
            self.assertEqual((code, err), (0, ""))
            self.assertIn("not compared with Microsoft's file", out)

    def test_launcher_zip_without_a_usable_installer(self):
        # No VCRUNTIME name in the launcher: the installer is required all the same.
        for change in (None, {v.RUNTIME_INSTALLER: b""}, {v.RUNTIME_INSTALLER: b"put the file here"},
                       {"vc_redist.arm64.exe": b"MZ"}, {"vc_redist.x64.txt": b"MZ"}):
            files = launcher()
            del files[v.RUNTIME_INSTALLER]
            files |= change or {}
            # The kind "tools" must not be a way around the rule.
            for kind in ("launcher", "tools"):
                with self.subTest(change=change, kind=kind):
                    code, _, err = self.run_zip(files, "--kind", kind)
                    self.assertEqual(code, 1)
                    self.assertIn("without the separate Visual C++ installer", err)

    def test_launcher_zip_without_a_launcher(self):
        for data in (None, b""):
            files = launcher()
            del files["FRAYSHIFT-launcher.exe"]
            if data is not None:
                files["FRAYSHIFT-launcher.exe"] = data
            code, _, err = self.run_zip(files, "--kind", "launcher")
            self.assertEqual(code, 1)
            self.assertIn("missing or empty launcher program", err)

    def test_installer_is_compared_with_the_reference(self):
        with tempfile.TemporaryDirectory() as folder:
            reference = Path(folder) / "reference.exe"
            reference.write_bytes(launcher()[v.RUNTIME_INSTALLER])
            extra = ("--kind", "launcher", "--runtime-installer", str(reference))
            code, out, err = self.run_zip(launcher(), *extra)
            self.assertEqual((code, err), (0, ""))
            self.assertNotIn("not compared", out)
            for changed in ({v.RUNTIME_INSTALLER: b"MZ other"}, {"copy/" + v.RUNTIME_INSTALLER: b"MZ other"}):
                code, _, err = self.run_zip(launcher() | changed, *extra)
                self.assertEqual(code, 1)
                self.assertIn("installer differs from the reference", err)
            reference.unlink()
            self.assertEqual(self.run_zip(launcher(), *extra)[0], 1)

    def assert_private(self, text):
        self.assertNotIn("fictif", text.casefold())
        self.assertFalse([c for c in text if c != "\n" and not c.isprintable()])

    def test_invalid_path_is_refused_before_reading_any_member(self):
        for name in ("Fictif\x1b[2J.txt", "Fictif\nPASS.txt", "../Fictif.txt", "/Fictif.txt", "Fictif:x.txt",
                     "Fictif//x.txt", "Fictif./x.txt", "Fictif/CON"):
            for kind in ("game", "tools", "launcher"):
                with self.subTest(name=name, kind=kind), mock.patch.object(v, "check") as check:
                    code, out, err = self.run_zip(game() | {name: b"x"}, "--kind", kind)
                    check.assert_not_called()
                    self.assertEqual((code, out), (1, ""))
                    self.assertIn("FAIL: invalid Windows path (1)\n", err)
                    self.assertIn(f"FAIL: invalid Windows path: {ADDED}\n", err)
                    self.assertIn("contents not checked", err)
                    self.assert_private(err)

    def test_every_invalid_path_is_located_and_other_path_problems_stay(self):
        first = len(game()) + 1
        files = game() | {"Fictif?.txt": b"x", "Saved/Fictif.txt": b"x", "Fictif|.txt": b"x"}
        code, _, err = self.run_zip(files)
        self.assertEqual(code, 1)
        self.assertIn("invalid Windows path (2)", err)
        self.assertIn("private or development-only path (1)", err)
        self.assertEqual([line for line in err.splitlines() if "entry #" in line],
                         [f"FAIL: invalid Windows path: entry #{n}" for n in (first, first + 2)])
        self.assert_private(err)

    def test_detached_player_artifact_is_refused_before_reading_contents(self):
        for name in ("detached/Matches.txt", "detached/Friends.txt", "detached/RixeLocal/renamed.txt",
                     "detached/RIXE-Statistiques-20270102-140000.json", "detached/renamed.rixe",
                     "detached/Pseudonym.txt", "detached/LoadingScreen.jpg",
                     "detached/RIXE-Statistiques-20270102-140000-parties.csv.tmp",
                     "detached/0123456789abcdef0123456789abcdef-Canopy-v3-open-move2.txt.tmp",
                     "detached/ControlProfiles.json.bak.tmp"):
            with self.subTest(name=name), mock.patch.object(v, "check") as check:
                code, out, err = self.run_zip(game() | {name: b"synthetic-private"})
                check.assert_not_called()
                self.assertEqual((code, out), (1, ""))
                self.assertIn("private local-player artifact: " + ADDED, err)
                self.assertIn("contents not checked", err)
                self.assertNotIn(name, err)
                self.assertNotIn("synthetic-private", err)

    def test_private_path_does_not_stop_the_content_check(self):
        err = self.refused(lambda f: f.update({"Saved/Fictif.txt": rb"C:\Users\fictif\x"}),
                           "private or development-only path (1)")
        self.assertIn("Windows user path: " + ADDED, err)
        self.assert_private(err)

    def test_encrypted_entry_is_refused_without_its_name(self):
        with mock.patch.object(v, "check") as check:
            code, out, err = self.run_zip(game() | {"Fictif.txt": b"x"}, encrypted=["Fictif.txt"])
        check.assert_not_called()
        self.assertEqual((code, out), (1, ""))
        self.assertIn("encrypted entry: " + ADDED, err)
        self.assert_private(err)

    def test_zipfile_runtime_error_does_not_show_the_name(self):
        with mock.patch.object(v, "check", side_effect=RuntimeError("File 'Fictif.txt' is encrypted")):
            code, out, err = self.run_zip(game())
        self.assertEqual((code, out, err), (1, "", "FAIL: could not be read (RuntimeError)\n"))

    def test_zipfile_decompression_error_does_not_show_the_name(self):
        with mock.patch.object(v, "check", side_effect=zlib.error("Fictif.txt invalid data")):
            code, out, err = self.run_zip(game())
            self.assertEqual((code, out, err), (1, "", "FAIL: could not be read (error)\n"))

    def test_content_messages_never_show_the_member_name(self):
        # These characters are not refused by the path rules: C1 control, right-to-left override.
        for tail, data, message in ((".pdb", b"x", "build-only file: "),
                                    (".txt", rb"C:\Users\fictif\x", "Windows user path: "),
                                    (".txt", b"ghp_" + b"a" * 36, "GitHub token: "),
                                    (".exe", RUST, "Rust program in the game ZIP: ")):
            with self.subTest(message=message):
                name = "Fictif/Fictif\x9b\u202e" + tail
                self.assert_private(self.refused(lambda f: f.update({name: data}), message + ADDED))
        code, out, err = self.run_zip(game() | {"Fictif\x9b\u202e.txt": b"a@example.org"})
        self.assertEqual((code, err), (0, ""))
        self.assertIn("WARNING: e-mail address to read by hand: " + ADDED, out)
        self.assert_private(out)

    def test_position_counts_folders(self):
        first = len(game()) + 1
        self.refused(lambda f: f.update({"Fictif/": b"", "Fictif/a.pdb": b"x"}), f"build-only file: entry #{first + 1}")

    def test_notice_messages_do_not_show_an_unknown_program_name(self):
        files = {n: (REPO / n).read_bytes() for n in ("LICENSE", "THIRD_PARTY_NOTICES.md")}
        files |= {"Fictif.exe": RUST, "NOTICES-Fictif.txt": b"old", v.STD_NOTICE: b"std"}
        shown = "NOTICES-<name of entry #3>.txt"
        with tempfile.TemporaryDirectory() as ref:
            (Path(ref) / v.STD_NOTICE).write_bytes(b"std")
            extra = ("--kind", "tools", "--rust-notices", ref)
            for reference, message in ((None, f"no reference for {shown}: entry #3"),
                                       (b"good", "notice differs from the reference: " + shown)):
                if reference:
                    (Path(ref) / "NOTICES-Fictif.txt").write_bytes(reference)
                code, _, err = self.run_zip(files, *extra)
                self.assertEqual(code, 1)
                self.assertIn(message, err)
                self.assert_private(err)
            # The real name is still the one compared.
            self.assertEqual(self.run_zip(files | {"NOTICES-Fictif.txt": b"good"}, *extra)[0], 0)

    def test_installer_message_does_not_show_the_folder(self):
        with tempfile.TemporaryDirectory() as folder:
            reference = Path(folder) / "reference.exe"
            reference.write_bytes(launcher()[v.RUNTIME_INSTALLER])
            files = launcher() | {"Fictif/" + v.RUNTIME_INSTALLER: b"MZ other"}
            code, _, err = self.run_zip(files, "--kind", "launcher", "--runtime-installer", str(reference))
            self.assertEqual(code, 1)
            self.assertIn(f"installer differs from the reference: entry #{len(files)}", err)
            self.assert_private(err)


if __name__ == "__main__":
    unittest.main()

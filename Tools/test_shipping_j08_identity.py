"""Synthetic negative regressions for J08 archive identity and temporal consistency."""
import zipfile
from pathlib import Path
from unittest import mock
from test_verify_shipping_match_evidence import Evidence
import verify_shipping_match_evidence as tool


class ShippingIdentity(Evidence):
    def test_windows_cross_view_ctime_difference_only(self):
        token = (0o100666, 5, 42, 100, 123, 456)
        changed_ctime = token[:-1] + (789,)
        self.assertTrue(tool.same_archive_identity(token, changed_ctime, windows=True))
        self.assertFalse(tool.same_archive_identity(token, changed_ctime, windows=False))
        for i in range(len(token) - 1):
            changed = list(changed_ctime)
            changed[i] += 1
            self.assertFalse(tool.same_archive_identity(token, tuple(changed), windows=True))

    def test_open_handle_ctime_change_during_verification_refused(self):
        from types import SimpleNamespace
        original_stat, original_digest = tool.os.fstat, tool.hashlib.file_digest
        hashed = set()

        def digest(source, *args, **kwargs):
            result = original_digest(source, *args, **kwargs)
            hashed.add(source.fileno())
            return result

        def changed(fd):
            info = original_stat(fd)
            if fd in hashed:
                return SimpleNamespace(st_mode=info.st_mode, st_dev=info.st_dev, st_ino=info.st_ino,
                                       st_size=info.st_size, st_mtime_ns=info.st_mtime_ns,
                                       st_ctime_ns=info.st_ctime_ns + 1)
            return info

        with mock.patch.object(tool.hashlib, "file_digest", side_effect=digest), \
                mock.patch.object(tool.os, "fstat", side_effect=changed):
            code, out, error = self.verify()
        self.assertEqual(code, 2, out)
        self.assertIn("candidate ZIP changed during verification", error)
        self.assertNotIn("CONSISTENT.", out)

    def renew_digest(self):
        self.digest = tool.sha256(self.zip)
        self.session["candidate"]["game_zip_sha256"] = self.digest

    def test_nonzip_with_matching_declared_digest_refused(self):
        self.zip.write_bytes(b"not a ZIP at all")
        self.renew_digest()
        code, out, _ = self.verify()
        self.assertNotEqual(code, 0, out)

    def test_development_archive_refused_for_copy_and_evidence(self):
        with zipfile.ZipFile(self.zip, "w") as archive:
            archive.writestr("fps.exe", b"bootstrap")
            archive.writestr("fps/Binaries/Win64/fps.exe", b"development")
            archive.writestr("fps/Content/Paks/fps.pak", b"cooked")
        self.renew_digest()
        folder = self.base / "copy"
        with zipfile.ZipFile(self.zip) as archive:
            archive.extractall(folder)
        code, out, _ = self.run_tool("copy", folder, "--zip", self.zip, "--zip-sha256", self.digest, "--runtime-installer", self.runtime_mode)
        self.assertNotEqual(code, 0, out)
        code, out, _ = self.verify()
        self.assertNotEqual(code, 0, out)

    def test_elapsed_window_cannot_be_three_seconds_for_ten_minute_match(self):
        self.session["matches"][0]["started_utc"] = "2027-01-01T12:01:29Z"
        self.session["matches"][0]["left_utc"] = "2027-01-01T12:01:32Z"
        self.assertIn("match1_session_duration", self.failed())

    def extracted_copy(self):
        folder = self.base / "copy"
        with zipfile.ZipFile(self.zip) as archive:
            archive.extractall(folder)
        return folder

    def test_hash_and_layout_use_same_open_file(self):
        real_hash = tool.hashlib.file_digest
        real_archive = tool.zipfile.ZipFile
        handles = []

        def hashing(source, *args, **kwargs):
            handles.append(source)
            return real_hash(source, *args, **kwargs)

        def opening(source, *args, **kwargs):
            self.assertIs(source, handles[-1])
            return real_archive(source, *args, **kwargs)

        with mock.patch.object(tool.hashlib, "file_digest", side_effect=hashing), \
                mock.patch.object(tool.zipfile, "ZipFile", side_effect=opening):
            self.assertEqual(self.verify()[0], 0)
        self.assertEqual(len(handles), 1)

    def test_case_fold_alias_is_not_hidden_by_set(self):
        folder = self.extracted_copy()
        original_iterdir, original_lstat = Path.iterdir, Path.lstat
        alias = folder / "FPS.EXE"
        def list_with_alias(path):
            yield from original_iterdir(path)
            if path == folder:
                yield alias
        def lstat_alias(path, *args, **kwargs):
            if path.name == "FPS.EXE" and path.parent == folder:
                return original_lstat(folder / "fps.exe", *args, **kwargs)
            return original_lstat(path, *args, **kwargs)
        with mock.patch.object(Path, "iterdir", list_with_alias), \
                mock.patch.object(Path, "lstat", lstat_alias):
            code, out, error = self.run_tool("copy", folder, "--zip", self.zip, "--zip-sha256", self.digest, "--runtime-installer", self.runtime_mode)
        self.assertEqual(code, 2, out)
        self.assertIn("ambiguous Windows path", error)

    def test_copy_changed_after_read_is_not_identical(self):
        folder = self.extracted_copy()
        original = tool.same_content
        def compare_then_change(archive, info, file):
            result = original(archive, info, file)
            if info.filename == "fps.exe":
                file.write_bytes(b"changed after reading")
            return result
        with mock.patch.object(tool, "same_content", side_effect=compare_then_change):
            code, out, error = self.run_tool("copy", folder, "--zip", self.zip, "--zip-sha256", self.digest, "--runtime-installer", self.runtime_mode)
        self.assertEqual(code, 2, out)
        self.assertIn("copy changed during verification", error)
        self.assertNotIn("IDENTICAL now", out)

    def test_evidence_changed_after_parse_is_not_consistent(self):
        original = tool.read_session
        def parse_then_change(path):
            result = original(path)
            path.write_text("{}", encoding="utf-8")
            return result
        with mock.patch.object(tool, "read_session", side_effect=parse_then_change):
            code, out, error = self.verify()
        self.assertEqual(code, 2, out)
        self.assertIn("evidence changed during verification", error)
        self.assertNotIn("CONSISTENT.", out)

    def test_mixed_development_and_shipping_layout_refused(self):
        # Every required Shipping file is present; only the additional inner
        # Development executable distinguishes this from the accepted fixture.
        with zipfile.ZipFile(self.zip, "a") as archive:
            archive.writestr("fps/Binaries/Win64/fps.exe", b"old development executable")
        self.renew_digest()
        code, out, error = self.verify()
        self.assertEqual(code, 2, out)
        self.assertIn("Shipping ZIP layout", error)

    def test_final_archive_path_identity_mismatch_refused(self):
        from types import SimpleNamespace
        original = tool.checked_stat
        calls = 0
        def changed(path):
            nonlocal calls
            info = original(path)
            if path == self.zip:
                calls += 1
                if calls == 2:
                    return SimpleNamespace(st_mode=info.st_mode, st_dev=info.st_dev, st_ino=info.st_ino + 1,
                                           st_size=info.st_size, st_mtime_ns=info.st_mtime_ns, st_ctime_ns=info.st_ctime_ns)
            return info
        with mock.patch.object(tool, "checked_stat", side_effect=changed):
            code, out, error = self.verify()
        self.assertEqual(code, 2, out)
        self.assertIn("candidate ZIP changed during verification", error)
        self.assertNotIn("CONSISTENT.", out)

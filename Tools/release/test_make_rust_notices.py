"""Fixture tests: a fictitious crate archive and fictitious dependency lists, no cargo, no network."""
import io
import json
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest.mock import patch

import make_rust_notices as m


class Notices(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.cache = self.root / "cache"
        self.cache.mkdir()
        self.std = self.root / "std.html"
        self.std.write_bytes(b"std")

    def crate(self, name="pkg", files=None):
        path = self.cache / f"{name}-1.0.crate"
        with tarfile.open(path, "w:gz") as tar:
            for rel, text in (files or {"LICENSE": "licence text", "src/lib.rs": "code"}).items():
                info = tarfile.TarInfo(f"{name}-1.0/{rel}")
                info.size = len(text.encode())
                tar.addfile(info, io.BytesIO(text.encode()))
        return m.sha(path.read_bytes())

    def generate(self, sums, linked=(), output="out"):
        package = {k: {"license": "MIT", "repository": None} for k in sums}
        launcher = lambda value, other: lambda repo, tool: value if tool == "RixeLauncher" else other
        with patch.object(m, "closure", launcher(package, {})), patch.object(m, "checksums", launcher(sums, {})), \
                patch.object(m, "linked", launcher(set(linked), set())):
            return m.generate(self.root, self.cache, self.std, self.root / output, "a" * 40)

    def test_linked_and_build_only_crates(self):
        sums = {("pkg", "1.0"): self.crate(), ("buildonly", "1.0"): self.crate("buildonly", {"COPYING": "build text"})}
        self.generate(sums, linked=[("pkg", "1.0")])
        out = self.root / "out"
        text = (out / "NOTICES-frayshift-launcher.txt").read_text(encoding="utf-8")
        self.assertIn("licence text", text)
        self.assertNotIn("build text", text)
        self.assertEqual((out / "buildonly-1.0/COPYING").read_text(), "build text")
        inventory = json.loads((out / "inventory.json").read_text(encoding="utf-8"))
        self.assertEqual({p["name"]: p["linked_in"] for p in inventory["packages"]},
                         {"pkg": ["RixeLauncher"], "buildonly": []})
        for entry in inventory["readable_notices"].values():
            self.assertEqual(m.sha((out / entry["path"]).read_bytes()), entry["sha256"])

    def test_archive_differs_from_lock(self):
        self.crate()
        with self.assertRaisesRegex(ValueError, "Cargo.lock"):
            self.generate({("pkg", "1.0"): "0" * 64})

    def test_missing_archive_or_licence(self):
        with self.assertRaisesRegex(ValueError, "missing archive"):
            self.generate({("absent", "1.0"): "0" * 64})
        with self.assertRaisesRegex(ValueError, "no licence text"):
            self.generate({("pkg", "1.0"): self.crate(files={"src/license.rs": "code"})}, output="out2")

    def test_source_file_notices(self):
        with patch.dict(m.EMBEDDED, {"pkg": ["src/a.c", "src/b.rs"]}), patch.dict(m.EXTRA, {"pkg": ("src/c.rs", "extra text")}):
            sums = {("pkg", "1.0"): self.crate(files={"LICENSE": "l", "src/a.c": "/* Copyright A */\nint x;",
                                                      "src/b.rs": "// Copyright B\nfn x() {}"})}
            self.generate(sums, linked=sums)
            text = (self.root / "out/NOTICES-frayshift-launcher.txt").read_text(encoding="utf-8")
            for wanted in ("Copyright A", "Copyright B", "extra text"):
                self.assertIn(wanted, text)
            self.assertNotIn("int x", text)
            with self.assertRaisesRegex(ValueError, "embedded notice moved"):
                self.generate({("pkg", "1.0"): self.crate()}, output="out2")

    def test_notice_path_cannot_escape_output(self):
        for name in ("/LICENSE", "C:/LICENSE", "nested\\..\\LICENSE", "nested//LICENSE"):
            with self.subTest(name=name):
                checksum = self.crate(files={"LICENSE": "good", name: "bad"})
                with self.assertRaisesRegex(ValueError, "unsafe notice path"):
                    m.read_crate(self.cache / "pkg-1.0.crate", checksum, "pkg", "1.0")

    def test_source_commit_must_match_clean_checkout(self):
        commit = "a" * 40
        with patch.object(m.subprocess, "check_output", side_effect=[commit + "\n", ""]):
            m.require_source(self.root, commit)
        with patch.object(m.subprocess, "check_output", return_value="b" * 40 + "\n"):
            with self.assertRaisesRegex(ValueError, "source commit"):
                m.require_source(self.root, commit)
        with patch.object(m.subprocess, "check_output", side_effect=[commit + "\n", " M Cargo.lock\n"]):
            with self.assertRaisesRegex(ValueError, "clean checkout"):
                m.require_source(self.root, commit)
        with self.assertRaisesRegex(ValueError, "source commit"):
            m.require_source(self.root, "HEAD")

    def test_used_output_and_linked_outside_closure(self):
        (self.root / "out").mkdir()
        (self.root / "out/file").write_text("x")
        with self.assertRaisesRegex(ValueError, "empty output"):
            self.generate({})
        with self.assertRaisesRegex(ValueError, "outside the closure"):
            self.generate({}, linked=[("pkg", "1.0")], output="out2")


if __name__ == "__main__":
    unittest.main(verbosity=2)

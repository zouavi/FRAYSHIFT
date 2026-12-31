"""Tests synthétiques : aucun dépôt réel, aucune commande externe."""

import ast
import contextlib
import io
import json
import os
import tempfile
import unittest
from unittest import mock

import classify_build_changes as tool
from classify_build_changes import DIST, DOC, RUST, UE, VERIFY


def categories(*paths, **kwargs):
    return set(tool.classify_changes(paths, **kwargs)["categories"])


def run(*argv, stdin=b""):
    output = io.StringIO()
    fake_stdin = mock.Mock(buffer=io.BytesIO(stdin))
    with mock.patch("sys.stdin", fake_stdin), contextlib.redirect_stdout(output):
        code = tool.main(list(argv))
    return code, output.getvalue()


class PathTests(unittest.TestCase):
    def check(self, expected, paths):
        for path in paths:
            with self.subTest(path=path):
                self.assertEqual(categories(path), expected)

    def test_documentation(self):
        self.check({DOC}, [
            "docs/guide.md", "docs/images/écran été.png", "spec/reseau.md",
            "SUIVI.md", "SUIVI_2027-01.md", "SUIVI/janvier.md", "docs\\guide.md",
            "Docs/Guide.MD",
        ])

    def test_rust_tools(self):
        for name in ("RixeLauncher", "RixeIntegrity", "RixeNetCheck", "RixeBugReport"):
            for inner in ("src/main.rs", "src/config/mod.rs", "Cargo.toml",
                          "Cargo.lock", "tests/cli.rs", "LICENSE"):
                path = "Tools/%s/%s" % (name, inner)
                with self.subTest(path=path):
                    result = tool.classify_changes([path])
                    self.assertEqual(set(result["categories"]), {RUST, DIST})
                    self.assertIn("Lancer les tests Rust de %s." % name,
                                  result["recommended_checks"])

    def test_only_touched_rust_tools_are_named(self):
        checks = " ".join(tool.classify_changes(
            ["Tools/RixeLauncher/src/main.rs"])["recommended_checks"])
        self.assertNotIn("RixeIntegrity", checks)

    def test_unrecognised_files_in_rust_tools_need_unreal(self):
        self.check({UE, RUST, DIST}, [
            "Tools/RixeLauncher/build.rs", "Tools/RixeLauncher/target/x.json",
            "Tools/RixeLauncher/.cargo/config.toml", "Tools/RixeLauncher/run.ps1",
            "Tools/RixeLauncher/src/native.cpp",
        ])

    def test_distribution(self):
        self.check({DIST}, [
            "LICENSE", "LICENCE.txt", "NOTICE.md", "THIRD_PARTY_NOTICES.txt",
            "docs/LICENSE.md", "Licenses/zlib.txt", "distribution/metadata.json",
            "release_manifest.json",
        ])

    def test_verification(self):
        self.check({VERIFY}, [
            "validate_project.py", "Tools/validate_project.py",
            "Tools/test_validate_project.py", "Tools/verify_release.py",
            "Tools/release/check_release_files.py", "tests/test_x.py",
            "Tools/tests/unit/test_x.py",
        ])

    def test_unreal_and_unknown(self):
        self.check({UE}, [
            "Source/Game/A.cpp", "source/game/a.cpp", "Config/DefaultGame.ini",
            "Content/A.uasset", "Localization/fr/Game.po", "Plugins/X/X.uplugin",
            "FRAYSHIFT.uproject", "docs/X.uproject", "Build/a.txt", "gen/a.md",
            "docs/generated/api.md", "docs/build/a.md", "Tools/build.py",
            ".github/workflows/ci.yml", "README.md", "Makefile",
            "Source/README.md", "Content/LICENSE.txt", "Plugins/X/tests/test_a.py",
            "docs/script.py", "docs/schema.json", "docs/a.uasset", "tests/data.bin",
            "docs", "Tools/RixeLauncher", "Tools/RixeLauncher2/src/main.rs",
            "RixeLauncher/src/main.rs", "Tools/LICENSE.cpp",
            "vendor/validate_project.py", "vendor/LICENSE",
        ])

    def test_unicode_lookalike_is_unknown(self):
        self.check({UE}, ["doc\u017f/a.md", "Tools/Ri\u0445eLauncher/src/main.rs"])

    def test_invalid_paths(self):
        paths = [
            "", " ", "docs/../Source/a.md", "./docs/a.md", "docs/./a.md",
            "docs//a.md", "docs/", "/docs/a.md", "C:/repo/docs/a.md",
            "\\\\srv\\docs\\a.md", "docs/*.md", "docs/a?.md", " docs/a.md",
            "docs/a.md ", "docs./a.md", "docs/a.md:flux.md", "docs/a\0.md",
            "docs/a\u202e.md", '"docs/\\303\\251.md"', "M\tdocs/a.md",
            "R100\tdocs/a.md\tdocs/b.md", "docs/a.md -> docs/b.md",
            "docs/{a => b}/c.md", "docs/a.md Content/b.md",
            "docs/a.md,Content/b.md",
        ]
        self.check({UE}, paths)
        for path in paths:
            with self.subTest(path=path):
                self.assertIn("invalide", tool.classify_path(path)[2])

    def test_non_string_is_conservative(self):
        self.check({UE}, [None, 3, b"docs/a.md"])


class ChangeTests(unittest.TestCase):
    def test_empty_list(self):
        result = tool.classify_changes([])
        self.assertTrue(result["unreal_review_required"])
        self.assertTrue(result["input_problems"])

    def test_single_string_is_refused(self):
        with self.assertRaises(TypeError):
            tool.classify_changes("docs/a.md")

    def test_mix_is_a_union(self):
        self.assertEqual(categories(
            "docs/a.md", "Tools/RixeNetCheck/src/main.rs", "Tools/validate_project.py",
        ), {DOC, RUST, DIST, VERIFY})

    def test_one_unreal_path_is_never_diluted(self):
        docs = ["docs/%d.md" % index for index in range(50)]
        self.assertIn(UE, categories(*docs, "Source/a.cpp"))

    def test_rename_and_copy_use_both_sides(self):
        for kind in ("renames", "copies"):
            with self.subTest(kind=kind):
                self.assertIn(UE, categories(**{kind: [("Source/a.md", "docs/a.md")]}))
                self.assertIn(UE, categories(**{kind: [("docs/a.md", "Content/a.md")]}))
                self.assertEqual(categories(**{kind: [("docs/a.md", "docs/b.md")]}), {DOC})
                self.assertEqual(
                    categories(**{kind: [("docs/a.md", "LICENSE.md")]}), {DOC, DIST})

    def test_incomplete_rename_or_copy(self):
        for kind in ("renames", "copies"):
            for pair in (("docs/a.md",), ("docs/a.md", ""), ("", "docs/a.md"),
                         ("docs/a.md", None), ("docs/a.md", "docs/a.md"), "ab"):
                with self.subTest(kind=kind, pair=pair):
                    self.assertIn(UE, categories(**{kind: [pair]}))

    def test_never_claims_validation_or_bypass(self):
        for path in ("docs/a.md", "LICENSE", "Source/a.cpp", "tests/test_a.py",
                     "Tools/RixeLauncher/src/main.rs"):
            with self.subTest(path=path):
                result = tool.classify_changes([path])
                self.assertIs(result["advisory_only"], True)
                self.assertTrue(result["recommended_checks"])
                text = tool.format_text(result)
                self.assertIn(tool.MANDATORY, text)
                self.assertIn("pas une validation", text)


class CommandLineTests(unittest.TestCase):
    def as_json(self, *argv, stdin=b""):
        code, output = run("--json", *argv, stdin=stdin)
        self.assertEqual(code, 0)
        return json.loads(output)

    def test_arguments(self):
        self.assertEqual(self.as_json("docs/a.md")["categories"], [DOC])
        self.assertIn(UE, self.as_json()["categories"])

    def test_rename_option(self):
        result = self.as_json("--rename", "Source/a.cpp", "docs/a.md")
        self.assertTrue(result["unreal_review_required"])
        self.assertEqual(len(result["files"]), 2)

    def test_stdin_lines(self):
        for data in (b"docs/a.md\nSUIVI.md\n", b"docs/a.md\r\nSUIVI.md\r\n",
                     b"\xef\xbb\xbfdocs/a.md\nSUIVI.md", "docs/é.md\n".encode()):
            with self.subTest(data=data):
                self.assertEqual(
                    self.as_json("--from-file", "-", stdin=data)["categories"], [DOC])

    def test_stdin_nul(self):
        result = self.as_json("--from-file", "-", "--nul", stdin=b"docs/a.md\0SUIVI.md\0")
        self.assertEqual(result["categories"], [DOC])

    def test_bad_lists_are_conservative(self):
        for data in (b"", b"\n", b"docs/a.md\n\nSUIVI.md\n", b"docs/\xff.md\n",
                     "docs/a.md\n".encode("utf-16"), b"docs/a.md\0SUIVI.md\0"):
            with self.subTest(data=data):
                self.assertIn(UE, self.as_json("--from-file", "-", stdin=data)["categories"])

    def test_empty_list_is_not_hidden_by_arguments(self):
        self.assertIn(UE, self.as_json("docs/a.md", "--from-file", "-")["categories"])

    def test_file_and_missing_file(self):
        with tempfile.TemporaryDirectory() as folder:
            name = os.path.join(folder, "liste.txt")
            self.assertIn(UE, self.as_json("docs/a.md", "--from-file", name)["categories"])
            with open(name, "wb") as stream:
                stream.write(b"docs/a.md\n")
            self.assertEqual(self.as_json("--from-file", name)["categories"], [DOC])

    def test_usage_errors(self):
        for argv in (["--rename", "docs/a.md"], ["--nul"], ["--inconnu"]):
            with self.subTest(argv=argv), contextlib.redirect_stderr(io.StringIO()):
                with self.assertRaises(SystemExit) as caught:
                    tool.main(argv)
                self.assertEqual(caught.exception.code, 2)

    def test_text_output_escapes_control_characters(self):
        self.assertNotIn("\x1b", run("docs/\x1b[2J.md")[1])


class ActualRepositoryTests(unittest.TestCase):
    def test_exact_release_helpers(self):
        for name in ("verify_runtime_installer.py", "check_windows_zip.py", "test_scan_mixedcase.py", "test_output_proof.py"):
            self.assertEqual(categories("Tools/release/" + name), {VERIFY})
        self.assertEqual(categories("Tools/release/collect_third_party_licences.py"), {VERIFY, DIST})
        self.assertEqual(categories("ASSET_PROVENANCE_MANIFEST.json"), {UE, DIST})
        self.assertEqual(categories("README.md"), {UE})
        self.assertIn(UE, categories("Tools/release/make_release.ps1"))
        self.assertIn(UE, categories("Tools/rixe_weapons.py"))

    def test_unhashable_entry_still_requests_unreal_review(self):
        for entry in ([], {"path": "docs/a.md"}):
            self.assertTrue(tool.classify_changes([entry])["unreal_review_required"])

    def test_truncated_nul_list_is_conservative(self):
        paths, problems = tool.parse_list(b"docs/a.md", nul=True)
        self.assertTrue(problems)
        self.assertTrue(tool.classify_changes(paths, problems=problems)["unreal_review_required"])

    def test_reserved_names(self):
        for path in ("docs/CON.md", "docs/NUL", "docs/COM1/a.md", "docs/LPT9.txt"):
            self.assertIn(UE, categories(path))


class SafetyTests(unittest.TestCase):
    def test_imports_are_limited(self):
        with open(tool.__file__, encoding="utf-8") as stream:
            tree = ast.parse(stream.read())
        imported = set()
        for node in ast.walk(tree):
            if isinstance(node, ast.Import):
                imported |= {alias.name for alias in node.names}
            elif isinstance(node, ast.ImportFrom):
                imported.add(node.module)
        self.assertEqual(imported, {"argparse", "json", "re", "sys", "unicodedata"})


if __name__ == "__main__":
    unittest.main()

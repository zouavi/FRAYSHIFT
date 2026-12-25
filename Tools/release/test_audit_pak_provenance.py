import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest
import zipfile
from unittest.mock import patch

from audit_pak_provenance import audit, listed_iostore_packages, listed_packages, main, manifest_entries

DATA = {
    "schema_version": 1, "asset_count": 2, "assets": [
        {"path": "Content/Maps/Arena.umap", "redistribution": "RIXE_LICENCE"},
        {"path": "Content/Materials/Pending.uasset", "redistribution": "BLOCKED_PENDING_VERIFICATION"},
    ],
}


class AuditPakTest(unittest.TestCase):
    def test_mount_paths_and_sidecars(self):
        packages = listed_packages(
            'LogPakFile: Display: Mount point ../../../fps/\n'
            'LogPakFile: Display: "Content/Maps/Arena.umap" offset: 1\n'
            'LogPakFile: Display: "Content\\Materials\\PENDING.uexp" offset: 2\n'
            'LogPakFile: Display: "../../../Engine/Content/Skipped.uasset" offset: 3\n'
            'LogPakFile: Display: Mount point ../../../Engine/\n'
            'LogPakFile: Display: "Content/Materials/Another.uexp" offset: 4\n'
        )
        self.assertEqual(audit(manifest_entries(DATA), packages), {
            "project_packages_checked": 2, "blocked": ["Content/Materials/Pending.uasset"], "unlisted": [],
        })

    def test_manifest_status_fails_closed(self):
        with self.assertRaisesRegex(ValueError, "unknown redistribution"):
            manifest_entries(dict(DATA, assets=[dict(DATA["assets"][0], redistribution="maybe"), DATA["assets"][1]]))

    def test_manifest_rejects_case_collision(self):
        with self.assertRaisesRegex(ValueError, "colliding package"):
            manifest_entries(dict(DATA, assets=[DATA["assets"][0], dict(DATA["assets"][0], path="Content/Maps/ARENA.umap")]))

    def invoke(self, primary: str, *other: str) -> tuple[int, str]:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            manifest = root / "assets.json"
            manifest.write_text(json.dumps(DATA), encoding="utf-8")
            argv = ["audit", "--manifest", str(manifest)]
            for index, listing in enumerate((primary, *other)):
                path = root / f"pak-{index}.txt"
                path.write_text(listing, encoding="utf-16" if index == 0 else "utf-8")
                argv += ["--pak-list", str(path)]
            out = io.StringIO()
            with (patch("sys.argv", argv), contextlib.redirect_stdout(out), contextlib.redirect_stderr(out)):
                code = main()
            return code, out.getvalue()

    def test_cli_clear(self):
        code, output = self.invoke('Display: "../../../fps/Content/Maps/Arena.umap" offset: 42')
        self.assertEqual(code, 0)
        self.assertEqual(json.loads(output)["project_packages_checked"], 1)

    def test_cli_blocked_in_second_pak(self):
        code, output = self.invoke('Display: "/Game/Maps/Arena.umap"', 'Display: "/Game/Materials/Pending.ubulk"')
        self.assertEqual(code, 1)
        self.assertEqual(json.loads(output)["blocked"], ["Content/Materials/Pending.uasset"])

    def test_cli_unlisted_inconclusive(self):
        code, output = self.invoke('Display: "../../../fps/Content/New.umap"')
        self.assertEqual(code, 2)
        self.assertEqual(json.loads(output)["unlisted"], ["Content/new"])

    def test_cli_empty_or_failed_list_is_inconclusive(self):
        code, output = self.invoke('Display: "../../../fps/Content/Maps/Arena.umap"', 'LogPakFile: Error: list failed')
        self.assertEqual(code, 2)
        self.assertIn("INCONCLUSIVE", output)

    def test_archive_iostore_is_not_cleared_by_clean_pak_list(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            manifest = root / "assets.json"
            manifest.write_text(json.dumps(DATA), encoding="utf-8")
            zip_path, pak_list = root / "test.zip", root / "pak.txt"
            pak_list.write_text('Display: "/Game/Maps/Arena.umap"', encoding="utf-8")
            with zipfile.ZipFile(zip_path, "w") as archive:
                for path in ("README_FIRST.txt", "licences/LICENSE", "licences/LICENSE-ARTWORK.md",
                             "licences/THIRD_PARTY_NOTICES.md", "fps/Content/Paks/fps-Windows.utoc"):
                    archive.writestr(path.replace("/", "\\"), "")
            out = io.StringIO()
            args = ["audit", "--manifest", str(manifest), "--archive", str(zip_path), "--pak-list", str(pak_list)]
            with patch("sys.argv", args), contextlib.redirect_stdout(out):
                self.assertEqual(main(), 2)
            result = json.loads(out.getvalue())
            self.assertEqual(result["archive_inventory"]["missing_notices"], [])
            self.assertEqual(result["archive_inventory"]["iostore_files"], ["fps/Content/Paks/fps-Windows.utoc"])

    def invoke_two_pak_zip(self, map_names=(), extra_args=(), first=None, second=None):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            manifest = root / "assets.json"
            manifest.write_text(json.dumps(DATA), encoding="utf-8")
            zip_path = root / "test.zip"
            with zipfile.ZipFile(zip_path, "w") as archive:
                for name in ("README_FIRST.txt", "licences/LICENSE", "licences/LICENSE-ARTWORK.md",
                             "licences/THIRD_PARTY_NOTICES.md", "Paks/base.pak", "Paks/patch.pak"):
                    archive.writestr(name, "")
            paths = [root / "base.txt", root / "patch.txt"]
            paths[0].write_text(first or 'Display: "/Game/Maps/Arena.umap"', encoding="utf-8")
            paths[1].write_text(second or 'Display: "/Game/Maps/Arena.uexp"', encoding="utf-8")
            argv = ["audit", "--manifest", str(manifest), "--archive", str(zip_path)]
            for name, listing_index in map_names:
                argv += ["--archive-pak-list", name, str(paths[listing_index])]
            for listing_index in extra_args:
                argv += ["--pak-list", str(paths[listing_index])]
            out = io.StringIO()
            with (patch("sys.argv", argv), contextlib.redirect_stdout(out), contextlib.redirect_stderr(out)):
                code = main()
            return code, out.getvalue()

    def test_zip_with_unbound_list_is_inconclusive(self):
        code, out = self.invoke_two_pak_zip(extra_args=(0,))
        self.assertEqual(code, 2)
        self.assertEqual(json.loads(out)["pak_listing_coverage"]["missing_pak_lists"],
                         ["Paks/base.pak", "Paks/patch.pak"])

    def test_zip_with_only_one_of_two_paks_is_inconclusive(self):
        code, out = self.invoke_two_pak_zip((("Paks/base.pak", 0),))
        self.assertEqual(code, 2)
        self.assertEqual(json.loads(out)["pak_listing_coverage"]["missing_pak_lists"], ["Paks/patch.pak"])

    def test_two_distinct_mapped_paks(self):
        code, out = self.invoke_two_pak_zip((("Paks/base.pak", 0), ("Paks/patch.pak", 1)))
        self.assertEqual(code, 0)
        self.assertEqual(json.loads(out)["pak_listing_coverage"]["missing_pak_lists"], [])

    def test_missing_coverage_does_not_hide_blocked_package(self):
        code, out = self.invoke_two_pak_zip((("Paks/base.pak", 0),),
                                            first='Display: "/Game/Materials/Pending.uasset"')
        self.assertEqual(code, 1)
        self.assertEqual(json.loads(out)["blocked"], ["Content/Materials/Pending.uasset"])

    def test_cannot_reuse_a_list_for_two_paks(self):
        code, out = self.invoke_two_pak_zip((("Paks/base.pak", 0), ("Paks/patch.pak", 0)))
        self.assertEqual(code, 2)
        self.assertIn("same listing cannot cover two", out)

    def test_rejects_unknown_or_duplicate_pak_member(self):
        for names in ((("Paks/not-in-zip.pak", 0),),
                      (("Paks/base.pak", 0), ("Paks/base.pak", 1))):
            with self.subTest(names=names):
                code, out = self.invoke_two_pak_zip(names)
                self.assertEqual(code, 2)
                self.assertIn("INCONCLUSIVE", out)

    def invoke_csv(self, *listings: str) -> tuple[int, str]:
        with tempfile.TemporaryDirectory() as tmp:
            manifest = Path(tmp) / "assets.json"
            manifest.write_text(json.dumps(DATA), encoding="utf-8")
            argv = ["audit", "--manifest", str(manifest)]
            for i, listing in enumerate(listings):
                path = Path(tmp) / f"container-{i}.csv"
                path.write_text(listing, encoding="utf-8-sig")
                argv += ["--iostore-csv", str(path)]
            out = io.StringIO()
            with patch("sys.argv", argv), contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
                code = main()
            return code, out.getvalue()

    def test_unreal_csv_combines_containers_without_granting_clearance(self):
        header = "ChunkId, Filename, ChunkType\n"
        chunk = "0123456789abcdef01234567, "
        game = (header + chunk + "../../../fps/Content/Maps/Arena.umap, ExportBundleData\n"
                + chunk + "../../../fps/Content/Maps/Arena.ubulk, BulkData\n"
                + chunk + "../../../Engine/Content/Other.uasset, ExportBundleData\n")
        code, output = self.invoke_csv(game, header + chunk + "<ScriptObjects>, ScriptObjects\n")
        self.assertEqual(code, 2)
        report = json.loads(output)
        self.assertEqual(report["project_packages_checked"], 1)
        self.assertEqual(report["unlisted"], [])

    def test_unreal_csv_reports_blocked_and_unknown_paths(self):
        header = "Filename, ChunkType, ChunkId\n"
        tail = ", ExportBundleData, 0123456789abcdef01234567\n"
        code, output = self.invoke_csv(header + '"/Game/Maps/A,B.umap"' + tail,
                                       header + "../../../fps/Content/Materials/Pending.uasset" + tail)
        self.assertEqual(code, 1)
        report = json.loads(output)
        self.assertEqual(report["blocked"], ["Content/Materials/Pending.uasset"])
        self.assertEqual(report["unlisted"], ["Content/maps/a,b"])

    def test_unreal_csv_rejects_malformed_input(self):
        header = "ChunkId, Filename, ChunkType\n"
        for listing in ("", header, header + "bad, a, BulkData", header + "too,few",
                        header + '"unterminated', "ChunkId, Filename, Filename, ChunkType\n"):
            with self.subTest(listing=listing):
                code, output = self.invoke_csv(listing)
                self.assertEqual(code, 2)
                self.assertIn("INCONCLUSIVE", output)

    def test_iostore_positive_findings(self):
        packages = listed_iostore_packages(
            "fps-Windows 2aea669b6d505f3300000001 ExportBundleData ../../../fps/Content/Materials/Pending.uasset\n"
            "fps-Windows f2877ffee9dc43c200000009 ShaderCode -\n"
        )
        self.assertEqual(audit(manifest_entries(DATA), packages)["blocked"], ["Content/Materials/Pending.uasset"])
        with self.assertRaisesRegex(ValueError, "no recognizable"):
            listed_iostore_packages("failed to open directory index")


if __name__ == "__main__":
    unittest.main()

import contextlib
import hashlib
import io
import json
import struct
from pathlib import Path
import tempfile
import unittest
import zipfile
from unittest.mock import Mock, patch

import audit_pak_provenance as provenance

from audit_pak_provenance import audit, listed_iostore_packages, listed_packages, main, manifest_entries, path_origin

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

    def test_private_preview_media_in_pak_listing_is_blocked(self):
        code, output = self.invoke('Display: "/Game/Maps/Arena.umap"\nDisplay: "../../../fps/Content/Trial/DRIFT.WAV"')
        self.assertEqual(code, 1)
        self.assertEqual(json.loads(output)["private_preview_media_count"], 1)

    def test_private_preview_media_loose_in_outer_archive_is_blocked(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            manifest = root / "assets.json"
            manifest.write_text(json.dumps(DATA), encoding="utf-8")
            zip_path, pak_list = root / "test.zip", root / "pak.txt"
            pak_list.write_text('Display: "/Game/Maps/Arena.umap"\n1 files (1 bytes)\n', encoding="utf-8")
            pak = "fps/Content/Paks/fps-Windows.pak"
            with zipfile.ZipFile(zip_path, "w") as archive:
                for path in ("README_FIRST.txt", "licences/LICENSE", "licences/LICENSE-ARTWORK.md",
                             "licences/THIRD_PARTY_NOTICES.md", pak, "fps/Content/Trial/Drift.wav"):
                    archive.writestr(path, b"placeholder, not audio")
            out = io.StringIO()
            args = ["audit", "--manifest", str(manifest), "--archive", str(zip_path), "--archive-pak-list", pak, str(pak_list)]
            with patch("sys.argv", args), contextlib.redirect_stdout(out):
                self.assertEqual(main(), 1)
            self.assertEqual(json.loads(out.getvalue())["private_preview_media_count"], 1)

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
            total = "\nLogPakFile: Display: 1 files (10 bytes), (0 filtered bytes)."
            paths[0].write_text((first or 'Display: "/Game/Maps/Arena.umap"') + total, encoding="utf-8")
            paths[1].write_text((second or 'Display: "/Game/Maps/Arena.uexp"') + total, encoding="utf-8")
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
        self.assertEqual(json.loads(out)["listing_coverage"]["missing_pak_lists"],
                         ["Paks/base.pak", "Paks/patch.pak"])

    def test_zip_with_only_one_of_two_paks_is_inconclusive(self):
        code, out = self.invoke_two_pak_zip((("Paks/base.pak", 0),))
        self.assertEqual(code, 2)
        self.assertEqual(json.loads(out)["listing_coverage"]["missing_pak_lists"], ["Paks/patch.pak"])

    def test_two_distinct_mapped_paks(self):
        code, out = self.invoke_two_pak_zip((("Paks/base.pak", 0), ("Paks/patch.pak", 1)))
        self.assertEqual(code, 0)
        self.assertEqual(json.loads(out)["listing_coverage"]["missing_pak_lists"], [])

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

    PACKAGE, BULK, SCRIPTS, HEADER = ("00" * 11 + kind for kind in ("01", "02", "05", "06"))
    MAP_ROWS = ((PACKAGE, "../../../fps/Content/Maps/Arena.umap"), (BULK, "../../../fps/Content/Maps/Arena.ubulk"),
                (HEADER, "<ContainerHeader>"))

    @staticmethod
    def toc(ids, version=8, partitions=1):
        header = b"-==--==--==--==-" + struct.pack("<B3xII", version, 144, len(ids))
        return header.ljust(52, b"\0") + struct.pack("<I", partitions) + bytes(88) + bytes.fromhex("".join(ids))

    def invoke_containers(self, rows=MAP_ROWS, toc=None, bind=True, members=None, pak_list=None) -> tuple[int, str]:
        """Audit a ZIP with one pak and one container; `rows` is the listing, `toc` the real table."""
        toc = self.toc([chunk for chunk, _ in rows]) if toc is None else toc
        members = members or {"Paks/game.utoc": toc, "Paks/game.ucas": b""}
        pak_list = pak_list or ('LogPakFile: Display: Listing game.pak with mount point "../../../"\n'
                                'LogPakFile: Display: "Engine/Config/Base.ini" offset: 0, size: 1 bytes\n'
                                'LogPakFile: Display: "fps/fps.uproject" offset: 9, size: 1 bytes\n'
                                'LogPakFile: Display: 2 files (2 bytes), (0 filtered bytes).\n')
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "assets.json").write_text(json.dumps(DATA), encoding="utf-8")
            (root / "pak.txt").write_text(pak_list, encoding="utf-8")
            (root / "game.csv").write_text("Order, ChunkId, Filename, ChunkType\n" + "".join(
                f"{i}, {chunk}, {name}, Type\n" for i, (chunk, name) in enumerate(rows)), encoding="utf-8")
            with zipfile.ZipFile(root / "test.zip", "w") as archive:
                for name in ("README_FIRST.txt", "licences/LICENSE", "licences/LICENSE-ARTWORK.md",
                             "licences/THIRD_PARTY_NOTICES.md", "Paks/game.pak"):
                    archive.writestr(name, "")
                for name, data in members.items():
                    archive.writestr(name, data)
            argv = ["audit", "--manifest", str(root / "assets.json"), "--archive", str(root / "test.zip"),
                    "--archive-pak-list", "Paks/game.pak", str(root / "pak.txt")]
            argv += (["--archive-iostore-csv", "Paks/game.utoc"] if bind else ["--iostore-csv"]) + [str(root / "game.csv")]
            out = io.StringIO()
            with patch("sys.argv", argv), contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
                code = main()
            return code, out.getvalue()

    def test_only_declared_portraits_in_bound_pak_count(self):
        mesh = dict(path="Content/Weapons/AR.uasset", redistribution="RIXE_LICENCE",
                    license="CC_BY_NC_4_0", source_classification="RIXE_ORIGINAL_OWNER_APPROVED")
        record = dict(path="Content/Slate/Arsenal/AR.png", mesh=mesh["path"])
        group = dict(license=mesh["license"], files=[record])
        listing = 'Listing game.pak with mount point "../../../"\n"fps/Content/Slate/Arsenal/AR.png" offset: 0\n1 files (1 bytes)\n'
        with patch.dict(DATA, assets=[DATA["assets"][0], mesh], arsenal_portraits=group):
            code, out = self.invoke_containers(pak_list=listing)
            self.assertEqual(code, 0, out)
            self.assertEqual(json.loads(out)["project_packages_checked"], 1)
            code, out = self.invoke_containers()
            self.assertEqual(code, 2)
            self.assertEqual(json.loads(out)["missing_portraits"], ["fps/content/slate/arsenal/ar.png"])
            for other in ("Extra.png", "../AR.png", "AR.png.bak"):
                code, out = self.invoke_containers(pak_list=listing.replace("AR.png", other))
                self.assertEqual(code, 2)
                self.assertTrue(json.loads(out)["unknown_origin"])
            for field, value in (("redistribution", "BLOCKED_PENDING_VERIFICATION"),
                                 ("license", "other"), ("source_classification", "UNDETERMINED")):
                with patch.dict(mesh, {field: value}):
                    self.assertEqual(self.invoke_containers(pak_list=listing)[0], 2)
            with patch.dict(group, files=[record, record]):
                self.assertEqual(self.invoke_containers(pak_list=listing)[0], 2)

    def test_bound_container_can_be_cleared(self):
        code, out = self.invoke_containers()
        self.assertEqual(code, 0, out)
        report = json.loads(out)
        self.assertEqual(report["project_packages_checked"], 1)
        self.assertEqual(report["listed_paths"], {"project": 2, "generated": 1, "engine": 1, "unknown": 0})

    def test_same_listing_without_binding_is_inconclusive(self):
        code, out = self.invoke_containers(bind=False)
        self.assertEqual(code, 2)
        self.assertEqual(json.loads(out)["listing_coverage"]["missing_container_lists"], ["Paks/game.utoc"])

    def test_listing_of_another_container_is_refused(self):
        ids = [chunk for chunk, _ in self.MAP_ROWS]
        for other in (ids[:-1], ids + ["11" * 11 + "01"], ids[:-1] + ["11" * 11 + "06"], ids + ids[:1]):
            with self.subTest(ids=other):
                code, out = self.invoke_containers(toc=self.toc(other))
                self.assertEqual(code, 2)
                self.assertIn("does not describe the chunks", out)

    def test_unreadable_container_table_is_refused(self):
        ids = [chunk for chunk, _ in self.MAP_ROWS]
        for toc in (b"", bytes(400), self.toc(ids)[:-1], self.toc([]), self.toc(ids, version=9),
                    self.toc(ids, partitions=2)):
            with self.subTest(size=len(toc)):
                code, out = self.invoke_containers(toc=toc)
                self.assertEqual(code, 2)
                self.assertIn("INCONCLUSIVE", out)

    def test_package_chunk_without_a_name_is_refused(self):
        for name in ("", "<Unknown>"):
            with self.subTest(name=name):
                code, out = self.invoke_containers((*self.MAP_ROWS, ("11" * 11 + "01", name)))
                self.assertEqual(code, 2)
                self.assertIn("has no file name", out)

    def test_bound_container_reports_blocked_and_unlisted(self):
        for asset, expected in (("Materials/Pending", 1), ("New", 2)):
            with self.subTest(asset=asset):
                row = ("11" * 11 + "01", f"../../../fps/Content/{asset}.uasset")
                self.assertEqual(self.invoke_containers((*self.MAP_ROWS, row))[0], expected)

    def test_path_of_unknown_origin_is_inconclusive(self):
        path = "../../../fps/Plugins/Bought/Content/Gun.uasset"
        code, out = self.invoke_containers((*self.MAP_ROWS, ("11" * 11 + "01", path)))
        self.assertEqual(code, 2)
        self.assertEqual(json.loads(out)["unknown_origin"], [path])

    def test_container_files_must_be_pairs(self):
        toc = self.toc([chunk for chunk, _ in self.MAP_ROWS])
        for members in ({"Paks/game.utoc": toc},
                        {"Paks/game.utoc": toc, "Paks/game.ucas": b"", "Paks/other.ucas": b""}):
            with self.subTest(members=list(members)):
                code, out = self.invoke_containers(members=members)
                self.assertEqual(code, 2)
                self.assertEqual(len(json.loads(out)["listing_coverage"]["unpaired_container_files"]), 1)

    def test_truncated_pak_listing_is_refused(self):
        for tail in ("", "Display: 3 files (3 bytes)\n"):
            with self.subTest(tail=tail):
                code, out = self.invoke_containers(pak_list='Display: "Engine/Config/Base.ini" offset: 0\n' + tail)
                self.assertEqual(code, 2)
                self.assertIn("incomplete UnrealPak listing", out)

    def test_gpu_metadata_requires_bound_bytes_and_notice(self):
        name = "fps/Plugins/FSR/FSR.uplugin"
        notice = "licences/third-party/amd-fsr-ue-4-1-2.txt"
        digest = hashlib.sha256(b"reviewed").hexdigest()

        def extract(args, **kwargs):
            self.assertEqual(args[-1], "-Filter=" + name)
            dest = Path(args[3]) / name
            dest.parent.mkdir(parents=True)
            dest.write_bytes(Path(args[1]).read_bytes())
            return Mock(returncode=0)

        with (tempfile.TemporaryDirectory() as tmp,
              patch.dict(provenance.GPU_METADATA, {name: digest}),
              patch.dict(provenance.GPU_NOTICES, {"FSR": ("amd-fsr-ue-4-1-2.txt", digest)}),
              patch("audit_pak_provenance.subprocess.run", side_effect=extract)):
            archive = Path(tmp) / "build.zip"
            for data, terms in ((b"reviewed", b"reviewed"), (b"other", b"reviewed"),
                                (b"reviewed", b"wrong"), (b"reviewed", None)):
                with zipfile.ZipFile(archive, "w") as z:
                    z.writestr("a.pak", data)
                    if terms:
                        z.writestr(notice, terms)
                if data == terms:
                    self.assertEqual(provenance.verify_gpu_metadata(
                        archive, "a.pak", [name, name + ".extra"], Path("tool")), {name})
                    with self.assertRaises(ValueError):
                        provenance.verify_gpu_metadata(archive, "a.pak", [name, name], Path("tool"))
                else:
                    with self.assertRaises(ValueError):
                        provenance.verify_gpu_metadata(archive, "a.pak", [name], Path("tool"))

    def test_unverified_gpu_plugin_paths_stay_unknown(self):
        self.assertEqual(len(provenance.GPU_METADATA), 5)
        for path in [*provenance.GPU_METADATA, "fps/Plugins/FSR/Other.uasset",
                     "fps/Plugins/XeSS/Content/Localization/XeSS/fr/XeSS.locres"]:
            self.assertEqual(path_origin(path), "unknown")
        code, report = self.invoke_two_pak_zip(
            (("Paks/base.pak", 0), ("Paks/patch.pak", 1)), second='Display: "fps/Plugins/FSR/FSR.uplugin"')
        self.assertEqual(code, 2)
        self.assertEqual(json.loads(report)["unknown_origin"], ["fps/Plugins/FSR/FSR.uplugin"])

    def test_path_origin(self):
        for path, origin in (
                ("../../../fps/Content/Maps/Arena.umap", "project"),
                ("../../../fps/Content/ShaderArchive-fps-PCD3D_SM6-PCD3D_SM6.ushaderbytecode", "generated"),
                ("fps/Config/Windows/WindowsEngine.ini", "generated"),
                ("Engine/Plugins/PCG/Content/A.uasset", "engine"),
                ("Engine/Plugins/Marketplace/Bought/Content/A.uasset", "unknown"),
                ("Engine/../Other/A.uasset", "unknown"),
                ("fps/Content/Movies/Intro.mp4", "unknown"),
                ("Other/Engine/A.uasset", "unknown")):
            with self.subTest(path=path):
                self.assertEqual(path_origin(path), origin)

    def test_only_exact_frayshift_localization_outputs_are_generated(self):
        base = "../../../fps/Content/Localization/FRAYSHIFT/"
        for suffix in ("FRAYSHIFT.locmeta", "en/FRAYSHIFT.locres", "fr/FRAYSHIFT.locres", "zh-Hans/FRAYSHIFT.locres", "ja/FRAYSHIFT.locres"):
            with self.subTest(suffix=suffix):
                self.assertEqual(path_origin(base + suffix), "generated")
        for suffix in ("de/FRAYSHIFT.locres", "en/Other.locres", "en/FRAYSHIFT.po", "en/FRAYSHIFT.locmeta",
                       "en/extra.ttf", "fr/../en/FRAYSHIFT.locres", "FRAYSHIFT.locres"):
            with self.subTest(suffix=suffix):
                self.assertEqual(path_origin(base + suffix), "unknown")
        self.assertEqual(path_origin("../../../fps/Content/Localization/Other/en/FRAYSHIFT.locres"), "unknown")

    def test_iostore_positive_findings(self):
        packages = listed_iostore_packages(
            "fps-Windows 2aea669b6d505f3300000001 ExportBundleData ../../../fps/Content/Materials/Pending.uasset\n"
            "fps-Windows f2877ffee9dc43c200000009 ShaderCode -\n"
        )
        self.assertEqual(audit(manifest_entries(DATA), packages)["blocked"], ["Content/Materials/Pending.uasset"])
        with self.assertRaisesRegex(ValueError, "no recognizable"):
            listed_iostore_packages("failed to open directory index")



class LobbyArtPreparationTests(unittest.TestCase):
    def fixture(self):
        names = {name + ".bgra" for name in provenance.LOBBY_CROPS} | set(provenance.LOBBY_MAPS)
        payloads = {provenance.LOBBY_PREFIX + name: bytes([i]) * (589824 if name in provenance.LOBBY_MAPS else 4)
                    for i, name in enumerate(sorted(names))}
        source_names = {provenance.LOBBY_GROUP, *provenance.LOBBY_MAPS.values()}
        sources = {name: {"sha256": hashlib.sha256(name.encode()).hexdigest(),
                          "bytes": 100, "origin": "CHATGPT_IMAGE_GENERATED"} for name in source_names}
        files = []
        for path, payload in payloads.items():
            name = Path(path).name
            files.append({"path": path.removeprefix("fps/"), "sha256": hashlib.sha256(payload).hexdigest(),
                          "bytes": len(payload), "source": provenance.LOBBY_MAPS.get(name, provenance.LOBBY_GROUP),
                          "transform": "RESIZE_BGRA8_512X288" if name in provenance.LOBBY_MAPS else "LOSSLESS_BGRA8_CROP"})
        group = {"license": "CC_BY_NC_4_0", "redistribution": "RIXE_LICENCE", "credit": "FRAYSHIFT by zouavi; adapted from AI-generated concepts (ChatGPT)",
                 "owner_decision": "2027-01-01: fixture", "source_evidence": "fixture",
                 "sources": sources, "files": files}
        return dict(DATA, lobby_art=group), payloads

    def invoke_bound(self, *, verification=True, omit=None, extra=(), tamper=None,
                     attribution=True, loose=False, unbound=False):
        data, payloads = self.fixture()
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            manifest, archive, listing = root / "manifest.json", root / "fixture.zip", root / "list.txt"
            manifest.write_text(json.dumps(data), encoding="utf-8")
            member = "fps/Content/Paks/fixture.pak"
            notice = ("manifest group `lobby_art`, FRAYSHIFT by zouavi; adapted from AI-generated concepts (ChatGPT); "
                      "https://creativecommons.org/licenses/by-nc/4.0/") if attribution is True else (attribution or "not the attribution")
            with zipfile.ZipFile(archive, "w") as z:
                for path in ("README_FIRST.txt", "licences/LICENSE", "licences/LICENSE-ARTWORK.md"):
                    z.writestr(path, b"fixture")
                z.writestr("licences/THIRD_PARTY_NOTICES.md", notice)
                z.writestr(member, b"synthetic pak")
                if loose:
                    z.writestr(loose if isinstance(loose, str) else "fps/Content/Slate/Lobby/Group.png",
                               b"synthetic payload")
            names = [name for name in sorted(payloads) if name != omit] + list(extra)
            names += ["fps/Content/Maps/Arena.umap"]
            listing.write_text("\n".join(f'Display: "{name}"' for name in names)
                               + f"\n{len(names)} files (10 bytes)\n", encoding="utf-8")
            argv = ["audit", "--manifest", str(manifest), "--archive", str(archive)]
            argv += ["--pak-list", str(listing)] if unbound else ["--archive-pak-list", member, str(listing)]
            if verification:
                argv += ["--unrealpak", str(root / "tool.exe")]

            def extract(args, **kwargs):
                name = args[-1].removeprefix("-Filter=")
                self.assertIn(name, payloads)
                self.assertEqual(Path(args[1]).read_bytes(), b"synthetic pak")
                dest = Path(args[3]) / name
                dest.parent.mkdir(parents=True, exist_ok=True)
                payload = payloads[name]
                if name == tamper:
                    payload = bytes([payload[0] ^ 1]) + payload[1:]
                dest.write_bytes(payload)
                return Mock(returncode=0)

            out = io.StringIO()
            with (patch("sys.argv", argv), contextlib.redirect_stdout(out), contextlib.redirect_stderr(out),
                  patch("audit_pak_provenance.subprocess.run", side_effect=extract) as extraction):
                code = main()
                return code, out.getvalue(), extraction.call_count

    def test_exact_37_byte_verified_bound_art(self):
        code, result, calls = self.invoke_bound()
        self.assertEqual(code, 0)
        self.assertEqual(len(json.loads(result)["verified_lobby_art"]), 37)
        self.assertEqual(calls, 37)

    def test_manifest_path_inventory_source_and_digest_refused(self):
        data, _ = self.fixture()
        self.assertEqual(len(provenance.lobby_art_records(data)), 37)
        import copy
        for change in ("extra", "duplicate", "missing", "source", "bad_hash", "oversize", "wrong_license", "wrong_credit"):
            with self.subTest(change=change):
                bad = copy.deepcopy(data)
                files = bad["lobby_art"]["files"]
                if change == "extra":
                    files.append(dict(files[0], path="Content/Slate/Lobby/extra.bgra"))
                elif change == "duplicate":
                    files.append(dict(files[0]))
                elif change == "missing":
                    files.pop()
                elif change == "source":
                    files[0]["source"] = "unreviewed.png"
                elif change == "bad_hash":
                    files[0]["sha256"] = "0"
                elif change == "oversize":
                    files[0]["bytes"] = 4 * 512 * 288 + 4
                elif change == "wrong_credit":
                    bad["lobby_art"]["credit"] = "incorrect attribution"
                else:
                    bad["lobby_art"]["license"] = "unknown"
                with self.assertRaises(ValueError):
                    provenance.lobby_art_records(bad)

    def test_no_unrealpak_or_unbound_listing_never_clears(self):
        for kwargs in ({"verification": False}, {"unbound": True}):
            code, result, calls = self.invoke_bound(**kwargs)
            self.assertEqual(code, 2)
            self.assertEqual(len(json.loads(result)["missing_or_unverified_lobby_art"]), 37)
            self.assertEqual(calls, 0)

    def test_missing_resource_never_clears(self):
        name = provenance.LOBBY_PREFIX + "Map-Arena.bgra"
        code, result, _ = self.invoke_bound(omit=name)
        self.assertEqual(code, 2)
        self.assertEqual(json.loads(result)["missing_or_unverified_lobby_art"], [name])

    def test_unknown_bgra_case_alias_and_duplicate_are_refused(self):
        name = provenance.LOBBY_PREFIX + "Map-Arena.bgra"
        for extra in (provenance.LOBBY_PREFIX + "extra.bgra", name.upper(), name):
            code, result, _ = self.invoke_bound(extra=[extra])
            self.assertEqual(code, 2)
            if extra != name:
                self.assertIn(extra, json.loads(result)["unknown_origin"])
            else:
                self.assertIn("duplicate lobby resource", result)

    def test_wrong_bytes_and_unattributed_art_refused(self):
        for kwargs in ({"tamper": provenance.LOBBY_PREFIX + "Map-Arena.bgra"},
                       {"attribution": False},
                       {"attribution": "manifest group `lobby_art`\nFRAYSHIFT by zouavi; adapted from AI-generated concepts (ChatGPT); https://creativecommons.org/licenses/by-nc/4.0/"},
                       {"attribution": "manifest group `lobby_art`, adapted from AI-generated concepts (ChatGPT); https://creativecommons.org/licenses/by-nc/4.0/"}):
            code, result, _ = self.invoke_bound(**kwargs)
            self.assertEqual(code, 2)
            self.assertIn("INCONCLUSIVE", result)

    def test_extraction_timeout_fails_closed(self):
        import subprocess
        data, _ = self.fixture()
        records = provenance.lobby_art_records(data)
        name = next(iter(records))
        with patch("audit_pak_provenance.subprocess.run", side_effect=subprocess.TimeoutExpired("tool", 60)):
            with self.assertRaisesRegex(ValueError, "timed out verifying lobby art"):
                provenance.verify_lobby_art_pak(Path("fixture.pak"), [name], Path("tool"), records, Path("fixture"))

    def test_private_loose_concept_not_cleared(self):
        for path in ("fps/Content/Slate/Lobby/Group.png", "misc/02-Depot.png", "misc/unknown.bgra"):
            code, result, _ = self.invoke_bound(loose=path)
            self.assertEqual(code, 2)
            self.assertEqual(json.loads(result)["archive_inventory"]["unexpected_loose_lobby_art"], [path])


class LoadingArtAuditTest(unittest.TestCase):
    @staticmethod
    def fixture():
        # Public source-only suite: no approved art or private manifest is copied
        # into the checkout. The real payload proof belongs to the release audit.
        group = {"license": "CC_BY_NC_4_0", "redistribution": "RIXE_LICENCE",
                 "owner_decision": "2027-01-02: synthetic fixture, not an actual grant",
                 "credit": "FRAYSHIFT by zouavi", "source_evidence": "synthetic test only",
                 "sources": {name: {"bytes": size, "sha256": digest,
                                    "origin": "CHATGPT_IMAGE_GENERATED", "width": 1672, "height": 941}
                             for name, (size, digest) in provenance.LOADING_SOURCE_DIGESTS.items()},
                 "files": []}
        payloads = {}
        for name, source in provenance.LOADING_MAPS.items():
            path = provenance.LOADING_SOURCE_PREFIX + name
            payload = ("synthetic loading test: " + name).encode("ascii")
            payloads["fps/" + path] = payload
            group["files"].append({"path": path, "source": source, "bytes": len(payload),
                                   "sha256": hashlib.sha256(payload).hexdigest(),
                                   "runtime_sha1": hashlib.sha1(payload).hexdigest(),
                                   "transform": "CROP_RESIZE_JPEG_1600X900_Q94",
                                   "width": 1600, "height": 900})
        return dict(DATA, loading_art=group), payloads

    def test_absent_group_does_not_authorize_loading_payloads(self):
        self.assertEqual(provenance.loading_art_records(DATA), {})
        self.assertEqual(provenance.path_origin(provenance.LOADING_PREFIX + "Arena-Ultra.jpg"), "unknown")

    def invoke_bound(self, *, verification=True, omit=None, extra=(), tamper=None,
                     attribution=True, unbound=False, loose=None):
        data, payloads = self.fixture()
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            manifest = root / "assets.json"
            manifest.write_text(json.dumps(data), encoding="utf-8")
            archive, listing = root / "game.zip", root / "game.txt"
            member = "fps/Content/Paks/game.pak"
            notice = ("manifest group `loading_art`, FRAYSHIFT by zouavi; adapted from AI-generated concepts (ChatGPT); "
                      "https://creativecommons.org/licenses/by-nc/4.0/") if attribution else "unrelated notice"
            with zipfile.ZipFile(archive, "w") as z:
                for path in ("README_FIRST.txt", "licences/LICENSE", "licences/LICENSE-ARTWORK.md"):
                    z.writestr(path, b"fixture")
                z.writestr("licences/THIRD_PARTY_NOTICES.md", notice)
                z.writestr(member, b"synthetic pak")
                if loose:
                    z.writestr(loose, b"synthetic payload")
            names = [name for name in sorted(payloads) if name != omit] + list(extra)
            names += ["fps/Content/Maps/Arena.umap"]
            listing.write_text("\n".join(f'Display: "{name}"' for name in names)
                               + f"\n{len(names)} files (10 bytes)\n", encoding="utf-8")
            argv = ["audit", "--manifest", str(manifest), "--archive", str(archive)]
            argv += ["--pak-list", str(listing)] if unbound else ["--archive-pak-list", member, str(listing)]
            if verification:
                argv += ["--unrealpak", str(root / "tool.exe")]

            def extract(args, **kwargs):
                name = args[-1].removeprefix("-Filter=")
                self.assertIn(name, payloads)
                self.assertEqual(Path(args[1]).read_bytes(), b"synthetic pak")
                dest = Path(args[3]) / name
                dest.parent.mkdir(parents=True, exist_ok=True)
                payload = payloads[name]
                if name == tamper:
                    payload = bytes([payload[0] ^ 1]) + payload[1:]
                dest.write_bytes(payload)
                return Mock(returncode=0)

            out = io.StringIO()
            with (patch("sys.argv", argv), contextlib.redirect_stdout(out), contextlib.redirect_stderr(out),
                  patch("audit_pak_provenance.subprocess.run", side_effect=extract) as extraction):
                code = main()
                return code, out.getvalue(), extraction.call_count

    def test_exact_three_bound_and_byte_verified(self):
        code, result, calls = self.invoke_bound()
        self.assertEqual(code, 0)
        self.assertEqual(len(json.loads(result)["verified_loading_art"]), 3)
        self.assertEqual(calls, 3)

    def test_manifest_exact_sources_paths_and_transform(self):
        import copy
        data, _ = self.fixture()
        for change in ("missing", "extra", "duplicate", "alias", "source", "source_digest", "transform", "bad_digest", "oversize", "license"):
            with self.subTest(change=change):
                bad = copy.deepcopy(data)
                group = bad["loading_art"]
                files = group["files"]
                if change == "missing": files.pop()
                elif change == "extra": files.append(dict(files[0], path="Content/Slate/Loading/Other.jpg"))
                elif change == "duplicate": files.append(dict(files[0]))
                elif change == "alias": files[0]["path"] = files[0]["path"].upper()
                elif change == "source": files[0]["source"] = "other.png"
                elif change == "source_digest": group["sources"][files[0]["source"]]["sha256"] = "0" * 64
                elif change == "transform": files[0]["transform"] = "raw"
                elif change == "bad_digest": files[0]["sha256"] = "0"
                elif change == "oversize": files[0]["bytes"] = 2 ** 20 + 1
                else: group["license"] = "unknown"
                with self.assertRaises(ValueError):
                    provenance.loading_art_records(bad)

    def test_unbound_missing_or_no_extractor_fails_closed(self):
        name = provenance.LOADING_PREFIX + "Arena-Ultra.jpg"
        for kwargs in ({"verification": False}, {"unbound": True}, {"omit": name}):
            code, result, _ = self.invoke_bound(**kwargs)
            self.assertEqual(code, 2)
            self.assertIn(name, json.loads(result)["missing_or_unverified_loading_art"])

    def test_altered_payload_or_missing_attribution(self):
        name = provenance.LOADING_PREFIX + "Arena-Ultra.jpg"
        for kwargs in ({"tamper": name}, {"attribution": False}):
            code, result, _ = self.invoke_bound(**kwargs)
            self.assertEqual(code, 2)
            self.assertIn("INCONCLUSIVE", result)

    def test_unknown_alias_duplicate_and_raw_pak_paths(self):
        name = provenance.LOADING_PREFIX + "Arena-Ultra.jpg"
        for extra in (name.upper(), name, provenance.LOADING_PREFIX + "extra.jpg", provenance.LOADING_PREFIX + "01-Arene.png"):
            code, result, _ = self.invoke_bound(extra=[extra])
            self.assertEqual(code, 2)
            if extra == name:
                self.assertIn("duplicate loading resource", result)
            else:
                self.assertIn(extra, json.loads(result)["unknown_origin"])

    def test_raw_or_derivative_loose_files_not_authorized(self):
        for loose in ("misc/01-Arene.png", "fps/Saved/RixeArtReview/Loading-Depot-Ultra.png", "misc/Depot-Ultra.jpg"):
            code, result, _ = self.invoke_bound(loose=loose)
            self.assertEqual(code, 2)
            self.assertEqual(json.loads(result)["archive_inventory"]["unexpected_loose_loading_art"], [loose])



if __name__ == "__main__":
    unittest.main()

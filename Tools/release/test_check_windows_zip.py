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

    def test_detached_local_player_artifacts_refused(self):
        names = ("detached/Matches.txt", "detached/CAREER.BAK", "detached/Profile.txt",
                 "detached/Friends.txt", "detached/Servers.txt.tmp", "detached/Blocked.txt",
                 "detached/BackupFolder.txt", "detached/graphics.json",
                 "detached/Matches.corrupt-20270102-140000-2.txt",
                 "detached/Friends.before-import-20270102-140000.txt",
                 "detached/RIXE-Backup-20270102-140000.rixe",
                 "detached/RIXE-Statistiques-20270102-140000-parties.csv",
                 "detached/RixeLocal/renamed.txt", "detached/RixeSafety/renamed.txt",
                 "detached/SaveGames/renamed.txt")
        for name in names:
            with self.subTest(name=name):
                self.assertEqual(self.audit("fps.exe", name)["private local-player artifact"], 1)
        self.assertFalse(self.audit("fps.exe", "docs/Version.txt", "docs/Profile.txt.example",
                                    "licences/third-party/RIXE-Statistiques-format.txt"))

    def test_all_known_managed_player_artifacts_including_temps(self):
        names = (
            "detached/Pseudonym.txt",
            "detached/Pseudonym.bak.tmp",
            "detached/Pseudonym.corrupt-20270102-140000.txt.tmp",
            "detached/ControlProfiles.json",
            "detached/ControlProfiles.json.bak.tmp",
            "detached/ControlProfiles.conflict-20270102-140000-2.json",
            "detached/graphics.json.bak",
            "detached/LoadingScreen.jpg",
            "detached/LoadingScreen.txt.tmp",
            "detached/ServerBans.txt",
            "detached/ServerAdmin.log.old",
            "detached/display-before.txt",
            "detached/RixeEpic.txt",
            "detached/GameUserSettings.ini",
            "detached/EnhancedInputUserSettings.sav.bak.tmp",
            "detached/RIXE-Statistiques-20270102-140000-parties.csv.tmp",
            "detached/RIXE-Statistiques-20270102-140000.json.tmp",
            "detached/RIXE-Backup-20270102-140000.rixe.tmp",
            "detached/0123456789abcdef0123456789abcdef-Canopy-v3-open-move2.txt.tmp",
            "detached/Guest-Drift-v2-flow-hard-move2.txt",
            "detached/Crashes/crash.xml",
            "detached/Logs/ServerAdmin.log.old",
        )
        for name in names:
            with self.subTest(name=name):
                self.assertEqual(self.audit("fps.exe", name)["private local-player artifact"], 1)
        self.assertFalse(self.audit("fps.exe", "docs/Version.txt", "docs/LoadingScreen.jpg.example", "DefaultGameUserSettings.ini", "notes.tmp"))

    def test_private_preview_track_refused_in_any_case_and_wrapper(self):
        for name in ("fps/Content/Trial/Drift.wav", "Windows\\FPS\\Content\\TRIAL\\DRIFT.WAV",
                     "Drift.wav"):
            with self.subTest(name=name):
                self.assertEqual(self.audit("fps.exe", name)["private-preview-only media"], 1)
        self.assertFalse(self.audit("fps.exe", "docs/Drift.wav.txt"))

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

    def test_rust_launcher_or_tool_in_the_game_zip(self):
        for name in ("FRAYSHIFT-launcher.exe", "frayshift-launcher-1.0.exe", "Windows/Tools/rixe-integrity.exe",
                     "rixe-bugreport.exe", "RIXE-NetCheck.EXE"):
            for shipping in (False, True):
                with self.subTest(name=name, shipping=shipping):
                    problems = audit_entries(map(ZipInfo, ("fps.exe", name)), require_shipping_layout=shipping)
                    self.assertEqual(problems["Rust launcher or tool in the game ZIP"], 1)
                    # The Shipping checks still run after this refusal.
                    self.assertEqual("missing or empty third-party licence index" in problems, shipping)

    def test_other_names_and_a_tools_zip_are_not_a_mixed_game_zip(self):
        self.assertFalse(self.audit("fps.exe", "Tools/other.exe", "docs/frayshift-launcher.txt"))
        self.assertEqual(list(self.audit("rixe-netcheck.exe")),
                         ["missing fps.exe at archive root or inside one wrapper"])

    def test_symbolic_link(self):
        entry = ZipInfo("linked-file")
        entry.external_attr = 0o120777 << 16
        self.assertEqual(audit_entries([ZipInfo("fps.exe"), entry])["symbolic link"], 1)


INSTALLER = "Engine/Extras/Redist/en-us/vc_redist.x64.exe"
LICENCES = "licences/third-party/INDEX.txt"


class CliTest(unittest.TestCase):
    def run_zip(self, entries, digest_matches=True, shipping=False):
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "release.zip"
            with ZipFile(path, "w") as archive:
                for entry in entries:
                    name, payload = entry if isinstance(entry, tuple) else (entry, b"fixture")
                    archive.writestr(name, payload)
            sha = hashlib.sha256(path.read_bytes()).hexdigest() if digest_matches else "0" * 64
            args = [sys.executable, str(SCRIPT), str(path), "--sha256", sha]
            if shipping:
                args.append("--require-shipping-layout")
            return subprocess.run(args,
                                  capture_output=True, text=True, check=False)

    def test_cli_pass(self):
        result = self.run_zip(["fps.exe"])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("payload contents and startup not checked", result.stdout)

    def test_cli_refuses_a_rust_tool_in_both_configurations(self):
        names = ["fps.exe", "fps/Binaries/Win64/fps-Win64-Shipping.exe", INSTALLER, LICENCES]
        for shipping in (False, True):
            with self.subTest(shipping=shipping):
                self.assertEqual(self.run_zip(names, shipping=shipping).returncode, 0)
                result = self.run_zip(names + ["frayshift-launcher.exe"], shipping=shipping)
                self.assertEqual(result.returncode, 1)
                self.assertIn("Rust launcher or tool in the game ZIP (1)", result.stderr)

    def test_cli_wrong_digest(self):
        result = self.run_zip(["fps.exe"], digest_matches=False)
        self.assertEqual(result.returncode, 1)
        self.assertIn("SHA-256 mismatch", result.stderr)

    def test_cli_no_paths_in_failure(self):
        result = self.run_zip(["fps.exe", "Saved/ExampleName.log"])
        self.assertEqual(result.returncode, 1)
        self.assertNotIn("ExampleName", result.stdout + result.stderr)

    def test_shipping_layout_root_or_single_wrapper(self):
        for wrapper in ("", "Windows/"):
            with self.subTest(wrapper=wrapper):
                result = self.run_zip([wrapper + "fps.exe",
                                       wrapper + "fps/Binaries/Win64/fps-Win64-Shipping.exe",
                                       wrapper + INSTALLER, wrapper + LICENCES],
                                      shipping=True)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("build configuration, payload contents and startup not checked",
                              result.stdout)

    def test_development_layout_is_not_shipping(self):
        names = ["fps.exe", "fps/Binaries/Win64/fps.exe"]
        self.assertEqual(self.run_zip(names).returncode, 0)
        result = self.run_zip(names, shipping=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn("missing Shipping executable", result.stderr)

    def test_development_game_left_beside_the_shipping_one(self):
        names = ["fps.exe", "fps/Binaries/Win64/fps-Win64-Shipping.exe",
                 "fps/Binaries/Win64/fps.exe"]
        self.assertEqual(self.run_zip(names).returncode, 0)
        result = self.run_zip(names, shipping=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn("Development executable beside the Shipping one", result.stderr)

    def test_shipping_layout_needs_the_runtime_installer(self):
        names = ["fps.exe", "fps/Binaries/Win64/fps-Win64-Shipping.exe"]
        self.assertEqual(self.run_zip(names).returncode, 0)
        for extra in ([], [(INSTALLER, b"")], ["Other/" + INSTALLER]):
            with self.subTest(extra=extra):
                result = self.run_zip(names + extra, shipping=True)
                self.assertEqual(result.returncode, 1)
                self.assertIn("missing or empty Visual C++ runtime installer", result.stderr)

    def test_separate_mode_needs_no_installer_and_refuses_one(self):
        names = ["fps.exe", "fps/Binaries/Win64/fps-Win64-Shipping.exe", LICENCES]
        def entries(extra=()):
            result = [ZipInfo(name) for name in (*names, *extra)]
            for entry in result:
                entry.file_size = 1
            return result
        self.assertFalse(audit_entries(entries(), require_shipping_layout=True, runtime_installer="separate"))
        for name in (INSTALLER, "Other/VC_redist.x64.exe", "vc_redist.arm64.exe",
                     "Engine/Extras/Redist/en-us/UEPrereqSetup_x64.exe"):
            with self.subTest(name=name):
                problems = audit_entries(entries([name]), require_shipping_layout=True,
                                         runtime_installer="separate")
                self.assertEqual(list(problems), ["runtime installer in a game ZIP declared without one"])
        problems = audit_entries(entries(["FPS/setup.exe"]), require_shipping_layout=True,
                                 runtime_installer="separate")
        self.assertIn("unexpected executable in separate game ZIP", problems)
        with self.assertRaises(ValueError):
            audit_entries([], runtime_installer="separate")
        with self.assertRaises(ValueError):
            audit_entries([], runtime_installer="none")

    def test_runtime_installer_option_needs_the_shipping_layout(self):
        result = subprocess.run([sys.executable, str(SCRIPT), "absent.zip", "--sha256", "0" * 64,
                                 "--runtime-installer", "separate"], capture_output=True, check=False)
        self.assertEqual(result.returncode, 2)

    def test_shipping_layout_needs_the_licence_index(self):
        names = ["fps.exe", "fps/Binaries/Win64/fps-Win64-Shipping.exe", INSTALLER]
        for extra in ([], [(LICENCES, b"")], ["Other/" + LICENCES]):
            with self.subTest(extra=extra):
                result = self.run_zip(names + extra, shipping=True)
                self.assertEqual(result.returncode, 1)
                self.assertIn("missing or empty third-party licence index", result.stderr)

    def test_shipping_layout_refuses_the_direct3d_debug_layer(self):
        names = ["fps.exe", "fps/Binaries/Win64/fps-Win64-Shipping.exe", INSTALLER, LICENCES,
                 "fps/Binaries/Win64/D3D12/x64/d3d12SDKLayers.dll"]
        result = self.run_zip(names, shipping=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn("Direct3D debug layer", result.stderr)

    def test_shipping_layout_refuses_the_arm64_installer(self):
        names = ["fps.exe", "fps/Binaries/Win64/fps-Win64-Shipping.exe", INSTALLER, LICENCES,
                 INSTALLER.replace("x64", "arm64")]
        result = self.run_zip(names, shipping=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn("Visual C++ installer for another processor", result.stderr)

    def test_shipping_executable_must_share_launcher_wrapper(self):
        result = self.run_zip(["Windows/fps.exe",
                               "Other/fps/Binaries/Win64/fps-Win64-Shipping.exe"],
                              shipping=True)
        self.assertEqual(result.returncode, 1)
        self.assertNotIn("Other", result.stderr)

    def test_shipping_layout_rejects_empty_executables(self):
        result = self.run_zip([("fps.exe", b""),
                               ("fps/Binaries/Win64/fps-Win64-Shipping.exe", b"")],
                              shipping=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn("empty Windows launcher", result.stderr)
        self.assertIn("empty Shipping executable", result.stderr)

    def test_shipping_layout_rejects_two_launchers(self):
        result = self.run_zip(["fps.exe", "Windows/fps.exe",
                               "fps/Binaries/Win64/fps-Win64-Shipping.exe"],
                              shipping=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn("multiple Windows launcher locations", result.stderr)

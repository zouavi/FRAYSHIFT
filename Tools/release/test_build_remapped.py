"""Unit tests: fictitious paths, mocks only, no file written, no process, no network.

Run from this directory:  python -B -m unittest -v test_build_remapped
"""
import ast
import contextlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import unittest
from unittest import mock

sys.dont_write_bytecode = True
import build_remapped as br

PROFILE = r"C:\Users\Jean Démo"
CACHE = PROFILE + r"\.cargo"
SOURCE = r"D:\Mes Projets\Jeu Test"
TARGET = r"E:\Sortie Build\target"
CARGO = CACHE + r"\bin\cargo.exe"
REAL = ("Jean", "Users", "Mes Projets", "Jeu Test", "Sortie Build")


def manifest(tool):
    return rf"{SOURCE}\Tools\{tool}\Cargo.toml"


def plan(environ=None, **changes):
    values = dict(cargo=CARGO, profile=PROFILE, cargo_home=CACHE, source=SOURCE, target_dir=TARGET,
                  manifests=[(t, manifest(t)) for t in br.TOOLS])
    return br.make_plan(**(values | changes), environ={} if environ is None else environ)


def arguments(**changes):
    values = {"cargo": CARGO, "profile": PROFILE, "cargo-home": CACHE, "source": SOURCE,
              "target-dir": TARGET} | changes
    result = [x for name, value in values.items() if value is not None for x in ("--" + name, value)]
    return result + ["--manifest", "RixeIntegrity=" + manifest("RixeIntegrity")]


class Case(unittest.TestCase):
    def setUp(self):
        # Any real process or socket is a test failure.
        for target in ("subprocess.Popen", "os.system", "socket.socket"):
            patcher = mock.patch(target, side_effect=AssertionError("forbidden: " + target))
            patcher.start()
            self.addCleanup(patcher.stop)
        patcher = mock.patch.dict(os.environ, {"PATH": "fictitious"}, clear=True)
        patcher.start()
        self.addCleanup(patcher.stop)

    def main(self, argv):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            try:
                code = br.main(argv)
            except SystemExit as stop:
                code = stop.code
        return code, out.getvalue(), err.getvalue()

    def assertNoRealPath(self, text):
        for word in REAL:
            self.assertNotIn(word, text)


class PlanTests(Case):
    def test_exact_command_with_spaces(self):
        self.assertEqual(plan().commands["RixeNetCheck"], [
            CARGO, "build", "--release", "--locked", "--offline",
            "--manifest-path", manifest("RixeNetCheck"), "--target-dir", TARGET + r"\RixeNetCheck"])

    def test_encoded_flags_exact_and_nested_path_last(self):
        self.assertEqual(plan().env["CARGO_ENCODED_RUSTFLAGS"].split("\x1f"), [
            f"--remap-path-prefix={PROFILE}=/home",
            f"--remap-path-prefix={SOURCE}=/src",
            f"--remap-path-prefix={TARGET}=/target",
            f"--remap-path-prefix={CACHE}=/cargo"])

    def test_every_nested_path_follows_its_parent(self):
        p = plan(source=PROFILE + r"\dev\jeu", target_dir=PROFILE + r"\dev\jeu\target",
                 manifests=[("RixeIntegrity", PROFILE + r"\dev\jeu\Cargo.toml")])
        self.assertEqual([r for r, _ in p.remaps], ["profile", "cargo-home", "source", "target-dir"])

    def test_tool_order_is_fixed(self):
        p = plan(manifests=[(t, manifest(t)) for t in reversed(br.TOOLS)])
        self.assertEqual(tuple(p.commands), br.TOOLS)

    def test_subset_of_tools(self):
        p = plan(manifests=[("RixeLauncher", manifest("RixeLauncher"))])
        self.assertEqual(list(p.commands), ["RixeLauncher"])

    def test_one_spelling_of_slashes_and_drive(self):
        p = plan(source="d:/Mes Projets//Jeu Test/")
        self.assertEqual(str(p.paths["source"]), SOURCE)

    def test_invalid_paths_refused_for_every_role(self):
        bad = ("", " ", None, "relative\\x", r"C:relative", r"\rooted", r"\\server\share\x",
               r"\\?\C:\x", "C:\\", r"C:\a\..\b", r"C:\a=b", "C:\\a\x1fb", "C:\\a\nb", 'C:\\a"b',
               r"C:\USERS~1\x", r"C:\a.\b", "C:\\a \\b", r"C:\a:b", r"C:\a*", r" C:\a")
        for role in ("cargo", "profile", "cargo_home", "source", "target_dir"):
            for value in bad:
                with self.subTest(role=role, value=value), self.assertRaises(ValueError) as caught:
                    plan(**{role: value})
                if value and value.strip():
                    self.assertNotIn(value, str(caught.exception))

    def test_cargo_must_be_the_executable(self):
        for name in ("cargo", "cargo.bat", "cargo.cmd", "rustc.exe"):
            with self.subTest(name), self.assertRaises(ValueError):
                plan(cargo="C:\\outils\\" + name)

    def test_ambiguous_roles_refused(self):
        for change in ({"cargo_home": PROFILE.upper()}, {"target_dir": SOURCE},
                       {"target_dir": r"D:\Mes Projets"}):
            with self.subTest(change), self.assertRaises(ValueError):
                plan(**change)

    def test_bad_manifests_refused(self):
        one = manifest("RixeIntegrity")
        for pairs in ([], [("Autre", one)], [("rixeintegrity", one)], [("RixeIntegrity", "")],
                      [("RixeIntegrity", one)] * 2, [("RixeIntegrity", one), ("RixeNetCheck", one)],
                      [("RixeIntegrity", r"D:\ailleurs\Cargo.toml")],
                      [("RixeIntegrity", SOURCE + r"2\Cargo.toml")],
                      [("RixeIntegrity", SOURCE + r"\Cargo.lock")]):
            with self.subTest(pairs), self.assertRaises(ValueError):
                plan(manifests=pairs)

    def test_conflicting_environment_refused_without_its_value(self):
        for name in ("RUSTFLAGS", "rustflags", "CARGO_ENCODED_RUSTFLAGS", "CARGO_BUILD_RUSTFLAGS",
                     "CARGO_TARGET_X86_64_PC_WINDOWS_MSVC_RUSTFLAGS", "RUSTC", "RUSTC_WRAPPER",
                     "CARGO_BUILD_RUSTC_WORKSPACE_WRAPPER", "CARGO_BUILD_TARGET",
                     "CARGO_PROFILE_RELEASE_DEBUG"):
            with self.subTest(name), self.assertRaises(ValueError) as caught:
                plan(environ={name: PROFILE})
            self.assertIn(name.upper(), str(caught.exception))
            self.assertNoRealPath(str(caught.exception))

    def test_child_environment_and_parent_untouched(self):
        parent = {"Path": "x", "cargo_home": r"C:\ancien", "RUSTFLAGS": "", "CARGO_BUILD_JOBS": "2"}
        before = dict(parent)
        env = plan(environ=parent).env
        self.assertEqual(parent, before)
        self.assertIsNot(env, parent)
        self.assertNotIn("cargo_home", env)
        self.assertEqual((env["CARGO_HOME"], env["CARGO_NET_OFFLINE"], env["RUSTUP_AUTO_INSTALL"],
                          env["Path"], env["CARGO_BUILD_JOBS"]), (CACHE, "true", "0", "x", "2"))

    def test_summary_has_no_real_path(self):
        text = json.dumps(br.summary(plan(), "x"), ensure_ascii=False)
        self.assertNoRealPath(text)
        self.assertNotIn("\\", text)
        self.assertIn("<profile>=/home", text)


class CommandLineTests(Case):
    def test_default_is_plan_only(self):
        before = dict(os.environ)
        with mock.patch.object(br, "execute") as execute, mock.patch.object(br, "check_disk") as disk:
            code, out, err = self.main(arguments())
        execute.assert_not_called()
        disk.assert_not_called()
        self.assertEqual((code, err, dict(os.environ)), (0, "", before))
        self.assertEqual(json.loads(out)["status"], "plan only, nothing executed")
        self.assertNoRealPath(out)

    def test_missing_parameters(self):
        for name in ("cargo", "profile", "cargo-home", "source", "target-dir"):
            with self.subTest(name):
                code, out, err = self.main(arguments(**{name: None}))
                self.assertEqual((code, out), (2, ""))
                self.assertIn("--" + name, err)
        self.assertEqual(self.main(arguments()[:-2])[0], 2)

    def test_repeated_unknown_or_abbreviated_options(self):
        for extra in (["--profile", PROFILE], ["--exec"], [PROFILE], ["--manifest", "RixeNetCheck"]):
            with self.subTest(extra):
                code, out, err = self.main(arguments() + extra)
                self.assertEqual((code, out), (2, ""))
                self.assertNoRealPath(err)


class ExecuteTests(Case):
    def test_runs_in_order_offline_without_shell(self):
        before = dict(os.environ)
        p = plan(environ=os.environ)
        with mock.patch.object(br, "check_disk") as disk, \
                mock.patch.object(subprocess, "run", return_value=mock.Mock(returncode=0)) as run:
            br.execute(p)
        disk.assert_called_once_with(p)
        self.assertEqual([c.args[0] for c in run.call_args_list], list(p.commands.values()))
        for call, tool in zip(run.call_args_list, br.TOOLS):
            self.assertIsInstance(call.args[0], list)
            self.assertIs(call.kwargs["shell"], False)
            self.assertIn("--offline", call.args[0])
            self.assertIn("--locked", call.args[0])
            self.assertEqual(call.kwargs["env"], p.env)
            self.assertEqual(call.kwargs["cwd"], rf"{SOURCE}\Tools\{tool}")
        self.assertEqual(dict(os.environ), before)

    def test_stops_at_first_failure(self):
        results = [mock.Mock(returncode=0), mock.Mock(returncode=101)]
        with mock.patch.object(br, "check_disk"), \
                mock.patch.object(subprocess, "run", side_effect=results) as run, \
                self.assertRaisesRegex(RuntimeError, "RixeNetCheck.*101"):
            br.execute(plan())
        self.assertEqual(run.call_count, 2)

    def test_start_failure_hides_the_path(self):
        with mock.patch.object(br, "check_disk"), \
                mock.patch.object(subprocess, "run", side_effect=FileNotFoundError(2, "x", CARGO)):
            code, out, err = self.main(arguments() + ["--execute"])
        self.assertEqual((code, out), (1, ""))
        self.assertNoRealPath(err)

    def test_explicit_execute_reports_not_scanned(self):
        with mock.patch.object(br, "check_disk"), \
                mock.patch.object(subprocess, "run", return_value=mock.Mock(returncode=0)) as run:
            code, out, _ = self.main(arguments() + ["--execute"])
        self.assertEqual((code, run.call_count), (0, 1))
        self.assertEqual(json.loads(out)["status"], "built, NOT scanned")
        self.assertIs(json.loads(out)["binaries_scanned"], False)
        self.assertNoRealPath(out)

    def disk(self, isfile=True, isdir=True, realpath=str):
        with mock.patch("os.path.isfile", return_value=isfile), \
                mock.patch("os.path.isdir", return_value=isdir), \
                mock.patch("os.path.realpath", side_effect=realpath):
            br.check_disk(plan())

    def test_disk_checks(self):
        self.disk()
        for bad in ({"isfile": False}, {"isdir": False},
                    {"realpath": lambda p: str(p).replace("Jeu Test", "jeu test")},
                    {"realpath": lambda p: str(p).replace(TARGET, r"F:\cible")}):
            with self.subTest(bad), self.assertRaises(ValueError) as caught:
                self.disk(**bad)
            self.assertNoRealPath(str(caught.exception))

    def test_disk_refusal_prevents_any_run(self):
        with mock.patch.object(br, "check_disk", side_effect=ValueError("x")), \
                mock.patch.object(subprocess, "run") as run, self.assertRaises(ValueError):
            br.execute(plan())
        run.assert_not_called()


class SourceTests(unittest.TestCase):
    def test_no_network_module_and_a_single_process_call(self):
        tree = ast.parse(Path(br.__file__).read_text(encoding="utf-8"))
        imported = {a.name for n in ast.walk(tree) if isinstance(n, ast.Import) for a in n.names}
        imported |= {n.module for n in ast.walk(tree) if isinstance(n, ast.ImportFrom)}
        self.assertEqual(imported, {"argparse", "dataclasses", "json", "os", "pathlib", "re",
                                    "subprocess", "sys"})
        used = [n.attr for n in ast.walk(tree) if isinstance(n, ast.Attribute)
                and isinstance(n.value, ast.Name) and n.value.id == "subprocess"]
        self.assertEqual(sorted(used), ["DEVNULL", "run"])


if __name__ == "__main__":
    unittest.main()

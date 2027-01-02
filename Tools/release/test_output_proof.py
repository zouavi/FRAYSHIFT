"""Unit tests of the output proof: fictitious paths, synthetic bytes, no file written.

Run from this directory:  python -B -m unittest -v test_build_remapped test_output_proof
"""
import ast
import contextlib
import hashlib
import io
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
from types import SimpleNamespace
import unittest
from unittest import mock

sys.dont_write_bytecode = True
import build_remapped as br
import output_proof as op
import test_build_remapped as base

TRIPLE = "x86_64-pc-windows-msvc"
NAMES = {"RixeIntegrity": "rixe-integrity.exe", "RixeNetCheck": "rixe-netcheck.exe",
         "RixeBugReport": "rixe-bugreport.exe", "RixeLauncher": "frayshift-launcher.exe"}
ROLES = {"profile": base.PROFILE, "cargo-home": base.CACHE, "source": base.SOURCE,
         "target-dir": base.TARGET}


def output(tool):
    return rf"{base.TARGET}\{tool}\{TRIPLE}\release\{NAMES[tool]}"


def pe(body=b"code", machine=0x8664, flags=0x0022, magic=0x20B, sections=1, optional=240, extra=0):
    """Smallest file accepted by is_pe; it is not a runnable program."""
    def n(value, size):
        return value.to_bytes(size, "little")
    start = 64 + 24 + optional + 40
    return (b"MZ" + bytes(58) + n(64, 4)
            + b"PE\0\0" + n(machine, 2) + n(sections, 2) + bytes(12) + n(optional, 2) + n(flags, 2)
            + n(magic, 2) + bytes(optional - 2)
            + b".text\0\0\0" + bytes(8) + n(len(body) + extra, 4) + n(start, 4) + bytes(16)
            + body)


class ProofCase(base.Case):
    def plan(self, **changes):
        return base.plan(**({"target": TRIPLE} | changes))

    def main(self, argv):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            try:
                code = op.main(argv)
            except SystemExit as stop:
                code = stop.code
        return code, out.getvalue(), err.getvalue()

    @contextlib.contextmanager
    def disk(self, files, links=(), junctions=(), folders=(), realpath=str, unreadable=()):
        """files: path -> bytes. Every parent of a file exists as a directory."""
        known = {str(p) for f in files for p in br.PureWindowsPath(f).parents} | set(folders)

        def lstat(path):
            name = str(path)
            if name not in files and name not in known:
                raise FileNotFoundError(2, "x", name)
            mode = stat.S_IFREG if name in files else stat.S_IFDIR
            return SimpleNamespace(st_mode=stat.S_IFLNK if name in links else mode,
                                   st_file_attributes=0x400 if name in junctions else 0)

        def opened(path, mode):
            self.assertEqual(mode, "rb")
            if str(path) in unreadable:
                raise PermissionError(13, "x", str(path))
            return io.BytesIO(files[str(path)])

        with mock.patch("os.lstat", side_effect=lstat), \
                mock.patch("os.path.realpath", side_effect=realpath), \
                mock.patch.object(op, "open", side_effect=opened, create=True):
            yield

    def refused(self, expected, data=None, tool="RixeIntegrity", **disk):
        files = {} if data is None else {output(tool): data}
        with self.disk(files, **disk), self.assertRaisesRegex(RuntimeError, expected) as caught:
            op.prove_output(self.plan(), tool)
        self.assertIn(tool, str(caught.exception))
        self.assertNoRealPath(str(caught.exception))


class TargetTests(ProofCase):
    def test_default_plan_is_unchanged(self):
        p = base.plan()
        self.assertEqual(p.outputs, {})
        for argv in p.commands.values():
            self.assertNotIn("--target", argv)
        self.assertEqual(set(br.summary(p, "x")),
                         {"status", "remaps_in_order", "commands", "binaries_scanned"})

    def test_explicit_target_only_extends_the_command(self):
        with_target, without = self.plan(), base.plan()
        for tool in br.TOOLS:
            self.assertEqual(with_target.commands[tool], without.commands[tool] + ["--target", TRIPLE])
        self.assertEqual(with_target.env, without.env)

    def test_exact_outputs(self):
        self.assertEqual({t: str(p) for t, p in self.plan().outputs.items()},
                         {t: output(t) for t in br.TOOLS})

    def test_outputs_only_for_requested_tools(self):
        p = self.plan(manifests=[("RixeLauncher", base.manifest("RixeLauncher"))])
        self.assertEqual(list(p.outputs), ["RixeLauncher"])

    def test_other_targets_refused_without_echo(self):
        for value in ("", " ", "x86_64-pc-windows-gnu", "i686-pc-windows-msvc", TRIPLE.upper(),
                      TRIPLE + " ", base.PROFILE + r"\cible.json"):
            with self.subTest(value), self.assertRaises(ValueError) as caught:
                self.plan(target=value)
            self.assertNoRealPath(str(caught.exception))

    def test_separate_build_directory_refused_only_with_a_target(self):
        environ = {"cargo_build_build_dir": base.PROFILE}
        base.plan(environ=environ)
        with self.assertRaisesRegex(ValueError, "CARGO_BUILD_BUILD_DIR") as caught:
            self.plan(environ=environ)
        self.assertNoRealPath(str(caught.exception))

    def test_command_line_target_rules(self):
        for extra in ([], ["--target", "autre"], ["--target", TRIPLE] * 2):
            with self.subTest(extra):
                code, out, err = self.main(base.arguments() + extra)
                self.assertEqual((code, out), (2, ""))
                self.assertIn("target:", err)
                self.assertNoRealPath(err)

    def test_helper_alone_refuses_to_build_with_a_target(self):
        with mock.patch.object(br, "execute") as execute:
            code, out, _ = base.Case.main(self, base.arguments() + ["--target", TRIPLE, "--execute"])
        self.assertEqual((code, out), (2, ""))
        execute.assert_not_called()


class ScanTests(ProofCase):
    def test_every_path_spelling_encoding_and_alignment(self):
        paths = self.plan().paths
        for role, path in ROLES.items():
            slashed = path.replace("\\", "/")
            for text in (path, path.upper(), path.lower(), path.swapcase(), slashed,
                         slashed.upper(), path.replace("\\", "\\\\"), path.replace("\\", "/", 1)):
                for encoding in ("utf-8", "utf-16-le"):
                    for shift in (0, 1):
                        data = b"\xff" * (64 + shift) + text.encode(encoding) + b"\xff" * 8
                        with self.subTest(role=role, text=text, encoding=encoding, shift=shift):
                            self.assertIn(role, op.leaks(data, paths))

    def test_generic_users_path(self):
        for text in (r"C:\Users\x", "c:/users/x", r"Z:\USERS\x", r"D:\\Users\\x", r"e:\uSeRs/x"):
            for encoding in ("utf-8", "utf-16-le"):
                for shift in (0, 1):
                    with self.subTest(text=text, encoding=encoding, shift=shift):
                        data = b"\xff" * shift + text.encode(encoding)
                        self.assertEqual(op.leaks(data, {}), ["generic windows-users"])

    def test_clean_content_accepted(self):
        for text in ("/home/.cargo/registry", "/src/main.rs", r"C:\Windows\System32", "users/x",
                     "C:Users", r"C:\Users", r"D:\Mes Projets\Autre", r"C:\UsersX\y"):
            for encoding in ("utf-8", "utf-16-le"):
                with self.subTest(text=text, encoding=encoding):
                    self.assertEqual(op.leaks(text.encode(encoding), self.plan().paths), [])

    def test_special_characters_are_literal(self):
        paths = {"source": br.PureWindowsPath(r"D:\a.b+(c)[d]^-&{e}")}
        self.assertEqual(op.leaks(rb"D:\a.b+(c)[d]^-&{e}\x", paths), ["source"])
        self.assertEqual(op.leaks(rb"D:\aXb+(c)[d]^-&{e}\x", paths), [])


class PeTests(ProofCase):
    def test_minimal_pe_accepted(self):
        self.assertTrue(op.is_pe(pe()))

    def test_false_or_truncated_pe_refused(self):
        good = pe()
        bad = {"empty": b"", "dos only": b"MZ", "text": b"not a program" * 50,
               "no MZ": b"ZM" + good[2:], "no PE": good.replace(b"PE\0\0", b"NE\0\0"),
               "header outside": good[:60] + b"\xff\xff\xff\x7f" + good[64:],
               "x86": pe(machine=0x14C), "arm64": pe(machine=0xAA64), "PE32": pe(magic=0x10B),
               "dll": pe(flags=0x2022), "object": pe(flags=0), "no section": pe(sections=0),
               "short optional header": pe(optional=96), "section outside": pe(extra=1),
               "last byte missing": good[:-1], "headers only": good[:200]}
        for name, data in bad.items():
            with self.subTest(name):
                self.assertFalse(op.is_pe(data))


class OutputTests(ProofCase):
    def test_proof_comes_from_the_bytes_read(self):
        for tool in br.TOOLS:
            data = pe(tool.encode())
            with self.subTest(tool), self.disk({output(tool): data}):
                self.assertEqual(op.prove_output(self.plan(), tool), {
                    "tool": tool, "file": NAMES[tool], "target": TRIPLE, "size": len(data),
                    "sha256": hashlib.sha256(data).hexdigest(), "path_scan": "passed"})

    def test_missing_empty_or_false_output(self):
        self.refused("missing")
        self.refused("empty", b"")
        self.refused("PE", b"MZ")
        self.refused("PE", pe(machine=0x14C))

    def test_output_elsewhere_is_missing(self):
        good = output("RixeIntegrity")
        for path in (good.replace("\\" + TRIPLE, ""), good.replace("release", "debug"),
                     good.replace("rixe-integrity", "RixeIntegrity"), output("RixeNetCheck")):
            with self.subTest(path), self.disk({path: pe()}), \
                    self.assertRaisesRegex(RuntimeError, "missing"):
                op.prove_output(self.plan(), "RixeIntegrity")

    def test_links_and_junctions_refused_at_every_level(self):
        path = br.PureWindowsPath(output("RixeIntegrity"))
        steps = [str(path)] + [str(p) for p in list(path.parents)[:4]]
        self.assertEqual(steps[-1], base.TARGET)
        for step in steps:
            for kind in ("links", "junctions"):
                with self.subTest(step=step, kind=kind):
                    self.refused("link or junction", pe(), **{kind: {step}})

    def test_redirected_or_differently_spelled_output_refused(self):
        for change in ((base.TARGET, r"F:\cible"), ("rixe-integrity.exe", "Rixe-Integrity.exe")):
            with self.subTest(change):
                self.refused("unexpected name", pe(), realpath=lambda p, c=change: str(p).replace(*c))

    def test_directory_or_unreadable_output_refused(self):
        path = output("RixeIntegrity")
        folders = [path, *map(str, br.PureWindowsPath(path).parents)]
        self.refused("regular file", folders=folders)
        self.refused("could not be read", pe(), unreadable={path})

    def test_size_limit(self):
        data = pe()
        with mock.patch.object(op, "MAX_SIZE", len(data)), self.disk({output("RixeIntegrity"): data}):
            self.assertEqual(op.prove_output(self.plan(), "RixeIntegrity")["size"], len(data))
        with mock.patch.object(op, "MAX_SIZE", len(data) - 1):
            self.refused("limit", data)

    def test_private_path_refused_by_label(self):
        for role, path in ROLES.items():
            for encoding in ("utf-8", "utf-16-le"):
                with self.subTest(role=role, encoding=encoding):
                    self.refused("private path.*" + role, pe(path.encode(encoding)))
        self.refused("private path.*windows-users", pe(rb"X:\Users\autre"))


class EndToEndTests(ProofCase):
    def all_arguments(self, *extra):
        result = base.arguments() + ["--target", TRIPLE]
        for tool in br.TOOLS[1:]:
            result += ["--manifest", f"{tool}={base.manifest(tool)}"]
        return result + list(extra)

    def run_main(self, files, codes=(0, 0, 0, 0), existing=()):
        results = [mock.Mock(returncode=code) for code in codes]
        with self.disk(files), mock.patch.object(br, "check_disk"), \
                mock.patch("os.path.lexists", side_effect=lambda p: str(p) in existing), \
                mock.patch.object(subprocess, "run", side_effect=results) as run:
            return *self.main(self.all_arguments("--execute")), run

    def test_plan_reads_nothing_and_proves_nothing(self):
        with mock.patch.object(br, "execute") as execute, \
                mock.patch.object(op, "read_output") as read, \
                mock.patch("os.path.lexists") as exists:
            code, out, err = self.main(self.all_arguments())
        for call in (execute, read, exists):
            call.assert_not_called()
        result = json.loads(out)
        self.assertEqual((code, err, result["status"]), (0, "", "plan only, nothing executed"))
        self.assertIs(result["binaries_scanned"], False)
        self.assertNotIn("proofs", result)
        self.assertEqual(result["commands"][0][-2:], ["--target", TRIPLE])
        self.assertEqual(result["expected_outputs"][3],
                         f"<target-dir>/RixeLauncher/{TRIPLE}/release/frayshift-launcher.exe")
        self.assertNoRealPath(out)

    def test_four_outputs_proved(self):
        files = {output(t): pe(t.encode()) for t in br.TOOLS}
        code, out, err, run = self.run_main(files)
        result = json.loads(out)
        self.assertEqual((code, err, run.call_count), (0, "", 4))
        self.assertEqual(result["status"], "built, every output proved")
        self.assertIs(result["binaries_scanned"], True)
        self.assertEqual([(p["file"], p["sha256"]) for p in result["proofs"]],
                         [(NAMES[t], hashlib.sha256(files[output(t)]).hexdigest()) for t in br.TOOLS])
        self.assertNoRealPath(out)
        for call in run.call_args_list:
            for option in ("--offline", "--locked"):
                self.assertIn(option, call.args[0])
            self.assertEqual(call.args[0][-2:], ["--target", TRIPLE])

    def test_one_bad_output_cancels_every_proof(self):
        good = {output(t): pe() for t in br.TOOLS}
        last = output("RixeLauncher")
        for name, files in {"missing": {k: v for k, v in good.items() if k != last},
                            "empty": good | {last: b""},
                            "leak": good | {last: pe(base.SOURCE.encode("utf-16-le"))}}.items():
            with self.subTest(name):
                code, out, err, _ = self.run_main(files)
                self.assertEqual((code, out), (1, ""))
                self.assertIn("RixeLauncher", err)
                self.assertNoRealPath(err)

    def test_failed_build_reads_no_output(self):
        with mock.patch.object(op, "read_output") as read:
            code, out, err, run = self.run_main({output(t): pe() for t in br.TOOLS}, codes=(0, 101))
        read.assert_not_called()
        self.assertEqual((code, out, run.call_count), (1, "", 2))
        self.assertNoRealPath(err)

    def test_older_output_directory_refused_before_any_run(self):
        code, out, err, run = self.run_main({output(t): pe() for t in br.TOOLS},
                                            existing={base.TARGET + r"\RixeLauncher"})
        run.assert_not_called()
        self.assertEqual((code, out), (2, ""))
        self.assertIn("RixeLauncher already exists", err)
        self.assertNoRealPath(err)


class SourceTests(unittest.TestCase):
    def test_no_network_no_process_and_read_only(self):
        tree = ast.parse(Path(op.__file__).read_text(encoding="utf-8"))
        imported = {a.name for n in ast.walk(tree) if isinstance(n, ast.Import) for a in n.names}
        self.assertFalse([n for n in ast.walk(tree) if isinstance(n, ast.ImportFrom)])
        self.assertEqual(imported, {"build_remapped", "hashlib", "os", "re", "stat", "string", "sys"})
        opens = [n for n in ast.walk(tree) if isinstance(n, ast.Call)
                 and isinstance(n.func, ast.Name) and n.func.id == "open"]
        self.assertEqual([n.args[1].value for n in opens], ["rb"])
        used = {n.attr for n in ast.walk(tree) if isinstance(n, ast.Attribute)
                and isinstance(n.value, ast.Name) and n.value.id == "os"}
        self.assertEqual(used, {"lstat", "path"})


if __name__ == "__main__":
    unittest.main()

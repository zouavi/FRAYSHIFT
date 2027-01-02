"""Invented data only: these tests prove the refusals, never a real release."""
from concurrent.futures import ThreadPoolExecutor
import contextlib
import copy
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import check_release_recipe as v

HERE = Path(__file__).resolve().parent
COMMIT, GAME, LAUNCHER = "a" * 40, "b" * 64, "c" * 64
PARAM = 'param([string]$Engine = "E", [string]$OutRoot = "O", [int]$LockTimeoutMin = 1,\n    [ValidateSet("Development", "Shipping")][string]$Config = "D", [string]$Repo = "", [ValidateSet("Bundled", "Separate")][string]$RuntimeInstaller = "")'
SCRIPT = PARAM + "\n" + "\n".join(marker for _, marker in v.GATES)
RELEASE_SCRIPT = (HERE / "make_release.ps1").read_text(encoding="utf-8")
# Runs the tool with a Python audit hook that refuses everything except reading files and two local Git reads.
GUARD = r"""
import os, sys
sys.path.insert(0, sys.argv[1])
import argparse, hashlib, json, pathlib, re, subprocess
import check_release_recipe as tool
def hook(event, args):
    if event == "subprocess.Popen":
        command = args[1] if isinstance(args[1], str) else subprocess.list2cmdline(args[1])
        words = command.replace('"', "").split()
        if words[0] != "git" or words[1] != "-C" or not {"rev-parse", "cat-file"} & set(words):
            os._exit(97)
    elif event == "open":
        mode, flags = args[1], args[2] or 0
        if (isinstance(mode, str) and set(mode) & set("wax+")) or flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT):
            if not isinstance(args[0], int):  # an int is the pipe of the Git process
                os._exit(98)
    elif event.split(".")[0] in ("socket", "urllib", "http", "ftplib", "smtplib", "winreg", "ctypes", "shutil") or event in (
            "os.system", "os.startfile", "os.startfile/2", "os.exec", "os.spawn", "os.posix_spawn", "os.remove", "os.rename",
            "os.mkdir", "os.rmdir", "os.chmod", "os.link", "os.symlink", "os.truncate", "os.utime"):
        os._exit(99)
sys.addaudithook(hook)
if sys.argv[2] == "--probe":
    exec(sys.argv[3])
    sys.exit(0)
sys.exit(tool.main(sys.argv[2:]))
"""


def guarded(*arguments):
    return subprocess.run([sys.executable, "-B", "-X", "utf8", "-c", GUARD, str(HERE), *map(str, arguments)],
                          capture_output=True, text=True, encoding="utf-8")


def snapshot(folder):
    return {str(p.relative_to(folder)): (p.stat().st_mtime_ns, p.read_bytes() if p.is_file() else None)
            for p in folder.rglob("*")}


class Gates(unittest.TestCase):
    def test_complete(self):
        self.assertEqual(v.check_gates(SCRIPT), [])
        self.assertEqual(v.check_gates(SCRIPT.replace("\n", "\r\n")), [])

    def test_each_gate_removed_or_commented(self):
        for name, marker in v.GATES:
            with self.subTest(name):
                self.assertTrue(v.check_gates(SCRIPT.replace(marker, "")))
                self.assertTrue(v.check_gates(SCRIPT.replace(marker, "# " + marker.replace("\n", "\n# "))))

    def test_checksum_moved_first(self):
        marker = v.GATES[-1][1]
        moved = PARAM + "\n" + marker + "\n" + SCRIPT.split("\n", 2)[2].replace(marker, "")
        self.assertIn("moved: " + v.GATES[-1][0], v.check_gates(moved))

    def test_skip_switch_refused(self):
        self.assertTrue(v.check_gates(SCRIPT.replace('[string]$RuntimeInstaller = "")', '[string]$RuntimeInstaller = "", [switch]$SkipAudit)')))


class ShippingGates(unittest.TestCase):
    """The real make_release.ps1 as text, then the same text with one way around the checks. It is never run."""

    def refused(self, old, new, count=1):
        self.assertIn(old, RELEASE_SCRIPT)
        self.assertTrue(v.check_shipping_gates(RELEASE_SCRIPT.replace(old, new, count)), (old, new))

    def test_real_script(self):
        self.assertEqual(v.check_gates(RELEASE_SCRIPT), [])
        self.assertEqual(v.check_shipping_gates(RELEASE_SCRIPT), [])
        self.assertEqual(v.check_shipping_gates(RELEASE_SCRIPT.replace("\n", "\r\n")), [])

    def test_each_line_removed_or_commented(self):
        code, lines = v.code_of(RELEASE_SCRIPT), v.SHIPPING_BLOCK.split("\n")
        self.assertEqual(code.count(v.SHIPPING_BLOCK), 1)
        for i in range(2, len(lines) - 2):  # between the braces
            for changed in ([], ["# " + lines[i]]):
                with self.subTest(line=lines[i], changed=changed):
                    block = "\n".join(lines[:i] + changed + lines[i + 1:])
                    self.assertTrue(v.check_shipping_gates(code.replace(v.SHIPPING_BLOCK, block)))

    def test_block_moved(self):
        # The comments are removed first, so that the block is one piece of text.
        code = v.code_of(RELEASE_SCRIPT)
        without = code.replace(v.SHIPPING_BLOCK, "\n")
        self.assertTrue(v.check_shipping_gates(without))
        self.assertTrue(v.check_shipping_gates(without + v.SHIPPING_BLOCK))
        zip_check = "$layout = @(if ($shipping)"
        self.assertTrue(v.check_gates(without.replace(zip_check, v.SHIPPING_BLOCK + zip_check)))

    def test_ways_around(self):
        anchor = "# Shipping only: the contents of this exact ZIP"
        after = "# Every asset of the paks and containers"
        for old, new in (
                (anchor, "if ($false) {\n" + anchor),
                (anchor, "$shipping = $false\n" + anchor),
                (anchor, "$runtimeMode = 'bundled'\n" + anchor),
                (after, "$proofKind = 'launcher'\n" + after),
                (anchor, "$script:hash = 'x'\n" + anchor),
                (anchor, "function Fail { }\n" + anchor),
                (anchor, "Set-Variable zip other.zip\n" + anchor),
                (anchor, "trap { continue }\n" + anchor),
                (anchor, "<#\n" + anchor),
                (anchor, "$unused = @'\n" + anchor),
                (anchor, 'Set-Content "$zip.sha256" $hash\n' + anchor),
                (after, "$contentsExit = 0\n" + after),
                (after, "$zip = 'other.zip'\n" + after),
                (after, "Write-Checksum\n" + after),
                ("exit 1 }", "exit 0 }"),
                ("--runtime-installer $reference", "--runtime-installer (Join-Path $pack $exe)"),
                ("--reference $reference --kind $proofKind", "--reference $reference"),
                ("--reference $reference --kind $proofKind", "--reference $reference --kind game"),
                (' -or ($contents -cmatch "^WARNING: ")', ""),
                ('"$Engine\\Engine\\Extras\\Redist', '"$pack\\Engine\\Extras\\Redist')):
            with self.subTest(new):
                self.refused(old, new)


class Evidence(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)
        (self.folder / "p.txt").write_bytes(b"invented")
        self.proof = {"path": "p.txt", "sha256": hashlib.sha256(b"invented").hexdigest()}

    def full(self, level):
        data = v.template(level)
        data["candidate"] = {"commit": COMMIT, "game_zip_sha256": GAME, "launcher_zip_sha256": LAUNCHER}
        for row in data["evidence"]:
            archive = v.EVIDENCE[row["id"]][2]
            row.update(result="pass", commit=COMMIT, date="2026-01-02", proof=[dict(self.proof)], environment="invented PC",
                       zip_sha256={"game": GAME, "launcher": LAUNCHER, None: ""}[archive])
        return data

    def problems(self, data, level=v.GAME):
        return v.check_evidence(data, self.folder, level)[0]

    def row(self, data, key):
        return next(row for row in data["evidence"] if row["id"] == key)

    def run_main(self, text, level=v.GAME):
        path = self.folder / "evidence.json"
        path.write_text(text, encoding="utf-8")
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            return v.main(["evidence", str(path), "--level", level]), out.getvalue()

    def test_complete_each_level(self):
        for level in v.LEVELS:
            self.assertEqual(self.problems(self.full(level), level), [], level)

    def test_template_is_never_go(self):
        for level in v.LEVELS:
            self.assertTrue(self.problems(v.template(level), level))

    def test_tracked_template_is_empty_and_current(self):
        tracked = json.loads((HERE / "release_evidence_template.json").read_text(encoding="utf-8"))
        self.assertEqual(tracked, v.template(v.OFFICIAL))
        for level in v.LEVELS:
            self.assertGreaterEqual(len(self.problems(tracked, level)), len(v.template(level)["evidence"]))

    def test_each_missing_or_failed_row(self):
        for level in v.LEVELS:
            for row in self.full(level)["evidence"]:
                data = self.full(level)
                data["evidence"] = [r for r in data["evidence"] if r["id"] != row["id"]]
                self.assertTrue(self.problems(data, level), row["id"])
                data = self.full(level)
                self.row(data, row["id"])["result"] = "fail"
                self.assertTrue(self.problems(data, level), row["id"])

    def test_private_file_is_not_enough_for_a_higher_level(self):
        self.assertTrue(self.problems(self.full(v.GAME), v.LAUNCHER))
        self.assertTrue(self.problems(self.full(v.LAUNCHER), v.OFFICIAL))
        # The launcher level does not forget the game lines.
        data = self.full(v.LAUNCHER)
        self.row(data, "J08")["result"] = "not_run"
        self.assertTrue(self.problems(data, v.LAUNCHER))

    def test_other_build_does_not_count(self):
        for field, value in (("commit", "d" * 40), ("zip_sha256", "d" * 64), ("date", "2999-01-01"), ("date", None), ("proof", [])):
            data = self.full(v.GAME)
            self.row(data, "J08")[field] = value
            self.assertTrue(self.problems(data), field)

    def test_static_is_not_real(self):
        for field, value in (("nature", v.STATIC), ("nature", None), ("environment", ""), ("environment", "  ")):
            data = self.full(v.GAME)
            self.row(data, "J08")[field] = value
            self.assertTrue(self.problems(data), (field, value))

    def test_proof_file(self):
        for item in ({"path": "absent.txt", "sha256": "0"}, {"path": "../p.txt"}, {"path": "C:/p.txt"}, {"path": "/p.txt"},
                     {"path": "p.txt", "sha256": "0" * 64}, "p.txt", {"path": ""}):
            data = self.full(v.GAME)
            self.row(data, "J04")["proof"] = [item]
            self.assertTrue(self.problems(data), item)

    def test_only_fresh_windows_can_be_deferred_and_only_before_1_0(self):
        self.assertEqual({key for key, line in v.EVIDENCE.items() if line[3]}, {"J12", "L07"})
        for key in v.EVIDENCE:
            for level in v.LEVELS:
                if level not in v.EVIDENCE[key][0]:
                    continue
                data = self.full(level)
                data["declared_limits"] = [key]
                self.row(data, key).update(result="not_run", reason="later")
                allowed = key in ("J12", "L07") and level != v.OFFICIAL
                self.assertEqual(not self.problems(data, level), allowed, (key, level))

    def test_deferral_must_be_declared_explained_and_not_a_failure(self):
        data = self.full(v.GAME)
        self.row(data, "J12").update(result="not_run", reason="deferred")
        self.assertTrue(self.problems(data))
        data["declared_limits"] = ["J12"]
        self.assertEqual(self.problems(data), [])
        for change in ({"result": "fail"}, {"reason": " "}):
            other = copy.deepcopy(data)
            self.row(other, "J12").update(change)
            self.assertTrue(self.problems(other), change)

    def test_malformed(self):
        for data in ([], {}, {"schema": 1}, {"schema": 1, "candidate": {}, "evidence": [None, {"id": []}]}):
            self.assertTrue(self.problems(data))
        data = self.full(v.GAME)
        data["evidence"].append(copy.deepcopy(data["evidence"][0]))
        self.assertTrue(self.problems(data))
        data = self.full(v.LAUNCHER)
        data["candidate"]["launcher_zip_sha256"] = GAME
        self.assertTrue(self.problems(data, v.LAUNCHER))

    def test_exit_codes_and_wording(self):
        complete = json.dumps(self.full(v.GAME))
        code, output = self.run_main(complete)
        self.assertEqual(code, 0)
        self.assertIn("NOT Windows 1.0", output)
        self.assertIn("not a GO", output)
        for text, expected in ((json.dumps(v.template(v.GAME)), 1), ("{}", 1), ("{", 2), ("", 2),
                               ('{"schema": 1, ' + complete[1:], 2)):  # the last one repeats a key
            code, output = self.run_main(text)
            self.assertEqual(code, expected, text[:20])
            self.assertNotIn("COMPLETE", output)


class ReadOnly(unittest.TestCase):
    """The tool runs under a guard that ends the process on any write, network access or other program."""

    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)

    def test_guard_detects(self):
        target = str(self.folder / "x")
        probes = ((f"open({target!r}, 'w')", 98), ("import socket; socket.socket()", 99),
                  (f"os.mkdir({target!r})", 99), (f"subprocess.run([{sys.executable!r}, '-V'])", 97),
                  ("subprocess.run(['git', '-C', '.', 'fetch'])", 97))
        with ThreadPoolExecutor(3) as pool:
            results = list(pool.map(lambda probe: guarded("--probe", probe[0]).returncode, probes))
        for (code, expected), result in zip(probes, results):
            self.assertEqual(result, expected, code)
        self.assertEqual(snapshot(self.folder), {})

    def test_evidence_and_template(self):
        shown = guarded("template")
        self.assertEqual(shown.returncode, 0, shown.stderr)
        path = self.folder / "evidence.json"
        path.write_text(shown.stdout, encoding="utf-8")
        before = snapshot(self.folder)
        self.assertEqual(guarded("evidence", path, "--level", v.OFFICIAL).returncode, 1)
        self.assertEqual(snapshot(self.folder), before)

    def test_gates_on_an_invented_repository(self):
        repo = self.folder / "repo"
        for name in v.REVIEWED:
            path = repo / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(RELEASE_SCRIPT.encode() if name == v.RELEASE else b"invented")
        for command in (["init", "-q"], ["add", "."],
                        ["-c", "user.name=t", "-c", "user.email=t@example.invalid", "-c", "commit.gpgsign=false",
                         "commit", "-q", "-m", "t"]):
            subprocess.run(["git", "-C", str(repo), "-c", "core.autocrlf=false", *command], check=True, capture_output=True)
        before = snapshot(self.folder)
        result = guarded("gates", "--repo", repo)
        # Every check is present, but these are not the reviewed scripts: never an agreement.
        self.assertEqual(result.returncode, 2, result.stdout + result.stderr)
        self.assertIn("TO REVIEW", result.stdout)
        for revision in (f"--output={self.folder / 'written'}", "absent"):
            self.assertEqual(guarded("gates", "--repo", repo, f"--rev={revision}").returncode, 2, revision)
        self.assertEqual(snapshot(self.folder), before)


if __name__ == "__main__":
    unittest.main()

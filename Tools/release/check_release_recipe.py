#!/usr/bin/env python3
"""Optional, read-only check of the private Windows release recipe (docs/WINDOWS_PRIVATE_RELEASE_RECIPE.md).

  gates --repo FOLDER [--rev HEAD]     are the existing checks still in make_release.ps1, in order?
  evidence FILE.json --level LEVEL     is the evidence file complete for this decision?
  template [--level LEVEL]             print an empty evidence file (always NO-GO)

Exit codes: 0 conforming or complete; 1 missing check or NO-GO; 2 to review or unreadable (never an agreement).
It starts, extracts, installs, downloads, signs and publishes nothing; it only reads files and the local Git
objects. No other script calls it and it replaces no check. It cannot know whether a proof is true, only that it
exists, is unchanged and names the right archive. Its result is never a GO: the owner decides.
"""
import argparse
from datetime import date
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys

RELEASE = "Tools/release/make_release.ps1"
# Git blobs read for this recipe on 31 Dec 2026; make_release checkout guards reviewed 1 Jan 2027.
# 2 Jan 2027: private-media refusal, exact V9 and loading payload/attribution checks reviewed.
# 2 Jan 2027: explicit separate Microsoft runtime mode, layered fail-closed checks reviewed.
# Another version is not wrong: it has to be read again.
REVIEWED = {
    RELEASE: "66326b6e1db0f9954b68940b586e72ab6a232567",
    "Tools/release/check_windows_zip.py": "ed707aa69ac6457c01642a2c0294c007f5361515",
    "Tools/release/verify_release_contents.py": "3aafaf848d24934551f5eca78848d7dd8de13fe2",
    "Tools/release/verify_runtime_installer.py": "f666624ba3c62a0aec4c27223c15a2d579eac24f",
    "Tools/release/audit_pak_provenance.py": "e4d2246dd2af3a7cd77cb01e4a1145b12f2953b6",
    "Tools/release/collect_third_party_licences.py": "b46e4aed94ea0fb2a3ab64d46ffa8d0a14530091",
}
PARAMETERS = {"Engine", "OutRoot", "LockTimeoutMin", "Config", "Repo", "RuntimeInstaller"}
# In execution order: what acts, and the refusal that follows it.
GATES = [
    ("explicit runtime mode for Shipping", 'if ($shipping -and -not $RuntimeInstaller) { Fail'),
    ("runtime mode not accepted for Development", 'if (-not $shipping -and $RuntimeInstaller) { Fail'),
    ("runtime mode bound to parameter", '$runtimeMode = if ($shipping) { $RuntimeInstaller.ToLowerInvariant() } else { "bundled" }'),
    ("prerequisites only in bundled Shipping", '$extra = @(if ($shipping -and $runtimeMode -eq "bundled") { "-prereqs" })'),
    ("clean checkout, untracked files included", "status --porcelain --untracked-files=all"),
    ("refusal of uncommitted files", "if ($dirty) { Fail"),
    ("HEAD equal to origin/main", "$head -ne $baseline) { Fail"),
    ("short name derived from pinned full commit", "$sha = (git -C $repo rev-parse --short=7 $head)"),
    ("new output folder", "if (Test-Path $work) { Fail"),
    ("Unreal lock", "if (-not (Enter-UeLock"),
    ("checkout rechecked after lock", 'Assert-ReleaseCheckout "after Unreal lock"'),
    ("packaging succeeded", 'if ($exit -ne 0 -or -not (Select-String -Path $buildLog -Pattern "BUILD SUCCESSFUL"'),
    ("checkout rechecked after packaging", 'Assert-ReleaseCheckout "after packaging"'),
    ("readable pak listing", "if ($pakExit -ne 0) { Fail"),
    ("no EOS component", "unexpected Epic Online Services runtime in package"),
    ("no private file", "if ($bad.Count -gt 0) { Fail"),
    ("complete licence texts", "if ($licenceExit -ne 0) { Fail"),
    ("ZIP digest", "$hash = (Get-FileHash -LiteralPath $zip"),
    ("Microsoft x64 installer present", "if ($shipping -and $runtimeMode -eq \"bundled\" -and -not (Test-Path (Join-Path $pack \"Engine\\Extras\\Redist\\en-us\\vc_redist.x64.exe\"))) { Fail"),
    ("Shipping layout required", '$layout = @(if ($shipping) { "--require-shipping-layout"; "--runtime-installer"; $runtimeMode })'),
    ("ZIP check", "if ($zipExit -ne 0) { Fail"),
    ("Microsoft reference outside the ZIP", '$reference = "$Engine\\Engine\\Extras\\Redist\\en-us\\vc_redist.x64.exe"'),
    ("Microsoft reference present", "if (-not (Test-Path -LiteralPath $reference -PathType Leaf)) { Fail"),
    ("ZIP contents check", 'if ($contentsExit -ne 0 -or -not ($contents -cmatch "^PASS: ") -or ($contents -cmatch "^WARNING: ")) { Fail'),
    ("Microsoft installer proven", 'if ($installerExit -ne 0 -or -not ($installer -cmatch "^PROVEN: ")) { Fail'),
    ("clear provenance", "if ($auditExit -ne 0) { Fail"),
    ("checkout rechecked before checksum", 'Assert-ReleaseCheckout "before checksum"'),
    ("extracted copy starts", "if (-not $alive -or $errors.Count -gt 0) { Fail"),
    (".sha256 written after the checks", "if ($shipping) {\n    Write-Checksum"),
]
# The two Shipping checks of the final ZIP, word for word without the comments: any other text is a problem.
SHIPPING_BLOCK = r'''
if ($shipping) {
    $reference = "$Engine\Engine\Extras\Redist\en-us\vc_redist.x64.exe"
    if (-not (Test-Path -LiteralPath $reference -PathType Leaf)) { Fail "Microsoft reference installer not found in the engine: $reference" }
    $proofKind = if ($runtimeMode -eq "separate") { "game-separate" } else { "game" }
    $about = @("zip: $zip", "zip sha256: $hash", "runtime mode: $runtimeMode", "reference: $reference")
    $ErrorActionPreference = "Continue"
    $global:LASTEXITCODE = 1
    $contents = @(& $python -B (Join-Path $repo "Tools\release\verify_release_contents.py") $zip --sha256 $hash --repo $repo --kind game --runtime-installer $reference --runtime-mode $runtimeMode 2>&1 | ForEach-Object { "$_" })
    $contentsExit = $LASTEXITCODE
    $ErrorActionPreference = "Stop"
    $about + $contents + "exit code: $contentsExit" | Out-File (Join-Path $work "verify-release-contents.log") -Encoding utf8
    Write-Output $contents
    if ($contentsExit -ne 0 -or -not ($contents -cmatch "^PASS: ") -or ($contents -cmatch "^WARNING: ")) { Fail "ZIP contents check failed (exit $contentsExit), see $work\verify-release-contents.log" }
    $ErrorActionPreference = "Continue"
    $global:LASTEXITCODE = 1
    $installer = @(& $python -B (Join-Path $repo "Tools\release\verify_runtime_installer.py") $zip --sha256 $hash --reference $reference --kind $proofKind 2>&1 | ForEach-Object { "$_" })
    $installerExit = $LASTEXITCODE
    $ErrorActionPreference = "Stop"
    $about + $installer + "exit code: $installerExit" | Out-File (Join-Path $work "verify-runtime-installer.log") -Encoding utf8
    Write-Output $installer
    if ($installerExit -ne 0 -or -not ($installer -cmatch "^PROVEN: ")) { Fail "Microsoft runtime installer not proven (exit $installerExit), see $work\verify-runtime-installer.log" }
}
'''
FAIL_FUNCTION = 'function Fail([string]$message) { Write-Output "FAIL: $message"; exit 1 }'
# What these checks rely on is set once in the whole script (a variable of the block: in the block only).
SET_ONCE = ("shipping", "RuntimeInstaller", "runtimeMode", "proofKind", "python", "zip", "hash", "reference", "contents", "contentsExit", "installer", "installerExit")

GAME, LAUNCHER, OFFICIAL = "private-game", "private-launcher", "windows-1.0"
LEVELS = (GAME, LAUNCHER, OFFICIAL)
# The launcher is handed over in addition to the game ZIP, so its level also needs every game line.
PRIVATE, WITH_LAUNCHER, FINAL = (GAME, LAUNCHER, OFFICIAL), (LAUNCHER, OFFICIAL), (OFFICIAL,)
# What a line proves. "static": files were read. "real": a program was run or a person played.
STATIC, REAL, DECISION = "static", "real", "decision"
# id: (levels that need it, nature, archive concerned, may be deferred before 1.0, text)
# Deferral: owner decision of 31 Dec 2026, freshly installed Windows only, private pre-release only.
EVIDENCE = {
    "J01": (PRIVATE, DECISION, "game", False, "Owner agreement for this commit; HEAD equals the fetched origin/main"),
    "J02": (PRIVATE, STATIC, None, False, "Required CI and secret scan green on the exact commit"),
    "J03": (PRIVATE, REAL, "game", False, "make_release.ps1 -Config Shipping with explicit RuntimeInstaller mode ended with code 0"),
    "J04": (PRIVATE, STATIC, "game", False, "Conclusive provenance report, code 0"),
    "J05": (PRIVATE, STATIC, "game", False, "verify_release_contents --kind game --runtime-installer: PASS"),
    "J06": (PRIVATE, STATIC, "game", False, "Microsoft reference: valid signature, approved digest"),
    "J07": (PRIVATE, REAL, "game", False, "Start through the root fps.exe of the extracted copy"),
    "J08": (PRIVATE, REAL, "game", False, "Complete Shipping match, host and client, restart, two maps"),
    "J09": (PRIVATE, REAL, "game", False, "Rollback rehearsed: old, candidate, old"),
    "J10": (PRIVATE, DECISION, "game", False, "Player notice, status and limits read by the owner"),
    "J11": (PRIVATE, STATIC, "game", False, "Delivered file: digest computed again after the copy"),
    "J12": (PRIVATE, REAL, "game", True, "Game on a freshly installed Windows without development tools"),
    "L01": (WITH_LAUNCHER, DECISION, "launcher", False, "Production public key compiled in, private key outside the repository"),
    "L02": (WITH_LAUNCHER, STATIC, "launcher", False, "verify_runtime_installer: PROVEN"),
    "L03": (WITH_LAUNCHER, STATIC, "launcher", False, "verify_release_contents --kind launcher with both references: PASS"),
    "L04": (WITH_LAUNCHER, STATIC, "launcher", False, "Signed descriptor verified, names the candidate game ZIP"),
    "L05": (WITH_LAUNCHER, REAL, "launcher", False, "Install, play, repair, return to the previous version"),
    "L06": (WITH_LAUNCHER, DECISION, "launcher", False, "Player instructions: Microsoft installer first; game ZIP as fallback"),
    "L07": (WITH_LAUNCHER, REAL, "launcher", True, "Launcher on a freshly installed Windows"),
    "W01": (FINAL, REAL, "game", False, "Two PCs: same network, then two networks"),
    "W02": (FINAL, REAL, "game", False, "Leave and return; early client exit explained (issue 296)"),
    "W03": (FINAL, REAL, "game", False, "Profile and rollback on the second PC (issue 254)"),
    "W04": (FINAL, REAL, "game", False, "Map balance played from both sides"),
    "W05": (FINAL, DECISION, "game", False, "Visual approval by the owner (issue 293)"),
    "W06": (FINAL, DECISION, None, False, "Written decision on each open 1.0 item (issues 250, 253, 255, 262)"),
    "W07": (FINAL, DECISION, "game", False, "Final acceptance by the owner (issue 257)"),
}
HEX40, HEX64 = re.compile(r"[0-9a-f]{40}"), re.compile(r"[0-9a-f]{64}")


def git(repo, *arguments):
    """Local reads only: no transport, no lazy fetch from a partial clone, no question."""
    environment = {**os.environ, "GIT_ALLOW_PROTOCOL": "none", "GIT_NO_LAZY_FETCH": "1",
                   "GIT_TERMINAL_PROMPT": "0", "GIT_OPTIONAL_LOCKS": "0"}
    return subprocess.run(["git", "-C", str(repo), *arguments], check=True, capture_output=True,
                          env=environment).stdout


def blob(repo, rev, path):
    # --end-of-options: a revision that looks like an option (--output=...) stays a revision.
    return git(repo, "rev-parse", "--verify", "--end-of-options", f"{rev}:{path}").decode().strip()


def code_of(text):
    """The script without its comment lines."""
    lines = text.replace("\r\n", "\n").split("\n")
    return "\n".join(line for line in lines if not line.lstrip().startswith("#"))


def check_shipping_gates(text):
    """Ways around the two Shipping checks of the final ZIP, found in the text of the script."""
    code, problems = code_of(text), []
    if "<#" in code or re.search(r"@['\"][ \t]*$", code, re.M):
        problems.append("block comment or here-string: the text cannot be checked")
    if code.count(SHIPPING_BLOCK) != 1:
        return problems + ["Shipping ZIP checks missing, repeated or changed"]
    start = code.index(SHIPPING_BLOCK)
    # Braces outside strings: the block must not depend on another condition, function or loop.
    before = re.sub(r'"(?:`.|[^"`])*"|\'[^\']*\'', "", code[:start], flags=re.S)
    if before.count("{") != before.count("}"):
        problems.append("Shipping ZIP checks inside another block")
    if code.count(FAIL_FUNCTION) != 1 or len(re.findall(r"\bfunction\s+(?:\w+:)?Fail\b", code, re.I)) != 1:
        problems.append("Fail changed or defined again")
    for name in SET_ONCE:
        if len(re.findall(rf"\$(?:\w+:)?{name}\s*[-+*/%]?=", code, re.I)) != 1:
            problems.append(f"${name} not set exactly once")
    if re.search(r"\b(?:Set-Variable|New-Variable|Set-Alias|New-Alias|Set-Item|trap|catch)\b", code, re.I):
        problems.append("indirect assignment, alias or caught error")
    # One definition, one call for each configuration, one place that writes the file: all after the checks.
    end = start + len(SHIPPING_BLOCK)
    for marker, count in (("Write-Checksum", 3), ("WriteAllText", 1), (".sha256", 1)):
        if code.count(marker) != count or code.count(marker, end) != count:
            problems.append(f"{marker}: expected {count} time(s), after the Shipping ZIP checks")
    return problems


def check_gates(text):
    """Problems found in the text of the script (comments ignored)."""
    code = code_of(text)
    problems, position = [], 0
    for name, marker in GATES:
        found = code.find(marker, position)
        if found < 0:
            problems.append(f"{'moved' if marker in code else 'missing'}: {name}")
        else:
            position = found + len(marker)
    block = re.search(r"^param\((.*?)\)\s*$", code, re.S | re.M)
    names = set(re.findall(r"\[\w+\]\$(\w+)", block.group(1))) if block else set()
    if names != PARAMETERS:
        problems.append("different parameters: " + (", ".join(sorted(names ^ PARAMETERS)) or "unreadable"))
    return problems


def gates(repo, rev):
    blobs = {path: blob(repo, rev, path) for path in REVIEWED}
    text = git(repo, "cat-file", "blob", blobs[RELEASE]).decode("utf-8-sig")
    problems = check_gates(text) + check_shipping_gates(text)
    changed = [path for path, expected in REVIEWED.items() if blobs[path] != expected]
    for tool in ("verify_release_contents.py", "verify_runtime_installer.py"):
        print(f"INFO: {tool} in make_release.ps1: {'mentioned' if tool in text else 'NOT called, run it by hand'}")
    for line in problems:
        print("PROBLEM:", line)
    for path in changed:
        print("TO REVIEW:", path)
    if problems:
        return 1
    if changed:
        return 2
    print(f"CONFORMING (static): {len(GATES)} checks present and in order, {len(REVIEWED)} scripts as reviewed. "
          "Nothing was run: this says nothing about any ZIP.")
    return 0


def template(level):
    return {"schema": 1, "candidate": {"commit": "", "game_zip_sha256": "", "launcher_zip_sha256": ""},
            "declared_limits": [],
            "evidence": [{"id": key, "nature": nature, "what": text, "result": "not_run", "commit": "",
                          "zip_sha256": "", "date": "", "environment": "", "proof": [], "reason": ""}
                         for key, (levels, nature, _, _, text) in EVIDENCE.items() if level in levels]}


def filled(value):
    return isinstance(value, str) and bool(value.strip())


def proof_problem(folder, item):
    """A proof is a file of the evidence folder, with its digest."""
    if not isinstance(item, dict) or not filled(item.get("path")):
        return "badly described proof"
    name = PurePosixPath(item["path"])
    if name.is_absolute() or ".." in name.parts or "\\" in item["path"] or ":" in item["path"]:
        return "proof path refused"
    path = folder.joinpath(*name.parts)
    if not path.resolve().is_relative_to(folder.resolve()) or not path.is_file():
        return f"proof not found: {name}"
    if not path.stat().st_size:
        return f"empty proof: {name}"
    with path.open("rb") as source:
        if hashlib.file_digest(source, "sha256").hexdigest() != item.get("sha256"):
            return f"proof changed: {name}"
    return None


def check_evidence(data, folder, level):
    """(reasons for the NO-GO, declared limits). Everything that is missing refuses."""
    if not isinstance(data, dict) or data.get("schema") != 1 or not isinstance(data.get("candidate"), dict) \
            or not isinstance(data.get("evidence"), list):
        return ["malformed evidence file"], []
    candidate, problems, limits, rows = data["candidate"], [], [], {}
    commit = candidate.get("commit")
    zips = {"game": candidate.get("game_zip_sha256"), "launcher": candidate.get("launcher_zip_sha256")}
    if not isinstance(commit, str) or not HEX40.fullmatch(commit):
        problems.append("candidate commit missing or incomplete")
    for kind in ["game"] if level == GAME else ["game", "launcher"]:
        if not isinstance(zips[kind], str) or not HEX64.fullmatch(zips[kind]):
            problems.append(f"ZIP SHA-256 missing: {kind}")
    if zips["game"] and zips["game"] == zips["launcher"]:
        problems.append("the game ZIP and the launcher ZIP must be two files")
    for row in data["evidence"]:
        key = row.get("id") if isinstance(row, dict) else None
        if not isinstance(key, str) or key not in EVIDENCE:
            problems.append(f"unknown evidence: {key}")
        elif key in rows:
            problems.append(f"duplicate evidence: {key}")
        else:
            rows[key] = row
    declared = data.get("declared_limits")
    declared = declared if isinstance(declared, list) else []
    for key, (levels, nature, archive, deferrable, text) in EVIDENCE.items():
        if level not in levels:
            continue
        row = rows.get(key, {})
        result = row.get("result")
        if result != "pass":
            if result == "not_run" and deferrable and level != OFFICIAL and key in declared and filled(row.get("reason")):
                limits.append(f"{key} deferred, still required before Windows 1.0: {text}")
            else:
                problems.append(f"{key} {'failed' if result == 'fail' else 'missing'} ({nature}): {text}")
            continue
        if row.get("nature") != nature:
            problems.append(f"{key}: {nature} evidence expected")
        if nature == REAL and not filled(row.get("environment")):
            problems.append(f"{key}: real evidence without its environment (PC, Windows, network)")
        if row.get("commit") != commit:
            problems.append(f"{key}: other commit")
        if archive and row.get("zip_sha256") != zips[archive]:
            problems.append(f"{key}: other archive")
        try:
            if date.fromisoformat(row.get("date")) > date.today():
                problems.append(f"{key}: future date")
        except (TypeError, ValueError):
            problems.append(f"{key}: date missing")
        proof = row.get("proof")
        if not isinstance(proof, list) or not proof:
            problems.append(f"{key}: no proof attached")
        else:
            problems += [f"{key}: {p}" for p in (proof_problem(folder, item) for item in proof) if p]
    return problems, limits


def unique_keys(pairs):
    if len({key for key, _ in pairs}) != len(pairs):
        raise ValueError("duplicate JSON key")
    return dict(pairs)


def main(argv=None):
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    one = commands.add_parser("gates")
    one.add_argument("--repo", type=Path, required=True)
    one.add_argument("--rev", default="HEAD")
    two = commands.add_parser("evidence")
    two.add_argument("file", type=Path)
    two.add_argument("--level", choices=LEVELS, required=True)
    three = commands.add_parser("template")
    three.add_argument("--level", choices=LEVELS, default=OFFICIAL)
    args = parser.parse_args(argv)
    if args.command == "template":
        print(json.dumps(template(args.level), ensure_ascii=False, indent=2))
        return 0
    try:
        if args.command == "gates":
            return gates(args.repo, args.rev)
        data = json.loads(args.file.read_text(encoding="utf-8-sig"), object_pairs_hook=unique_keys)
        problems, limits = check_evidence(data, args.file.parent, args.level)
    except (OSError, subprocess.CalledProcessError, ValueError) as error:
        print(f"UNREADABLE: {type(error).__name__}", file=sys.stderr)
        return 2
    for line in limits:
        print("LIMIT:", line)
    for line in problems:
        print("NO-GO:", line)
    if problems:
        return 1
    scope = "official Windows 1.0" if args.level == OFFICIAL else "private pre-release only, NOT Windows 1.0"
    print(f"FILE COMPLETE ({args.level}, {scope}): every line has an unchanged proof. This is not a GO: "
          "the tool cannot tell whether a proof is true. The owner decides.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

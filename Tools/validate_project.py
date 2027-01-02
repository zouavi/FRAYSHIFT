#!/usr/bin/env python3
"""Reproducible static checks and generator smoke tests for the RIXE repository."""
from __future__ import annotations

import ast
import hashlib
import importlib.util
import json
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "Tools"
sys.path.insert(0, str(TOOLS))


# EOS secret scan. Matches KEY = value, KEY=value, KEY: value and "KEY": "value" (INI, JSON, C++, Python, ...).
_EOS_SECRET_RE = re.compile(
    r"""["']?(?:ClientSecret|ClientEncryptionKey|EncryptionKey)["']?\s*[=:]\s*["']?([A-Za-z0-9+/=_-]{16,})""",
    re.I,
)
_PLACEHOLDER_RE = re.compile(r"your|replace|example|placeholder|changeme|dummy|sample|xxxx|todo|secret_here|_here$", re.I)
_BINARY_EXTS = (
    ".uasset", ".umap", ".png", ".jpg", ".jpeg", ".tga", ".bmp", ".gif", ".ico", ".psd", ".exr", ".hdr",
    ".wav", ".mp3", ".ogg", ".mp4", ".fbx", ".blend", ".pak", ".ucas", ".utoc", ".zip", ".7z", ".dll", ".exe",
    ".lib", ".so", ".dylib", ".pdf", ".ttf", ".otf", ".bin", ".ushaderbytecode", ".upk", ".jar",
)


def is_binary_name(name: str) -> bool:
    return name.lower().endswith(_BINARY_EXTS)


def find_eos_secret(text: str):
    """Return the first realistic EOS secret value found in text, else None.

    Realistic means 16+ secret-alphabet characters that are not a placeholder, are not a single repeated
    character, and contain a digit (so identifiers and prose that merely name the key are ignored).
    """
    for match in _EOS_SECRET_RE.finditer(text):
        value = match.group(1)
        if _PLACEHOLDER_RE.search(value) or len(set(value)) <= 2 or not any(c.isdigit() for c in value):
            continue
        return value
    return None


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"FAILED: {message}")


def load_json(path: Path):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        try:
            label = path.relative_to(ROOT)
        except ValueError:
            label = path
        raise SystemExit(f"FAILED: invalid JSON ({label}): {exc}") from exc


def run_generator(script: Path, output_dir: Path, *, timeout: int = 180) -> subprocess.CompletedProcess[str]:
    try:
        return subprocess.run(
            [sys.executable, str(script), str(output_dir)],
            cwd=ROOT,
            check=False,
            capture_output=True,
            text=True,
            timeout=timeout,
        )
    except subprocess.TimeoutExpired as exc:
        raise SystemExit(f"FAILED: {script.name} exceeded its {timeout}s timeout") from exc



def validate_dsl_sources() -> None:
    """Check balanced delimiters in DSL files and guard the scope-visibility regression."""
    dsl_dir = TOOLS / "dsl"
    dsl_files = sorted(
        path for path in dsl_dir.iterdir()
        if path.is_file() and path.suffix in {".txt", ".dsl"}
    )
    require(dsl_files, "no DSL source files found in Tools/dsl/")

    sources: dict[Path, str] = {}
    for path in dsl_files:
        try:
            source = path.read_text(encoding="utf-8")
        except OSError as exc:
            raise SystemExit(f"FAILED: cannot read DSL source ({path.relative_to(ROOT)}): {exc}") from exc

        openings: list[tuple[int, int]] = []
        in_string = False
        escaped = False
        line = 1
        column = 0

        for char in source:
            if char == "\n":
                line += 1
                column = 0
                continue
            column += 1

            if in_string:
                if escaped:
                    escaped = False
                elif char == "\\":
                    escaped = True
                elif char == '"':
                    in_string = False
                continue

            if char == '"':
                in_string = True
            elif char == "(":
                openings.append((line, column))
            elif char == ")":
                if not openings:
                    raise SystemExit(
                        f"FAILED: unmatched ')' in {path.relative_to(ROOT)} at {line}:{column}"
                    )
                openings.pop()

        label = path.relative_to(ROOT)
        require(not in_string, f"unterminated string in DSL source ({label})")
        if openings:
            open_line, open_column = openings[-1]
            raise SystemExit(
                f"FAILED: unmatched '(' in {label}, opened at {open_line}:{open_column}"
            )
        sources[path] = source

    scope_path = dsl_dir / "scope_apply.dsl"
    scope_source = sources.get(scope_path)
    require(scope_source is not None, "missing Tools/dsl/scope_apply.dsl")
    expected_weapon_visibility = (
        "(Rendering|SetVisibility (Class|BPShooterWeaponBase|GetFPWeapon wp) (not Show) false)"
    )
    require(
        expected_weapon_visibility in scope_source,
        "scope_apply.dsl must restore first-person weapon visibility when scope mode is disabled",
    )



def validate_web_prototype_syntax() -> None:
    """Parse standalone and inline prototype-web JavaScript before it reaches main."""
    node = shutil.which("node")
    if node is None:
        print("NOTE: node not found; prototype-web JavaScript syntax was not checked.")
        return

    scripts = sorted((ROOT / "prototype-web").glob("*.js"))
    require(scripts, "no JavaScript files found in prototype-web/")
    for path in scripts:
        result = subprocess.run(
            [node, "--check", str(path)],
            check=False, capture_output=True, text=True, timeout=60,
        )
        require(
            result.returncode == 0,
            f"invalid JavaScript syntax ({path.relative_to(ROOT)}): {result.stderr[-1000:]}",
        )

    # The old browser prototype also contains inline scripts in its HTML demo.
    # Check JavaScript script blocks while skipping external scripts and data blocks.
    script_pattern = re.compile(r"<script\b([^>]*)>(.*?)</script[^>]*>", re.IGNORECASE | re.DOTALL)
    for html_path in sorted((ROOT / "prototype-web").glob("*.html")):
        try:
            html_source = html_path.read_text(encoding="utf-8")
        except OSError as exc:
            raise SystemExit(
                f"FAILED: cannot read prototype HTML ({html_path.relative_to(ROOT)}): {exc}"
            ) from exc

        for index, match in enumerate(script_pattern.finditer(html_source), start=1):
            attributes, script_source = match.groups()
            if re.search(r"\bsrc\s*=", attributes, re.IGNORECASE):
                continue
            type_match = re.search(
                r"""\btype\s*=\s*["']?([^"'\s>]+)""",
                attributes,
                re.IGNORECASE,
            )
            script_type = type_match.group(1).lower() if type_match else "text/javascript"
            if script_type not in {"text/javascript", "application/javascript", "module"}:
                continue
            if not script_source.strip():
                continue

            with tempfile.TemporaryDirectory(prefix="rixe-inline-js-") as tmp:
                script_path = Path(tmp) / f"{html_path.stem}-{index}.js"
                script_path.write_text(script_source, encoding="utf-8")
                result = subprocess.run(
                    [node, "--check", str(script_path)],
                    check=False, capture_output=True, text=True, timeout=60,
                )
            require(
                result.returncode == 0,
                f"invalid inline JavaScript in {html_path.relative_to(ROOT)} "
                f"(script {index}): {result.stderr[-1000:]}",
            )


def validate_phase_matrix(chronology: str, section_numbers: list[int]) -> None:
    """Keep the section 12.3 coverage table in step with the numbered specification."""
    header = re.search(r"^\|\s*Sections\s*\|\s*Phase\(s\)[^\n]*\n\|[-| :]+\|\n", chronology, re.M)
    require(header is not None, "missing phase matrix in specification section 12")
    covered = set()
    expected = set(section_numbers)
    for row in chronology[header.end():].splitlines():
        if not row.startswith("|"):
            break
        fields = [cell.strip() for cell in row[1:-1].split("|")] if row.endswith("|") else []
        require(len(fields) == 5 and all(fields), f"incomplete phase matrix row: {row}")
        span = re.fullmatch(r"(\d+)(?:\s*[-–]\s*(\d+))?", fields[0])
        require(span is not None, f"invalid section range in phase matrix: {fields[0]}")
        first, last = int(span[1]), int(span[2] or span[1])
        require(1 <= first <= last <= section_numbers[-1], f"invalid phase matrix range: {fields[0]}")
        for number in range(first, last + 1):
            require(number not in covered, f"section {number} repeated in phase matrix")
            covered.add(number)
    require(covered == expected, f"missing sections in phase matrix: {sorted(expected - covered)}")


def validate_spec_structure() -> None:
    """Guard the generated specification against missing sections, stale indexes and joined bullets."""
    spec_dir = ROOT / "spec"
    aggregate_path = ROOT / "CAHIER_DES_CHARGES_RIXE.md"
    aggregate = aggregate_path.read_text(encoding="utf-8")
    order_path = spec_dir / "ORDER.txt"
    order = [line.strip() for line in order_path.read_text(encoding="utf-8").splitlines() if line.strip()]
    require(order, "spec/ORDER.txt must not be empty")
    require(len(order) == len(set(order)), "spec/ORDER.txt contains duplicate file names")
    for name in order:
        require((spec_dir / name).is_file(), f"spec/ORDER.txt references a missing file: {name}")
    expected_files = {path.name for path in spec_dir.glob("*.md") if path.name != "INDEX.md"}
    require(set(order) == expected_files, "spec/ORDER.txt and spec/*.md are out of sync")
    section_numbers = []
    in_fence = False
    for line in aggregate.splitlines():
        if line.lstrip().startswith("```"):
            in_fence = not in_fence
            continue
        if not in_fence:
            match = re.match(r"^## (\d+)\.\s", line)
            if match:
                section_numbers.append(int(match.group(1)))
    require(section_numbers, "the aggregate specification has no numbered sections")
    require(section_numbers == list(range(1, max(section_numbers) + 1)), "numbered specification sections contain duplicates or gaps")
    chronology = [name for name in order if name.startswith("012-")]
    require(len(chronology) == 1, "expected one section 12 chronology")
    validate_phase_matrix((spec_dir / chronology[0]).read_text(encoding="utf-8"), section_numbers)
    index = (spec_dir / "INDEX.md").read_text(encoding="utf-8")
    for name in order:
        require(f"[{name}]({name})" in index, f"spec/INDEX.md is missing an entry for {name}")
    markdown_files = [aggregate_path, *spec_dir.glob("*.md")]
    for path in markdown_files:
        if path.name == "INDEX.md":
            continue
        for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
            require(re.search(r"\S\.-\s+[A-ZÀ-ÖØ-öø-ÿ]", line) is None,
                    f"malformed joined Markdown bullets in {path.relative_to(ROOT)}:{line_number}")

def validate_asset_provenance_manifest() -> None:
    """Require every committed Unreal package to have a hash-pinned rights/provenance record."""
    manifest_path = ROOT / "ASSET_PROVENANCE_MANIFEST.json"
    manifest = load_json(manifest_path)
    require(manifest.get("schema_version") == 1, "asset provenance manifest schema_version must be 1")
    entries = manifest.get("assets")
    require(isinstance(entries, list), "asset provenance manifest assets must be a list")
    recorded = {}
    for entry in entries:
        require(isinstance(entry, dict), "asset provenance manifest contains a non-object entry")
        path_text = entry.get("path")
        require(isinstance(path_text, str) and path_text, "asset manifest entry has no path")
        require(path_text not in recorded, f"duplicate asset manifest path: {path_text}")
        recorded[path_text] = entry

    # Slate portraits are staged as loose UFS resources, outside the Unreal package inventory.
    portraits = manifest["arsenal_portraits"]
    require(portraits["license"] == "CC_BY_NC_4_0", "weapon portrait licence changed")
    files = portraits["files"]
    paths = {p.relative_to(ROOT).as_posix() for p in (ROOT / "Content/Slate/Arsenal").rglob("*") if p.is_file()}
    require(len(paths) == len(files) == 18 and paths == {x["path"] for x in files},
            "arsenal portrait coverage mismatch")
    for item in files:
        data = (ROOT / item["path"]).read_bytes()
        source = recorded[item["mesh"]]
        require(source["license"] == portraits["license"] and source["redistribution"] == "RIXE_LICENCE",
                f"unverified portrait source: {item['mesh']}")
        require(len(data) == item["bytes"] and hashlib.sha256(data).hexdigest() == item["sha256"],
                f"weapon portrait changed: {item['path']}")

    actual_paths = {
        path.relative_to(ROOT).as_posix()
        for path in (ROOT / "Content").rglob("*")
        if path.is_file() and path.suffix.lower() in {".uasset", ".umap"}
    }
    require(set(recorded) == actual_paths,
            f"asset manifest coverage mismatch: {len(actual_paths - set(recorded))} unlisted, "
            f"{len(set(recorded) - actual_paths)} missing from Content")

    for path_text, entry in recorded.items():
        path = ROOT / path_text
        require(path.is_file(), f"asset manifest path does not exist: {path_text}")
        require(entry.get("bytes") == path.stat().st_size, f"asset manifest size changed: {path_text}")
        classification = entry.get("source_classification")
        require(classification in {
            "RIXE_CANDIDATE_UNVERIFIED",
            "EPIC_TEMPLATE_CANDIDATE_UNVERIFIED",
            "MIXED_MAP_DATA_UNVERIFIED",
            "UNDETERMINED",
            "EPIC_EXAMPLE_VERIFIED_EXACT",
            "EPIC_EXAMPLE_DERIVATIVE_MODIFIED",
            "EPIC_EXAMPLE_MAP_DATA_ADDED",
            "RIXE_ORIGINAL_OWNER_APPROVED",
        }, f"invalid provenance classification: {path_text}")
        if classification == "EPIC_EXAMPLE_VERIFIED_EXACT":
            # Byte-identical to the UE template: Epic EULA only, never a RIXE licence.
            require(entry.get("license") == "EPIC_UNREAL_EULA_EXAMPLE",
                    f"verified Epic Example must stay under the Unreal EULA: {path_text}")
            require(entry.get("redistribution") == "EPIC_EULA_TERMS_ONLY",
                    f"verified Epic Example redistribution must follow the EULA only: {path_text}")
            require(entry.get("rights_holder") == "Epic Games, Inc.",
                    f"verified Epic Example must name Epic as rights holder: {path_text}")
            require(isinstance(entry.get("source_evidence"), str) and entry["source_evidence"],
                    f"verified Epic Example needs recorded evidence: {path_text}")
        elif classification in {"EPIC_EXAMPLE_DERIVATIVE_MODIFIED", "EPIC_EXAMPLE_MAP_DATA_ADDED"}:
            # Owner decision of 1 Dec 2026: modified Examples (EULA 5(b)) are redistributed under
            # Epic's terms only; they never receive a RIXE licence.
            require(entry.get("license") == "EPIC_UNREAL_EULA_EXAMPLE_DERIVATIVE",
                    f"modified Epic Example must stay under the Unreal EULA: {path_text}")
            require(entry.get("redistribution") in {"EPIC_EULA_TERMS_ONLY", "BLOCKED_PENDING_VERIFICATION"},
                    f"modified Epic Example redistribution must follow the EULA only: {path_text}")
            require(str(entry.get("rights_holder", "")).startswith("Epic Games, Inc."),
                    f"modified Epic Example must name Epic as base rights holder: {path_text}")
            if entry.get("redistribution") == "EPIC_EULA_TERMS_ONLY":
                require(isinstance(entry.get("clearance"), str) and "Owner decision" in entry["clearance"],
                        f"cleared modified Epic Example needs the recorded owner decision: {path_text}")
        elif classification == "RIXE_ORIGINAL_OWNER_APPROVED":
            # Scope from THIRD_PARTY_NOTICES.md sections 1-2: logic -> PolyForm, artwork/maps -> CC BY-NC.
            require(path_text.startswith("Content/Rixe/"),
                    f"only Content/Rixe assets can be original RIXE assets: {path_text}")
            software = path_text.startswith((
                "Content/Rixe/Blueprints/", "Content/Rixe/Weapons/Blueprints/",
                "Content/Rixe/Input/", "Content/Rixe/UI/WBP_"))
            expected = "POLYFORM_NONCOMMERCIAL_1_0_0" if software else "CC_BY_NC_4_0"
            require(entry.get("license") == expected,
                    f"original RIXE asset must use {expected}: {path_text}")
            require(entry.get("redistribution") == "RIXE_LICENCE",
                    f"original RIXE asset redistribution must follow its RIXE licence: {path_text}")
            require(isinstance(entry.get("clearance"), str) and "Owner decision" in entry["clearance"],
                    f"original RIXE asset needs the recorded owner decision: {path_text}")
        else:
            require(entry.get("license") == "UNASSIGNED_PENDING_VERIFICATION",
                    f"unverified asset must not be assigned a RIXE licence: {path_text}")
            require(entry.get("redistribution") == "BLOCKED_PENDING_VERIFICATION",
                    f"unverified asset must remain blocked from redistribution: {path_text}")
        require(entry.get("source_evidence") is None or isinstance(entry.get("source_evidence"), str),
                f"invalid source evidence field: {path_text}")
        require(entry.get("rights_holder") is None or isinstance(entry.get("rights_holder"), str),
                f"invalid rights holder field: {path_text}")

        # GitHub stores ordinary binary blobs by Git object SHA-1. Compare the checked-out
        # bytes to the recorded blob so an asset replacement cannot silently inherit clearance.
        try:
            result = subprocess.run(
                ["git", "hash-object", "--", path_text],
                cwd=ROOT, check=False, capture_output=True, text=True, timeout=30,
            )
        except (OSError, subprocess.TimeoutExpired) as exc:
            raise SystemExit(f"FAILED: cannot hash asset ({path_text}): {exc}") from exc
        require(result.returncode == 0, f"git hash-object failed for {path_text}: {result.stderr[-500:]}")
        require(result.stdout.strip() == entry.get("git_blob_sha"),
                f"asset content changed; provenance evidence must be re-reviewed: {path_text}")

    require(manifest.get("asset_count") == len(entries),
            "asset provenance manifest asset_count does not match entries")


def validate_release_tests() -> None:
    """Run all release regressions even without optional generator dependencies."""
    # The release suite has grown; keep a bounded timeout that also accommodates HDD PCs.
    try:
        result = subprocess.run(
            [sys.executable, "-m", "unittest", "discover", "-s", "Tools/release",
             "-p", "test_*.py", "-v"],
            cwd=ROOT, capture_output=True, text=True, timeout=180, check=False,
        )
    except subprocess.TimeoutExpired as exc:
        raise SystemExit("FAILED: release tests exceeded the 180-second timeout") from exc
    output = result.stdout + result.stderr
    require(result.returncode == 0 and re.search(r"Ran [1-9]\d* tests?", output) is not None,
            f"release checks failed or ran no tests:\n{output}")
    print(output.strip())


def validate_fab_private_gitignore() -> None:
    """Prevent accidentally publishing raw free Fab Standard sources or local reports."""
    for path_text in (
        "FabPrivate/example.zip",
        "Content/FabPrivate/example.uasset",
        "ASSET_PROVENANCE_COMPARISON.json",
    ):
        result = subprocess.run(
            ["git", "check-ignore", "--quiet", path_text],
            cwd=ROOT, check=False, capture_output=True, text=True, timeout=30,
        )
        require(result.returncode == 0, f"private Fab/local evidence path is not Git-ignored: {path_text}")


def validate_template_provenance_auditor() -> None:
    """Exercise exact-path, exact-hash, changed-file, and not-found outcomes."""
    from audit_template_provenance import build_report, git_blob_sha1

    with tempfile.TemporaryDirectory(prefix="rixe-template-audit-") as tmp:
        base = Path(tmp)
        reference = base / "Reference" / "Content"
        reference.mkdir(parents=True)
        same_path = reference / "A.uasset"
        renamed_path = reference / "B.uasset"
        changed_path = reference / "C.umap"
        same_path.write_bytes(b"identical-binary")
        renamed_path.write_bytes(b"other-reference-binary")
        changed_path.write_bytes(b"newer-or-resaved-map")

        original = base / "original.bin"
        missing = base / "missing.bin"
        original.write_bytes(b"original-before-resave")
        missing.write_bytes(b"no-reference-match")

        entries = [
            {
                "path": "Content/A.uasset",
                "git_blob_sha": git_blob_sha1(same_path),
                "bytes": same_path.stat().st_size,
                "source_classification": "EPIC_TEMPLATE_CANDIDATE_UNVERIFIED",
                "license": "UNASSIGNED_PENDING_VERIFICATION",
                "redistribution": "BLOCKED_PENDING_VERIFICATION",
            },
            {
                "path": "Content/Renamed.uasset",
                "git_blob_sha": git_blob_sha1(same_path),
                "bytes": same_path.stat().st_size,
                "source_classification": "EPIC_TEMPLATE_CANDIDATE_UNVERIFIED",
                "license": "UNASSIGNED_PENDING_VERIFICATION",
                "redistribution": "BLOCKED_PENDING_VERIFICATION",
            },
            {
                "path": "Content/C.umap",
                "git_blob_sha": git_blob_sha1(original),
                "bytes": original.stat().st_size,
                "source_classification": "MIXED_MAP_DATA_UNVERIFIED",
                "license": "UNASSIGNED_PENDING_VERIFICATION",
                "redistribution": "BLOCKED_PENDING_VERIFICATION",
            },
            {
                "path": "Content/Missing.uasset",
                "git_blob_sha": git_blob_sha1(missing),
                "bytes": missing.stat().st_size,
                "source_classification": "RIXE_CANDIDATE_UNVERIFIED",
                "license": "UNASSIGNED_PENDING_VERIFICATION",
                "redistribution": "BLOCKED_PENDING_VERIFICATION",
            },
        ]
        report = build_report(
            {"asset_count": len(entries), "assets": entries},
            reference,
            "5.8",
            "Synthetic test fixture",
        )
        expected = {
            "EXACT_PATH_AND_BINARY_MATCH": 1,
            "EXACT_BINARY_MATCH_DIFFERENT_PATH": 1,
            "SAME_PATH_DIFFERENT_BINARY": 1,
            "NO_MATCH_FOUND": 1,
        }
        require(report.get("comparison_status_counts") == expected,
                "template provenance auditor returned unexpected comparison classifications")
        require(all(item.get("current_license_status") == "UNASSIGNED_PENDING_VERIFICATION"
                    for item in report["assets"]),
                "template provenance auditor must not alter licence status")
        require(all(item.get("current_redistribution_status") == "BLOCKED_PENDING_VERIFICATION"
                    for item in report["assets"]),
                "template provenance auditor must not alter redistribution status")


def validate_spec_splitter_collisions() -> None:
    """Regression-test repeated section headings without touching the working tree."""
    from split_spec import split_text

    source = (
        "# Preamble\n"
        "## 1. Repeated heading\n"
        "first body\n"
        "## 1. Repeated heading\n"
        "second body\n"
        "## 1. Repeated heading\n"
        "third body\n"
        "## 1. Repeated heading\n"
        "fourth body\n"
    )
    parts = split_text(source)
    names = [name for name, _, _ in parts]
    require(len(names) == len(set(names)), "spec splitter generated duplicate filenames")
    require("".join(body for _, _, body in parts) == source,
            "spec splitter collision handling changed the source text")


def validate_packaged_restart_maps() -> None:
    from packaged_listen_restart_test import FINISHED, MAPS, exit_record, map_after_each_restart, role_options

    with tempfile.TemporaryDirectory(prefix="restart evidence ") as directory:
        root = Path(directory)
        for role in ("host", "client"):
            log, options = role_options(root, role)
            user = root / role
            require(user.is_dir() and log.parent == user and f'-UserDir="{user.as_posix()}"' in options
                    and f'-abslog="{log.as_posix()}"' in options, f"{role}: expected isolated user and log paths")
    require(exit_record(1, 0, 0)["exited_before_cleanup"], "Early clean exit was ignored")
    require(not exit_record(2, None, 1)["exited_before_cleanup"], "Cleanup mistaken for early exit")
    require(exit_record(3, -1073741819, -1073741819)["exit_hex"] == "0xC0000005",
            "Windows exception code lost")

    for key, path in MAPS.items():
        asset = ROOT / "Content" / (path.removeprefix("/Game/") + ".umap")
        require(asset.is_file(), f"Missing packaged restart map: {asset}")
        name = asset.stem
        for role in ("host", "client"):
            report = f"Report: world=1 mode={role} map={name} time=3 pawn=Player"
            transition = report.replace(name, "Untitled_1").replace("pawn=Player", "pawn=none")
            carried = report.replace(name, "Untitled_2")
            valid = FINISHED.join([report, "\n".join([report, transition, carried]), report])
            require(map_after_each_restart(valid, role, name), f"{key}: rejected valid {role} reports")
            for middle in ("", transition, carried, report.replace(name, "WrongMap"), report.replace(role, "other")):
                invalid = FINISHED.join([report, middle, report])
                require(not map_after_each_restart(invalid, role, name),
                        f"{key}: accepted missing or incorrect {role} report")


def validate_runner_tests(pattern: str) -> None:
    """Run portable runner regressions as part of the existing static CI."""
    result = subprocess.run(
        [sys.executable, "-m", "unittest", "discover", "-s", "Tools", "-p", pattern, "-v"],
        cwd=ROOT, capture_output=True, text=True, timeout=120, check=False,
    )
    output = result.stdout + result.stderr
    require(result.returncode == 0 and re.search(r"Ran [1-9]\d* tests?", output) is not None,
            f"{pattern} regression checks failed or ran no tests:\n{output}")
    print(output.strip())


GENERATOR_DEPENDENCIES = ("numpy", "scipy")


def generator_dependencies_available() -> bool:
    """Tell whether the generator smoke tests can run; a missing dependency is fatal in CI.

    Only absence is tolerated: an installed but broken module still raises when the generators import it.
    """
    missing = [name for name in GENERATOR_DEPENDENCIES if importlib.util.find_spec(name) is None]
    if not missing:
        return True
    names = ", ".join(missing)
    # CI installs every dependency and must run the generators; a local Python may lack them.
    require(not os.environ.get("CI"),
            f"generator dependencies missing in CI: {names} (install requirements.txt); generator smoke tests are mandatory")
    print(f"PARTIAL: static checks passed; generator smoke tests SKIPPED (missing {names}; CI runs them).")
    return False


def main() -> None:
    validate_runner_tests("test_*.py")
    validate_release_tests()
    validate_packaged_restart_maps()
    validate_spec_splitter_collisions()
    validate_asset_provenance_manifest()
    validate_fab_private_gitignore()
    validate_template_provenance_auditor()
    validate_spec_structure()
    project = load_json(ROOT / "fps.uproject")
    require(project.get("EngineAssociation") == "5.8", "fps.uproject must target Unreal Engine 5.8")

    plugins = project.get("Plugins")
    require(isinstance(plugins, list), "fps.uproject: Plugins must be a list")
    plugin_names = [item.get("Name") for item in plugins if isinstance(item, dict)]
    require(len(plugin_names) == len(plugins), "fps.uproject: every plugin entry must be an object")
    require(all(isinstance(name, str) and name for name in plugin_names), "fps.uproject: plugin names must be non-empty strings")
    require(len(plugin_names) == len(set(plugin_names)), "fps.uproject: duplicate plugin names detected")

    plugin_by_name = {item["Name"]: item for item in plugins}
    editor_tool_plugins = ("ModelContextProtocol", "MCPClientToolset", "AllToolsets")
    for name in editor_tool_plugins:
        plugin = plugin_by_name.get(name)
        require(plugin is not None, f"fps.uproject: missing editor tooling plugin reference {name}")
        require(plugin.get("Enabled") is True, f"fps.uproject: {name} must remain enabled for local tooling")
        # These are Engine/Plugins/Experimental plugins shipped with every UE 5.8 install.
        # "Optional": true stopped them loading at all (editor and cook), so it is forbidden.
        require("Optional" not in plugin, f"fps.uproject: {name} must not be marked Optional (it then never loads)")
        require(plugin.get("TargetAllowList") == ["Editor"], f"fps.uproject: {name} must be Editor-only")
    require(
        plugin_by_name.get("ModelingToolsEditorMode", {}).get("TargetAllowList") == ["Editor"],
        "fps.uproject: ModelingToolsEditorMode must remain Editor-only",
    )
    # DefaultGame.ini scans GameFeatureData; the cook commandlet must load its class even
    # when the optional MCP plugins (which used to pull GameFeatures in) are skipped.
    require(
        plugin_by_name.get("GameFeatures", {}).get("Enabled") is True
        and plugin_by_name["GameFeatures"].get("TargetAllowList") == ["Editor"],
        "fps.uproject: GameFeatures must be enabled Editor-only for the GameFeatureData scan rule",
    )

    engine_ini = (ROOT / "Config/DefaultEngine.ini").read_text(encoding="utf-8")
    # Hardware ray tracing is compiled in for the Ultra preset (owner request, 12 Dec 2026) but must stay off by
    # default: it only runs when URixeGraphicsSubsystem switches r.RayTracing.Enable on at runtime.
    engine_lines = {line.strip() for line in engine_ini.splitlines()}
    if "r.RayTracing=True" in engine_lines:
        require(
            "r.RayTracing.EnableOnDemand=True" in engine_lines and "r.RayTracing.Enable=0" in engine_lines,
            "hardware ray tracing must remain disabled by default (r.RayTracing.Enable=0, on demand only)",
        )
    else:
        require("r.RayTracing=False" in engine_lines, "hardware ray tracing must remain disabled by default")

    # Phase 3: EOS credentials stay out of the repository (Tools/eos_local_config.py writes them
    # into Git-ignored user configs). The tracked default keeps the Null subsystem so a clone
    # without credentials still plays over LAN/direct IP.
    require(
        re.search(r"^DefaultPlatformService=Null\s*$", engine_ini, re.M) is not None,
        "DefaultEngine.ini: DefaultPlatformService must stay Null (no third-party online service)",
    )
    tracked = subprocess.run(["git", "-C", str(ROOT), "ls-files"], capture_output=True, text=True, check=True).stdout.split("\n")
    require("secrets.eos.json" not in tracked, "secrets.eos.json must never be committed")
    require(not any(re.match(r"Config/User[^/]*\.ini$", n) for n in tracked), "Config/User*.ini is a local layer and must never be committed")
    for name in tracked:
        if not name or is_binary_name(name):
            continue
        path = ROOT / name
        if not path.is_file():
            continue
        raw = path.read_bytes()
        if b"\0" in raw:
            continue
        try:
            text = raw.decode("utf-8")
        except UnicodeDecodeError as error:
            raise SystemExit(f"FAILED: {name}: not valid UTF-8 at byte {error.start} (accents would be shown wrong in the game)")
        require(find_eos_secret(text) is None, f"{name}: looks like an EOS client secret or encryption key; keep it in secrets.eos.json")
        require(not name.endswith(".ini") or "+Artifacts=" not in text,
                f"{name}: EOS artifacts (credentials) must not be committed")

    # Keep the configured startup assets aligned with the checked-in project content.
    required_configured_assets = {
        "EditorStartupMap": (" /Game/Variant_Shooter/Lvl_ArenaShooter.Lvl_ArenaShooter", ROOT / "Content/Variant_Shooter/Lvl_ArenaShooter.umap"),
        "GameDefaultMap": (" /Game/Variant_Shooter/Lvl_ArenaShooter.Lvl_ArenaShooter", ROOT / "Content/Variant_Shooter/Lvl_ArenaShooter.umap"),
        "ServerDefaultMap": (" /Game/Variant_Shooter/Lvl_ArenaShooter.Lvl_ArenaShooter", ROOT / "Content/Variant_Shooter/Lvl_ArenaShooter.umap"),
        "GlobalDefaultGameMode": (" /Game/Variant_Shooter/Blueprints/BP_ShooterGameMode.BP_ShooterGameMode_C", ROOT / "Content/Variant_Shooter/Blueprints/BP_ShooterGameMode.uasset"),
        "GlobalDefaultServerGameMode": (" /Game/Variant_Shooter/Blueprints/BP_ShooterGameMode.BP_ShooterGameMode_C", ROOT / "Content/Variant_Shooter/Blueprints/BP_ShooterGameMode.uasset"),
        "GameInstanceClass": (" /Game/Rixe/Blueprints/BP_RixeGameInstance.BP_RixeGameInstance_C", ROOT / "Content/Rixe/Blueprints/BP_RixeGameInstance.uasset"),
    }
    for key, (value, asset_path) in required_configured_assets.items():
        require(f"{key}={value.strip()}" in engine_ini, f"DefaultEngine.ini: unexpected or missing {key}")
        require(asset_path.is_file(), f"configured Unreal asset is missing: {asset_path.relative_to(ROOT)}")

    require("bUseSplitscreen=False" in engine_ini, "DefaultEngine.ini: split screen must remain disabled")
    input_ini = (ROOT / "Config/DefaultInput.ini").read_text(encoding="utf-8")
    require("bEnableMouseSmoothing=False" in input_ini, "DefaultInput.ini: mouse smoothing must remain disabled")

    editor_user_ini = (ROOT / "Config/DefaultEditorPerProjectUserSettings.ini").read_text(encoding="utf-8")
    require(
        "bAutoStartServer=False" in editor_user_ini,
        "DefaultEditorPerProjectUserSettings.ini: shared MCP server auto-start must remain disabled",
    )

    metadata = load_json(TOOLS / "weapons_meta.json")
    require(isinstance(metadata, dict) and metadata, "weapons_meta.json must contain weapon metadata")
    for name, data in metadata.items():
        require(isinstance(name, str) and name, "weapon metadata contains an invalid key")
        require(isinstance(data, dict), f"invalid metadata object for {name}")
        triangles = data.get("tris")
        require(isinstance(triangles, int) and triangles > 0, f"invalid triangle count for {name}")
        for key in ("sight", "mount_sight", "mount_muzzle", "mount_under", "mount_mag"):
            value = data.get(key)
            if value is not None:
                require(
                    isinstance(value, list)
                    and len(value) == 3
                    and all(isinstance(v, (int, float)) and math.isfinite(v) for v in value),
                    f"invalid {key} coordinates for {name}",
                )
        for key in ("eye", "fov", "line"):
            value = data.get(key)
            if value is not None:
                require(
                    isinstance(value, (int, float)) and math.isfinite(value),
                    f"invalid {key} value for {name}",
                )

    python_files = sorted(TOOLS.glob("*.py"))
    require(python_files, "no Python tools found in Tools/")
    for path in python_files:
        try:
            ast.parse(path.read_text(encoding="utf-8"), filename=str(path))
        except (OSError, SyntaxError) as exc:
            raise SystemExit(f"FAILED: invalid Python syntax ({path.relative_to(ROOT)}): {exc}") from exc

    validate_dsl_sources()
    validate_web_prototype_syntax()

    # CI installs every dependency and must run the generators; a local Python may lack them.
    if not generator_dependencies_available():
        return

    import rixe_weapons

    expected_keys = set(rixe_weapons.WEAPONS) | {f"att_{name}" for name in rixe_weapons.ATTS}
    require(set(metadata) == expected_keys, "weapons_meta.json keys do not match the weapon/accessory generators")

    for name, factory in rixe_weapons.WEAPONS.items():
        mesh, _ = factory()
        actual = sum(len(faces) for faces in mesh.tris.values())
        require(actual == metadata[name]["tris"], f"weapon mesh {name}: {actual} triangles, expected {metadata[name]['tris']}")
        blueprint = ROOT / f"Content/Rixe/Weapons/Blueprints/BP_Rixe_{name}.uasset"
        require(blueprint.is_file(), f"weapon Blueprint is missing: {blueprint.relative_to(ROOT)}")

    for name, factory in rixe_weapons.ATTS.items():
        mesh, _ = factory()
        actual = sum(len(faces) for faces in mesh.tris.values())
        expected = metadata[f"att_{name}"]["tris"]
        require(actual == expected, f"accessory mesh {name}: {actual} triangles, expected {expected}")

    for name, factory in rixe_weapons.IRONS.items():
        mesh = factory()
        actual = sum(len(faces) for faces in mesh.tris.values())
        require(actual > 0, f"iron-sight mesh {name} is empty")

    # Exercise the complete OBJ export pipeline, including iron sights and accessories.
    with tempfile.TemporaryDirectory(prefix="rixe-weapons-") as tmp:
        output_dir = Path(tmp)
        result = run_generator(TOOLS / "rixe_weapons.py", output_dir)
        require(result.returncode == 0, f"weapon generator failed: {result.stderr[-2000:]}")
        generated_metadata = load_json(output_dir / "meta.json")
        require(generated_metadata == metadata, "generated weapon metadata differs from Tools/weapons_meta.json")

        expected_obj_files = (
            [f"SM_Wpn_{name}.obj" for name in rixe_weapons.WEAPONS]
            + [f"SM_Wpn_{name}_Irons.obj" for name in rixe_weapons.IRONS]
            + [f"SM_Att_{name}.obj" for name in rixe_weapons.ATTS]
        )
        for filename in expected_obj_files:
            obj_path = output_dir / filename
            require(obj_path.is_file() and obj_path.stat().st_size > 0, f"OBJ export missing or empty: {filename}")
            obj_text = obj_path.read_text(encoding="utf-8")
            require("\nv " in obj_text and "\nf " in obj_text, f"OBJ export has no vertices/faces: {filename}")

    # Keep a small independent geometry smoke test for the shared mesh writer.
    with tempfile.TemporaryDirectory(prefix="rixe-meshgen-") as tmp:
        output = Path(tmp) / "mesh.obj"
        from rixe_meshgen import test_mesh

        triangle_count = test_mesh().write_obj(str(output))
        require(output.is_file() and output.stat().st_size > 0, "meshgen smoke test produced no OBJ file")
        require(triangle_count > 0 and "\nf " in output.read_text(encoding="utf-8"), "meshgen smoke OBJ contains no faces")

    # Test the scope texture generator in an isolated temporary directory.
    with tempfile.TemporaryDirectory(prefix="rixe-scope-") as tmp:
        output_dir = Path(tmp)
        try:
            result = subprocess.run(
                [sys.executable, str(TOOLS / "rixe_scope_texture.py")],
                cwd=output_dir,
                check=False,
                capture_output=True,
                text=True,
                timeout=180,
            )
        except subprocess.TimeoutExpired as exc:
            raise SystemExit("FAILED: scope texture generator exceeded its 180s timeout") from exc
        require(result.returncode == 0, f"scope texture generator failed: {result.stderr[-2000:]}")
        texture_path = output_dir / "T_RixeScope.png"
        require(texture_path.is_file() and texture_path.stat().st_size > 0, "scope texture PNG was not generated")
        from rixe_png import read_generated_rgba_png
        try:
            rgba = read_generated_rgba_png(texture_path, 4096, 1024)
        except (OSError, ValueError, zlib.error) as exc:
            raise SystemExit(f"FAILED: cannot read generated scope texture: {exc}") from exc
        center_index = (512 * 4096 + 2048) * 4
        transparent_index = (712 * 4096 + 2248) * 4
        center = rgba[center_index:center_index + 4]
        require(center[0] >= 240 and center[3] >= 240, "scope reticle center dot is missing")
        require(rgba[transparent_index + 3] == 0, "scope lens interior should retain transparency")

    print(
        f"OK: UE {project['EngineAssociation']}; {len(python_files)} Python tools; "
        f"{len(rixe_weapons.WEAPONS)} weapons; {len(rixe_weapons.IRONS)} iron sights; "
        f"{len(rixe_weapons.ATTS)} accessories; OBJ and scope PNG generation passed. "
        "No Unreal build or Blueprint load was performed."
    )


if __name__ == "__main__":
    main()

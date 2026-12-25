#!/usr/bin/env python3
"""Read-only comparison of UnrealPak text listings with the FRAYSHIFT asset manifest."""
from __future__ import annotations

import argparse
import csv
import json
from pathlib import Path, PurePosixPath
import re
import sys
import zipfile

ASSET_EXTENSIONS = {".uasset", ".umap"}
COOKED_EXTENSIONS = ASSET_EXTENSIONS | {".uexp", ".ubulk", ".uptnl"}
CLEAR = {"RIXE_LICENCE", "EPIC_EULA_TERMS_ONLY"}
BLOCKED = "BLOCKED_PENDING_VERIFICATION"
MOUNT = re.compile(r'^Mount point\s*[:=]?\s*(.+)$', re.IGNORECASE)
ENTRY = re.compile(r'^"([^"]+)"(?:\s.*)?$')


def content_key(path: str) -> str | None:
    normalized = path.replace("\\", "/")
    parts = normalized.split("/")
    lowered = [part.casefold() for part in parts]
    if lowered[:2] == ["", "game"]:
        relative = parts[2:]
    elif lowered[:1] == ["content"]:
        relative = parts[1:]
    elif "fps" in lowered:
        index = lowered.index("fps")
        if lowered[index + 1:index + 2] != ["content"]:
            return None
        relative = parts[index + 2:]
    else:
        return None
    if not relative or any(part in {"", ".", ".."} for part in relative):
        return None
    asset = PurePosixPath(*relative)
    if asset.suffix.casefold() not in COOKED_EXTENSIONS:
        return None
    return asset.with_suffix("").as_posix().casefold()


def manifest_entries(data: dict) -> dict[str, tuple[str, str]]:
    if not isinstance(data, dict) or data.get("schema_version") != 1:
        raise ValueError("unsupported provenance manifest")
    assets = data.get("assets")
    if not isinstance(assets, list) or not assets or data.get("asset_count") != len(assets):
        raise ValueError("manifest is empty or asset_count does not match")
    out = {}
    for entry in assets:
        if not isinstance(entry, dict):
            raise ValueError("invalid manifest record")
        path, status = entry.get("path"), entry.get("redistribution")
        if not isinstance(path, str) or not path.startswith("Content/"):
            raise ValueError("manifest record is not a project Content path")
        if not isinstance(status, str) or status not in CLEAR | {BLOCKED}:
            raise ValueError(f"{path}: unknown redistribution status")
        key = content_key(path)
        if key is None or PurePosixPath(path).suffix.casefold() not in ASSET_EXTENSIONS or key in out:
            raise ValueError(f"{path}: invalid or colliding package path")
        out[key] = (path, status)
    return out


def listed_packages(text: str) -> set[str]:
    mount = ""
    packages = set()
    for raw in text.splitlines():
        line = raw.split("Display:", 1)[-1].strip()
        match = MOUNT.fullmatch(line)
        if match:
            mount = match[1].strip('"').replace("\\", "/").rstrip("/")
            continue
        entry = ENTRY.fullmatch(line)
        if not entry:
            continue
        relative = entry[1].replace("\\", "/")
        if mount and not relative.startswith(("/", "../")) and not relative.casefold().startswith("fps/"):
            # A bare Content path belongs to the archive's mount point; do not
            # attribute Engine/Content to the game when the mount says Engine.
            key = content_key(mount + "/" + relative)
        else:
            key = content_key(relative)
        if key is not None:
            packages.add(key)
    return packages


def audit(entries: dict[str, tuple[str, str]], packages: set[str]) -> dict:
    return {
        "project_packages_checked": len(packages),
        "blocked": sorted(entries[key][0] for key in packages & entries.keys() if entries[key][1] == BLOCKED),
        "unlisted": sorted(f"Content/{key}" for key in packages - entries.keys()),
    }


def listed_iostore_packages(text: str) -> set[str]:
    """Collect named package paths from retoc list --path output (positive findings only)."""
    entries = set()
    seen = False
    for line in text.splitlines():
        fields = line.split(maxsplit=3)
        if len(fields) != 4 or re.fullmatch(r"[a-fA-F0-9]{24}", fields[1]) is None:
            continue
        seen = True
        key = content_key(fields[3])
        if key is not None:
            entries.add(key)
    if not seen:
        raise ValueError("no recognizable retoc directory rows")
    return entries


def unreal_iostore_packages(path: Path) -> set[str]:
    """Read the Filename column of a UE 5.8 UnrealPak -ListContainer CSV."""
    packages = set()
    with path.open(encoding="utf-8-sig", newline="") as stream:
        rows = csv.reader(stream, skipinitialspace=True, strict=True)
        header = next(rows, [])
        if any(header.count(name) != 1 for name in ("Filename", "ChunkId", "ChunkType")):
            raise ValueError(f"{path.name}: invalid IoStore CSV header")
        filename, chunk_id, chunk_type = map(header.index, ("Filename", "ChunkId", "ChunkType"))
        seen = False
        for row in rows:
            if (len(row) != len(header) or not re.fullmatch(r"[a-fA-F0-9]{24}", row[chunk_id])
                    or not row[chunk_type].strip()):
                raise ValueError(f"{path.name}: invalid IoStore record at line {rows.line_num}")
            seen = True
            key = content_key(row[filename].strip())
            if key is not None:
                packages.add(key)
        if not seen:
            raise ValueError(f"{path.name}: empty IoStore CSV")
    return packages


def archive_inventory(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        paths = {i.filename.replace("\\", "/") for i in archive.infolist()
                 if not i.is_dir() and not i.filename.endswith("\\")}
    return {
        "pak_files": sorted(p for p in paths if p.casefold().endswith(".pak")),
        "iostore_files": sorted(p for p in paths if p.casefold().endswith((".utoc", ".ucas"))),
        "missing_notices": sorted({"README_FIRST.txt", "licences/LICENSE", "licences/LICENSE-ARTWORK.md",
                                   "licences/THIRD_PARTY_NOTICES.md"} - paths),
    }


def archive_pak_coverage(archive: dict, associations: list[list[str]]) -> tuple[dict, list[Path]]:
    members = set(archive["pak_files"])
    mapped = set()
    listings = set()
    paths = []
    for member, listing in associations:
        member = member.replace("\\", "/")
        if member not in members:
            raise ValueError(f"{member}: not a .pak member of the ZIP")
        if member in mapped:
            raise ValueError(f"{member}: .pak member mapped more than once")
        path = Path(listing).resolve()
        if path in listings:
            raise ValueError("the same listing cannot cover two .pak members")
        mapped.add(member)
        listings.add(path)
        paths.append(path)
    return {
        "mapped_pak_files": sorted(mapped),
        "missing_pak_lists": sorted(members - mapped),
    }, paths


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, default=Path("ASSET_PROVENANCE_MANIFEST.json"))
    parser.add_argument("--archive", type=Path, help="Optional Windows ZIP for outer inventory and IoStore detection")
    parser.add_argument("--pak-list", type=Path, action="append", default=[],
                        help="Unbound UnrealPak -List output for diagnostics")
    parser.add_argument("--archive-pak-list", action="append", nargs=2, default=[],
                        metavar=("ZIP_MEMBER", "LISTING"),
                        help="Associate one .pak in --archive with its UnrealPak -List output")
    parser.add_argument("--iostore-list", type=Path, action="append", default=[],
                        help="Output of retoc list --path; detects matches but cannot clear an IoStore package")
    parser.add_argument("--iostore-csv", type=Path, action="append", default=[],
                        help="UE 5.8 UnrealPak -ListContainer CSV, once per .utoc (positive findings only)")
    args = parser.parse_args()
    if args.archive_pak_list and not args.archive:
        parser.error("--archive-pak-list requires --archive")
    has_iostore = bool(args.iostore_list or args.iostore_csv)
    if not args.archive and not args.pak_list and not has_iostore:
        parser.error("provide --archive, --pak-list, --iostore-list, or --iostore-csv")
    try:
        archive = archive_inventory(args.archive) if args.archive else None
        entries = manifest_entries(json.loads(args.manifest.read_text(encoding="utf-8-sig")))
        packages = set()
        coverage, mapped = archive_pak_coverage(archive, args.archive_pak_list) if archive is not None else (None, [])
        supplied_lists = [*args.pak_list, *mapped]
        for path in supplied_lists:
            raw = path.read_bytes()
            # Windows PowerShell 5.1 redirection uses UTF-16; PowerShell 7 usually writes UTF-8.
            text = raw.decode("utf-16" if raw.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig")
            if not any(ENTRY.fullmatch(line.split("Display:", 1)[-1].strip()) for line in text.splitlines()):
                raise ValueError(f"{path.name}: no recognizable UnrealPak entries")
            packages.update(listed_packages(text))
        for path in args.iostore_list:
            packages.update(listed_iostore_packages(path.read_text(encoding="utf-8-sig")))
        for path in args.iostore_csv:
            packages.update(unreal_iostore_packages(path))
        if (supplied_lists or has_iostore) and not packages and not (archive and archive["iostore_files"]):
            raise ValueError("no recognizable FRAYSHIFT project packages in the supplied lists")
    except (OSError, ValueError, csv.Error, zipfile.BadZipFile) as exc:
        print(f"INCONCLUSIVE: {exc}", file=sys.stderr)
        return 2
    report = audit(entries, packages)
    report["scope"] = "supplied listings only; IoStore paths are positive evidence, not clearance"
    if archive is not None:
        report["archive_inventory"] = archive
        report["pak_listing_coverage"] = coverage
    print(json.dumps(report, indent=2))
    if report["blocked"] or (archive and archive["missing_notices"]):
        return 1
    incomplete_zip = archive is not None and (
        not archive["pak_files"] or coverage["missing_pak_lists"] or archive["iostore_files"]
    )
    if not packages or report["unlisted"] or has_iostore or incomplete_zip:
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())

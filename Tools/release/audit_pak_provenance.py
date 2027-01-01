#!/usr/bin/env python3
"""Read-only comparison of UnrealPak listings of a package with the FRAYSHIFT asset manifest."""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import struct
import subprocess
import sys
import tempfile
import zipfile

ASSET_EXTENSIONS = {".uasset", ".umap"}
COOKED_EXTENSIONS = ASSET_EXTENSIONS | {".uexp", ".ubulk", ".uptnl"}
CLEAR = {"RIXE_LICENCE", "EPIC_EULA_TERMS_ONLY"}
BLOCKED = "BLOCKED_PENDING_VERIFICATION"
MOUNT = re.compile(r'^(?:Mount point\s*[:=]?|Listing .+ with mount point)\s*(.+)$', re.IGNORECASE)
ENTRY = re.compile(r'^"([^"]+)"(?:\s.*)?$')
TOTAL = re.compile(r"^(\d+) files \(\d+ bytes\)")
CHUNK_ID = re.compile(r"[a-fA-F0-9]{24}")
# Files that the cook and the packaging write for the project itself; they hold no third-party asset.
GENERATED = re.compile(r"fps/(?:assetregistry\.bin|fps\.uproject|plugins/fps\.upluginmanifest"
                       r"|config/(?:[^/]+/)*[^/]+\.ini"
                       r"|content/shader(?:archive|typeinfo)-[^/]+\.(?:ushaderbytecode|stinfo)"
                       # The game GatherText/Compile outputs and target metadata.
                       r"|content/localization/frayshift/(?:frayshift\.locmeta|(?:en|fr|zh-hans|ja)/frayshift\.locres))")
# Start of a UE 5.8 .utoc file (FIoStoreTocHeader in Engine/Source/Runtime/Core/Internal/IO/IoStore.h).
TOC_MAGIC = b"-==--==--==--==-"
TOC_HEADER_SIZE = 144
TOC_VERSION = 8
# The last byte of a chunk ID is its type (EIoChunkType). Only these have no file name:
# script objects, container header and shader code.
NAMELESS_CHUNK_TYPES = {5, 6, 9}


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


def portrait_paths(data: dict) -> set[str]:
    """Only explicit studio renders of cleared original meshes may ship as Slate PNGs."""
    if "arsenal_portraits" not in data:  # Older manifests predate the studio.
        return set()
    group = data["arsenal_portraits"]
    if (not isinstance(group, dict) or group.get("license") != "CC_BY_NC_4_0"
            or not isinstance(group.get("files"), list) or not group["files"]):
        raise ValueError("invalid arsenal portrait manifest")
    meshes = {a["path"] for a in data["assets"] if a["path"].endswith(".uasset")
              and a["redistribution"] == "RIXE_LICENCE" and a.get("license") == group["license"]
              and a.get("source_classification") == "RIXE_ORIGINAL_OWNER_APPROVED"}
    expected = set()
    for item in group["files"]:
        path = item.get("path") if isinstance(item, dict) else None
        if (not isinstance(path, str) or not re.fullmatch(r"Content/Slate/Arsenal/[A-Za-z0-9_-]+\.png", path)
                or not isinstance(item.get("mesh"), str) or item["mesh"] not in meshes):
            raise ValueError(f"unverified arsenal portrait: {path}")
        key = "fps/" + path.casefold()
        if key in expected:
            raise ValueError(f"colliding arsenal portrait: {path}")
        expected.add(key)
    return expected


def path_origin(path: str, portraits: set[str] | None = None) -> str:
    """Say where a packaged path comes from: "project", "generated", "engine" or "unknown"."""
    if content_key(path) is not None:
        return "project"
    parts = path.replace("\\", "/").casefold().split("/")
    while parts and parts[0] == "..":
        del parts[0]
    if len(parts) < 2 or any(part in {"", ".", ".."} for part in parts):
        return "unknown"
    if portraits and "/".join(parts) in portraits:
        return "project"
    if GENERATED.fullmatch("/".join(parts)):
        return "generated"
    # Plugins installed from Fab or the marketplace live inside the engine folder.
    if parts[0] == "engine" and parts[1:3] != ["plugins", "marketplace"]:
        return "engine"
    return "unknown"


def listed_paths(text: str) -> list[str]:
    mount = ""
    paths = []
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
            relative = mount + "/" + relative
        paths.append(relative)
    return paths


def listed_total(text: str) -> int | None:
    """Return the number of files that UnrealPak states at the end of a complete listing."""
    totals = [TOTAL.match(line.split("Display:", 1)[-1].strip()) for line in text.splitlines()]
    return next((int(match[1]) for match in reversed(totals) if match), None)


def package_keys(paths: list[str]) -> set[str]:
    return {key for key in map(content_key, paths) if key is not None}


def listed_packages(text: str) -> set[str]:
    return package_keys(listed_paths(text))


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
        if len(fields) != 4 or CHUNK_ID.fullmatch(fields[1]) is None:
            continue
        seen = True
        key = content_key(fields[3])
        if key is not None:
            entries.add(key)
    if not seen:
        raise ValueError("no recognizable retoc directory rows")
    return entries


def unreal_iostore_rows(path: Path) -> list[tuple[str, str]]:
    """Read the ChunkId and Filename columns of a UE 5.8 UnrealPak -ListContainer CSV."""
    chunks = []
    with path.open(encoding="utf-8-sig", newline="") as stream:
        rows = csv.reader(stream, skipinitialspace=True, strict=True)
        header = next(rows, [])
        if any(header.count(name) != 1 for name in ("Filename", "ChunkId", "ChunkType")):
            raise ValueError(f"{path.name}: invalid IoStore CSV header")
        filename, chunk_id, chunk_type = map(header.index, ("Filename", "ChunkId", "ChunkType"))
        for row in rows:
            if (len(row) != len(header) or not CHUNK_ID.fullmatch(row[chunk_id])
                    or not row[chunk_type].strip()):
                raise ValueError(f"{path.name}: invalid IoStore record at line {rows.line_num}")
            chunks.append((row[chunk_id].lower(), row[filename].strip()))
        if not chunks:
            raise ValueError(f"{path.name}: empty IoStore CSV")
    return chunks


def toc_chunk_ids(data: bytes, name: str) -> list[str]:
    """Read the ID of every chunk from the table of contents (.utoc) of an IoStore container."""
    if len(data) < TOC_HEADER_SIZE or not data.startswith(TOC_MAGIC):
        raise ValueError(f"{name}: not an IoStore table of contents")
    header_size, count = struct.unpack_from("<II", data, 20)
    partitions, = struct.unpack_from("<I", data, 52)
    if data[16] != TOC_VERSION or header_size != TOC_HEADER_SIZE or partitions != 1:
        raise ValueError(f"{name}: unsupported IoStore version or layout")
    if not count or header_size + 12 * count > len(data):
        raise ValueError(f"{name}: empty or truncated IoStore table of contents")
    return [data[at:at + 12].hex() for at in range(header_size, header_size + 12 * count, 12)]


def container_paths(chunks: list[tuple[str, str]], expected: list[str], name: str) -> list[str]:
    """Return the named paths of a listing that describes exactly the chunks of the container."""
    if sorted(chunk for chunk, _ in chunks) != sorted(expected):
        raise ValueError(f"{name}: the listing does not describe the chunks of this container")
    named = []
    for chunk, filename in chunks:
        if filename and not filename.startswith("<"):
            named.append(filename)
        elif int(chunk[-2:], 16) not in NAMELESS_CHUNK_TYPES:
            raise ValueError(f"{name}: chunk {chunk} has no file name")
    return named


def private_preview_media(path: str) -> bool:
    return path.replace("\\", "/").rsplit("/", 1)[-1].casefold() == "drift.wav"


def archive_inventory(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        paths = {i.filename.replace("\\", "/") for i in archive.infolist()
                 if not i.is_dir() and not i.filename.endswith("\\")}
    return {
        "pak_files": sorted(p for p in paths if p.casefold().endswith(".pak")),
        "iostore_files": sorted(p for p in paths if p.casefold().endswith((".utoc", ".ucas"))),
        "private_preview_media_count": sum(private_preview_media(p) for p in paths),
        "missing_notices": sorted({"README_FIRST.txt", "licences/LICENSE", "licences/LICENSE-ARTWORK.md",
                                   "licences/THIRD_PARTY_NOTICES.md"} - paths),
    }


def bind_listings(members: set[str], associations: list[list[str]], kind: str) -> list[tuple[str, Path]]:
    mapped = set()
    listings = set()
    bound = []
    for member, listing in associations:
        member = member.replace("\\", "/")
        if member not in members:
            raise ValueError(f"{member}: not a {kind} member of the ZIP")
        if member in mapped:
            raise ValueError(f"{member}: {kind} member mapped more than once")
        path = Path(listing).resolve()
        if path in listings:
            raise ValueError(f"the same listing cannot cover two {kind} members")
        mapped.add(member)
        listings.add(path)
        bound.append((member, path))
    return bound


def coverage_report(archive: dict, paks: list[tuple[str, Path]], containers: list[tuple[str, Path]]) -> dict:
    """List what the ZIP holds and no bound listing describes."""
    tables = {p for p in archive["iostore_files"] if p.casefold().endswith(".utoc")}
    # Each table of contents describes one data file of the same name; anything else is unexplained.
    stems = [p.casefold().rsplit(".", 1)[0] for p in archive["iostore_files"]]
    return {
        "mapped_pak_files": sorted(member for member, _ in paks),
        "missing_pak_lists": sorted(set(archive["pak_files"]) - {member for member, _ in paks}),
        "mapped_containers": sorted(member for member, _ in containers),
        "missing_container_lists": sorted(tables - {member for member, _ in containers}),
        "unpaired_container_files": sorted(p for p, stem in zip(archive["iostore_files"], stems)
                                           if stems.count(stem) != 2),
    }


def read_member(path: Path, member: str) -> bytes:
    with zipfile.ZipFile(path) as archive:
        found = [i for i in archive.infolist() if i.filename.replace("\\", "/") == member]
        if len(found) != 1:
            raise ValueError(f"{member}: more than one ZIP member has this name")
        return archive.read(found[0])


# Shipping f10f6a4. Decompressed bytes matched the local FSR 4.1.2 and XeSS
# 3.2.2 distributions. A new plugin version or notice requires a fresh review.
GPU_METADATA = {
    "fps/Plugins/FSR/FSR.uplugin": "fbb4967f41da3e20f9bf62ea50aa36b298d99a6a05c490a9c4ad28d843be4cde",
    "fps/Plugins/XeSS/XeSS.uplugin": "86848d9a8875367e29e4a36df880570c11ee64cdabec7c415c1a057bcd6ac90b",
    "fps/Plugins/XeSS/Content/Localization/XeSS/XeSS.locmeta":
        "2a561ce8791477bf1d7d9948aa81e1673132ed77c3824efbee433c5e258c96ce",
    "fps/Plugins/XeSS/Content/Localization/XeSS/en/XeSS.locres":
        "8b28e5095f7789fe9c3beccbbf9182ce7948fe153961178834802bd41dc5529e",
    "fps/Plugins/XeSS/Content/Localization/XeSS/zh-Hans/XeSS.locres":
        "28a7baa2a68dc3de9a0d7d849cd0a6589f9b5caf24e611e8a43b7a1c719f1794",
}
GPU_NOTICES = {
    "FSR": ("amd-fsr-ue-4-1-2.txt", "6b4bb8840d7b81f7ac28989038fde417b5c731ddd4f9fb969c77c6dd1e8da6e2"),
    "XeSS": ("intel-xess-ue-3-2-2.txt", "acc0fe8837dccf85ebd6b8a4b54ec038900f4906d7ec060d38b5eb5e2816789b"),
}


def verify_gpu_metadata(archive: Path, member: str, listed: list[str], unrealpak: Path) -> set[str]:
    """Check only reviewed metadata from this particular ZIP member. DLLs have a separate licence check."""
    names = GPU_METADATA.keys() & set(listed)
    if not names:
        return set()
    for plugin in {name.split("/")[2] for name in names}:
        notice, digest = GPU_NOTICES[plugin]
        if hashlib.sha256(read_member(archive, "licences/third-party/" + notice)).hexdigest() != digest:
            raise ValueError(f"{plugin}: unverified third-party notice")
    with tempfile.TemporaryDirectory() as tmp:
        pak = Path(tmp) / "source.pak"
        pak.write_bytes(read_member(archive, member))
        target = Path(tmp) / "extracted"
        for name in sorted(names):
            if listed.count(name) != 1:
                raise ValueError(f"{member}: duplicate {name}")
            result = subprocess.run([str(unrealpak), str(pak), "-Extract", str(target), "-Filter=" + name],
                                    stdout=subprocess.DEVNULL)
            if result.returncode or hashlib.sha256((target / name).read_bytes()).hexdigest() != GPU_METADATA[name]:
                raise ValueError(f"{member}: unverified GPU metadata {name}")
    return names


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, default=Path("ASSET_PROVENANCE_MANIFEST.json"))
    parser.add_argument("--archive", type=Path, help="Optional Windows ZIP for outer inventory and IoStore detection")
    parser.add_argument("--unrealpak", type=Path, help="Local UE executable to verify reviewed GPU metadata in bound paks")
    parser.add_argument("--pak-list", type=Path, action="append", default=[],
                        help="Unbound UnrealPak -List output for diagnostics")
    parser.add_argument("--archive-pak-list", action="append", nargs=2, default=[],
                        metavar=("ZIP_MEMBER", "LISTING"),
                        help="Associate one .pak in --archive with its UnrealPak -List output")
    parser.add_argument("--archive-iostore-csv", action="append", nargs=2, default=[],
                        metavar=("ZIP_MEMBER", "CSV"),
                        help="Associate one .utoc in --archive with its UnrealPak -ListContainer CSV; "
                             "the chunk IDs of both must be the same")
    parser.add_argument("--iostore-list", type=Path, action="append", default=[],
                        help="Output of retoc list --path; detects matches but cannot clear an IoStore package")
    parser.add_argument("--iostore-csv", type=Path, action="append", default=[],
                        help="UE 5.8 UnrealPak -ListContainer CSV, not tied to a container (positive findings only)")
    args = parser.parse_args()
    if (args.archive_pak_list or args.archive_iostore_csv) and not args.archive:
        parser.error("--archive-pak-list and --archive-iostore-csv require --archive")
    unbound_iostore = bool(args.iostore_list or args.iostore_csv)
    if not args.archive and not args.pak_list and not unbound_iostore:
        parser.error("provide --archive, --pak-list, --iostore-list, or --iostore-csv")
    try:
        archive = archive_inventory(args.archive) if args.archive else None
        manifest = json.loads(args.manifest.read_text(encoding="utf-8-sig"))
        entries = manifest_entries(manifest)
        portraits = portrait_paths(manifest)
        missing = portraits.copy() if archive is not None else set()
        paks, containers, coverage = [], [], None
        if archive is not None:
            paks = bind_listings(set(archive["pak_files"]), args.archive_pak_list, ".pak")
            containers = bind_listings({p for p in archive["iostore_files"] if p.casefold().endswith(".utoc")},
                                       args.archive_iostore_csv, ".utoc")
            coverage = coverage_report(archive, paks, containers)
        paths = []
        verified_gpu = set()
        supplied_lists = [*args.pak_list, *(listing for _, listing in paks)]
        for index, path in enumerate(supplied_lists):
            raw = path.read_bytes()
            # Windows PowerShell 5.1 redirection uses UTF-16; PowerShell 7 usually writes UTF-8.
            text = raw.decode("utf-16" if raw.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig")
            listed = listed_paths(text)
            if not listed:
                raise ValueError(f"{path.name}: no recognizable UnrealPak entries")
            if index >= len(args.pak_list) and listed_total(text) != len(listed):
                raise ValueError(f"{path.name}: incomplete UnrealPak listing")
            if index >= len(args.pak_list):
                if args.unrealpak:
                    member, _ = paks[index - len(args.pak_list)]
                    verified_names = verify_gpu_metadata(args.archive, member, listed, args.unrealpak)
                    verified_gpu.update(len(paths) + i for i, name in enumerate(listed) if name in verified_names)
                for name in listed:
                    while name.startswith("../"):
                        name = name[3:]
                    missing.discard(name.casefold())
            paths += listed
        for member, path in containers:
            expected = toc_chunk_ids(read_member(args.archive, member), member)
            paths += container_paths(unreal_iostore_rows(path), expected, member)
        packages = package_keys(paths)
        for path in args.iostore_list:
            packages.update(listed_iostore_packages(path.read_text(encoding="utf-8-sig")))
        for path in args.iostore_csv:
            packages.update(package_keys([filename for _, filename in unreal_iostore_rows(path)]))
        if (supplied_lists or unbound_iostore) and not packages and not (archive and archive["iostore_files"]):
            raise ValueError("no recognizable FRAYSHIFT project packages in the supplied lists")
    except (OSError, ValueError, csv.Error, zipfile.BadZipFile) as exc:
        print(f"INCONCLUSIVE: {exc}", file=sys.stderr)
        return 2
    report = audit(entries, packages)
    origins = ["gpu_metadata" if i in verified_gpu else path_origin(path, portraits) for i, path in enumerate(paths)]
    if archive is not None and portraits:
        report["missing_portraits"] = sorted(missing)
    report["listed_paths"] = {origin: origins.count(origin) for origin in ("project", "generated", "engine", "unknown")}
    if verified_gpu:
        report["listed_paths"]["gpu_metadata"] = len(verified_gpu)
    report["unknown_origin"] = sorted({path for path, origin in zip(paths, origins) if origin == "unknown"})
    report["private_preview_media_count"] = sum(private_preview_media(p) for p in paths)
    if archive is not None:
        report["private_preview_media_count"] += archive["private_preview_media_count"]
    report["scope"] = ("paths in the supplied listings; unbound IoStore listings are positive evidence only; "
                       "not an approval to distribute")
    if archive is not None:
        report["archive_inventory"] = archive
        report["listing_coverage"] = coverage
    print(json.dumps(report, indent=2))
    if report["blocked"] or report["private_preview_media_count"] or (archive and archive["missing_notices"]):
        return 1
    incomplete_zip = archive is not None and (
        not archive["pak_files"] or coverage["missing_pak_lists"]
        or coverage["missing_container_lists"] or coverage["unpaired_container_files"]
    )
    if missing or not packages or report["unlisted"] or report["unknown_origin"] or unbound_iostore or incomplete_zip:
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())

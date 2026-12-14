"""Read-only preflight for a local FRAYSHIFT Windows release ZIP.

Run: python Tools/release/check_windows_zip.py ARCHIVE.zip --sha256 EXPECTED_HEX
This checks archive paths, not secrets inside files, licenses, or game startup.
"""
import argparse
from collections import Counter
import hashlib
from pathlib import Path, PureWindowsPath
import re
import sys
import zipfile


PRIVATE_DIRS = {".git", ".idea", ".vs", "intermediate", "saved",
                "deriveddatacache", "appdata", "crashreports"}
PRIVATE_SUFFIXES = {".log", ".sav", ".dmp", ".pem", ".key", ".pfx", ".p12"}
PRIVATE_NAMES = {"career.txt", "id_rsa", "id_ed25519", "credentials.json"}


def audit_entries(entries):
    problems = Counter()
    seen = set()
    files = set()
    for entry in entries:
        name = entry.orig_filename.replace("\\", "/").rstrip("/")
        parts = name.split("/")
        if any(not p or p in {".", ".."} or ":" in p or
               p != p.rstrip(" .") or PureWindowsPath(p).is_reserved() or
               any(ord(c) < 32 or c in '<>"|?*' for c in p) for p in parts):
            problems["invalid Windows path"] += 1
            continue
        key = tuple(p.casefold() for p in parts)
        leaf = key[-1]
        if (PRIVATE_DIRS.intersection(key) or leaf in PRIVATE_NAMES or
                leaf == ".env" or leaf.startswith(".env.") or
                any(leaf.endswith(ext) for ext in PRIVATE_SUFFIXES)):
            problems["private or development-only path"] += 1
        if key in seen:
            problems["duplicate Windows path"] += 1
        seen.add(key)
        if (entry.external_attr >> 16) & 0o170000 == 0o120000:
            problems["symbolic link"] += 1
        if entry.flag_bits & 1:
            problems["encrypted entry"] += 1
        if not entry.is_dir() and not entry.orig_filename.endswith("\\"):
            files.add(key)
    if any(path[:i] in files for path in seen for i in range(1, len(path))):
        problems["file also used as directory"] += 1
    if not any(path[-1] == "fps.exe" and len(path) <= 2 for path in files):
        problems["missing fps.exe at archive root or inside one wrapper"] += 1
    return problems


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--sha256", required=True, help="trusted 64-digit SHA-256")
    args = parser.parse_args(argv)
    if not re.fullmatch(r"[a-fA-F0-9]{64}", args.sha256):
        parser.error("--sha256 must be 64 hexadecimal digits")
    try:
        # Keep the same open handle for digest and archive inspection.
        with args.archive.open("rb") as source:
            if hashlib.file_digest(source, "sha256").hexdigest() != args.sha256.lower():
                print("FAIL: SHA-256 mismatch", file=sys.stderr)
                return 1
            source.seek(0)
            with zipfile.ZipFile(source) as archive:
                problems = audit_entries(archive.infolist())
    except (OSError, zipfile.BadZipFile, UnicodeError):
        print("FAIL: archive could not be read as a ZIP", file=sys.stderr)
        return 1
    if problems:
        # Deliberately omit member names: they may contain personal data.
        for reason, count in sorted(problems.items()):
            print(f"FAIL: {reason} ({count})", file=sys.stderr)
        return 1
    print("PASS: SHA-256 and ZIP paths; payload contents and startup not checked.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

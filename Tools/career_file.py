"""The one reader of Career.txt (format v1, RixeCareerSave.cpp) shared by the test tools. Read only, standard library only.

A missing file is an empty career; a damaged one is never: it raises ValueError, so that it cannot pass for a player who
has nothing. It is at least as strict as the game: what the game would refuse, set aside or repair from Career.bak is refused.
"""
from __future__ import annotations

import hashlib
import re
from pathlib import Path

MAX_BYTES, MAX_COUNTERS = 64 * 1024, 256  # RixeCareerSave.cpp
NAME, VALUE = re.compile(r"[A-Za-z0-9_.-]{1,48}"), re.compile(r"[0-9]{1,18}")


def checked_career(file: Path) -> dict[str, int]:
    """Strictly verify the game's v1 serialized save, not just parsed counters."""
    if file.stat().st_size > MAX_BYTES:
        raise ValueError("career exceeds game file size limit")
    raw = file.read_bytes().decode("utf-8-sig", errors="strict")
    body, sep, digest = raw.rpartition("\nSHA256 ")
    body += "\n"
    digest = digest.strip()
    if not sep or not re.fullmatch(r"[0-9A-Fa-f]{64}", digest) or hashlib.sha256(body.encode("utf-8")).hexdigest() != digest.lower():
        raise ValueError("career checksum mismatch")
    lines = body.split("\n")[:-1]  # not splitlines(): it also cuts at characters that do not end a line of the game
    if lines[0] != "RIXE-CAREER 1" or len(lines) > MAX_COUNTERS + 1:
        raise ValueError("unsupported career header or counter limit")
    counters = {}
    for line in lines[1:]:
        parts = line.split("\t")
        if len(parts) != 3 or parts[0] != "c" or not NAME.fullmatch(parts[1]) or not VALUE.fullmatch(parts[2]) or parts[1] in counters:
            raise ValueError("invalid or duplicate career counter")
        counters[parts[1]] = int(parts[2])
    return counters


def saved_career(file: Path) -> dict[str, int]:
    """Counters of a career, {} only when there is no such file. ValueError when it is damaged, OSError when unreadable."""
    try:
        return checked_career(file)
    except FileNotFoundError:
        return {}
    except ValueError as error:
        raise ValueError(f"{file}: {error}") from error


def career_so_far(file: Path) -> dict[str, int]:
    """For a wait while the game runs: a file that cannot be read yet counts for nothing yet. Never use it for a verdict."""
    try:
        return saved_career(file)
    except (OSError, ValueError):
        return {}


def career_erased(file: Path) -> bool:
    """No career left: no file in a folder that exists, or a valid one without counters. A damaged file proves nothing."""
    try:
        return file.parent.is_dir() and not saved_career(file)
    except (OSError, ValueError) as error:
        print(f"career not erased: {error}".encode("ascii", "backslashreplace").decode(), flush=True)
        return False

"""Build with build_remapped, then prove every output: location, PE header, path scan, SHA-256.

Same options as build_remapped.py, plus the mandatory --target x86_64-pc-windows-msvc.
Default: print the plan, touch nothing, prove nothing. With --execute: one refused output
means no proof at all. Messages and summary never contain a real path.
"""
import hashlib
import os
import re
import stat
import string
import sys

import build_remapped as br

MAX_SIZE = 256 * 1024 * 1024  # far above any expected tool; the whole file is read in memory
ENCODINGS = ("utf-8", "utf-16-le")
SEPARATOR = ("/", "\\")


def units(text):
    """One tuple of accepted spellings per character: letter case and slash direction."""
    return [SEPARATOR if c in SEPARATOR else tuple({c, c.lower(), c.upper()}) for c in text]


GENERIC = [tuple(string.ascii_letters), (":",), SEPARATOR, *units("users"), SEPARATOR]


def pattern(parts, encoding):
    """Byte pattern: re.IGNORECASE would miss accented letters and UTF-16."""
    result = []
    for part in parts:
        encoded = sorted({c.encode(encoding, "surrogatepass") for c in part})
        tails = {e[1:] for e in encoded}
        if len(tails) == 1:
            piece = b"[" + b"".join(re.escape(e[:1]) for e in encoded) + b"]" + re.escape(tails.pop())
        else:
            piece = b"(?:" + b"|".join(re.escape(e) for e in encoded) + b")"
        # Escaped text doubles its backslashes.
        result.append(b"(?:" + piece + b")+" if part is SEPARATOR else piece)
    return re.compile(b"".join(result))


def leaks(data, paths):
    """Labels of the paths found. Searching raw bytes covers both UTF-16 alignments."""
    rules = {"generic windows-users": GENERIC, **{role: units(str(p)) for role, p in paths.items()}}
    return [label for label, parts in rules.items()
            if any(pattern(parts, encoding).search(data) for encoding in ENCODINGS)]


def is_pe(data):
    """Minimal structure of an x86-64 PE32+ executable, not a DLL, with no truncated section."""
    def number(offset, size):
        return int.from_bytes(data[offset:offset + size], "little")

    header = number(0x3C, 4)
    if len(data) < 64 or data[:2] != b"MZ" or header < 64 or data[header:header + 4] != b"PE\0\0":
        return False
    count, optional, flags = number(header + 6, 2), number(header + 20, 2), number(header + 22, 2)
    table = header + 24 + optional
    if (number(header + 4, 2) != 0x8664 or flags & 0x2002 != 0x0002 or optional < 112
            or number(header + 24, 2) != 0x20B or not count or table + 40 * count > len(data)):
        return False
    entries = range(table, table + 40 * count, 40)
    return all(number(e + 16, 4) == 0 or number(e + 20, 4) + number(e + 16, 4) <= len(data)
               for e in entries)


def read_output(plan, tool):
    """Bytes of the expected file, reached without any link or junction below target-dir."""
    path, root = plan.outputs[tool], plan.paths["target-dir"]
    steps = [p for p in reversed(path.parents) if p.is_relative_to(root)] + [path]
    try:
        for step in steps:
            info = os.lstat(step)
            reparse = getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT
            if reparse or stat.S_ISLNK(info.st_mode):
                raise RuntimeError(f"{tool}: output reached through a link or junction")
        if not stat.S_ISREG(info.st_mode):
            raise RuntimeError(f"{tool}: output is not a regular file")
        # Covers the parents of target-dir too, and the exact spelling of the file name.
        if os.path.realpath(path) != str(path):
            raise RuntimeError(f"{tool}: output is a link or has an unexpected name")
        with open(path, "rb") as stream:
            data = stream.read(MAX_SIZE + 1)
    except FileNotFoundError:
        raise RuntimeError(f"{tool}: expected output is missing") from None
    except OSError:
        raise RuntimeError(f"{tool}: expected output could not be read") from None
    if not data:
        raise RuntimeError(f"{tool}: output is empty")
    if len(data) > MAX_SIZE:
        raise RuntimeError(f"{tool}: output is larger than the accepted limit")
    return data


def prove_output(plan, tool):
    """Size, hash and scan all come from the same bytes, read once."""
    data = read_output(plan, tool)
    if not is_pe(data):
        raise RuntimeError(f"{tool}: output is not a complete x86-64 PE executable")
    found = leaks(data, plan.paths)
    if found:
        raise RuntimeError(f"{tool}: output contains a private path: " + ", ".join(found))
    return {"tool": tool, "file": br.BINARIES[tool], "target": br.TRIPLE, "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest(), "path_scan": "passed"}


def build_and_prove(plan):
    """All or nothing. A fresh directory per tool: an older output can never be proved."""
    for tool in plan.commands:
        if os.path.lexists(plan.paths["target-dir"] / tool):
            raise ValueError(f"target-dir: {tool} already exists there, supply a new directory")
    br.execute(plan)
    return [prove_output(plan, tool) for tool in plan.commands]


def main(argv=None):
    return br.main(argv, prove=build_and_prove)


if __name__ == "__main__":
    sys.exit(main())

"""Read-only check of what a FRAYSHIFT Windows ZIP contains. Extracts nothing, starts nothing.

Run: python verify_release_contents.py ARCHIVE.zip --sha256 HEX --repo CHECKOUT [--kind game|tools|launcher]
                                       [--rust-notices DIR] [--runtime-installer FILE]

It completes Tools/release/check_windows_zip.py (paths and layout), which it runs first.
A game ZIP with a Rust program is refused. A launcher ZIP without the separate Visual C++ installer is refused.
An invalid Windows path or an encrypted entry is refused before any member is read.
Never prints the private value found, nor a member name: only the kind of problem and "entry #N",
the position (from 1, folders included) in the ZIP's own list, as in ZipFile.infolist()[N - 1].
NOT checked: the inside of .pak/.ucas/.utoc files, legal clearance, signatures, game startup.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys
import zipfile
import zlib

CHUNK, OVERLAP = 1 << 20, 512
CONTAINERS = (".pak", ".ucas", ".utoc")
BINARIES = (".exe", ".dll", ".msi", ".sys")
# Same rule as check_windows_zip.py, which may come from an older checkout (--repo).
RUST_TOOL_NAME = re.compile(r"(?:frayshift-launcher|rixe-(?:integrity|bugreport|netcheck)).*\.exe", re.I)
LAUNCHER_NAME = re.compile(r"frayshift-launcher.*\.exe", re.I)
RUNTIME_INSTALLER = "vc_redist.x64.exe"
# Our own program names: the only ones that may be repeated in a message, in this spelling.
KNOWN_PROGRAMS = {"frayshift-launcher.exe", "rixe-integrity.exe", "rixe-bugreport.exe", "rixe-netcheck.exe"}
# Reasons given by audit_entries() for which no member is read at all.
STOP_REASONS = ("invalid Windows path", "encrypted entry", "private-preview-only media",
                "private local-player artifact")
# Known exact private-preview audio digest from ASSET_PROVENANCE_MANIFEST.json.
# Independent of the archive name or older checkout path gate; no audio read
# from the project, no extraction; reuse the existing streaming SHA-256.
PRIVATE_PREVIEW_MEDIA_SHA256 = {"c0ebdd96f527b41258dac3f0fbc65cec82595a6cb0abbc3c336e802f25150943"}
STD_NOTICE = "Rust-stdlib-COPYRIGHT-library.html"
REPO_LICENCES = ("LICENSE", "LICENSE-ARTWORK.md", "THIRD_PARTY_NOTICES.md")
# Accounts that exist on every PC or on public build machines: not personal data.
NEUTRAL_USERS = {b"public", b"default", b"runneradmin", b"username", b"user", b"you", b"yourname"}
USER_PATH = re.compile(rb"[A-Za-z]:[\\/]{1,4}[Uu][Ss][Ee][Rr][Ss][\\/]{1,4}"
                       rb"([^\\/:*?\"<>|\x00-\x1f]{1,64})(?=[\\/\x00\"'\r\n\t;,<>])")
SECRETS = {
    "private key": re.compile(rb"-----BEGIN (?:[A-Z]+ )*PRIVATE KEY(?: BLOCK)?-----(?:\s|\\[rn])*[A-Za-z0-9+/]"),
    "GitHub token": re.compile(rb"\b(?:gh[pousr]_[A-Za-z0-9]{36}|github_pat_[A-Za-z0-9_]{60})"),
    "AWS key": re.compile(rb"\bAKIA[0-9A-Z]{16}\b"),
}
# Cheap test before the slower patterns; UTF-16 copies tell when that text must be decoded.
NEEDLES = (b"PRIVATE KEY", b"ghp_", b"gho_", b"ghu_", b"ghs_", b"ghr_",
           b"github_pat_", b"AKIA")
WIDE_NEEDLES = tuple(n.decode().encode("utf-16-le")[:-1] for n in NEEDLES)
# Windows ignores case in paths (C:/uSeRs): this one is searched in a lower-case copy.
USERS, WIDE_USERS = b"users", "users".encode("utf-16-le")[:-1]
EMAIL = re.compile(rb"[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}")
RUST_MARK = re.compile(rb"/rustc/[0-9a-f]{40}[\\/]|library[\\/]std[\\/]src[\\/]")
VCRUNTIME = re.compile(rb"VCRUNTIME140(?:_1)?\.dll", re.I)


def scan(stream):
    """Return (kinds of problem, is Rust, needs VC++ runtime, sha256) of one member."""
    found, rust, runtime, digest, tail = set(), False, False, hashlib.sha256(), b""
    last = False
    while not last:
        chunk = stream.read(CHUNK)
        last = not chunk
        digest.update(chunk)
        data = tail + (chunk or b"\0\0")  # a path may be the last word of the file
        lower = data.lower()
        # Windows programs keep part of their text in UTF-16: read both byte alignments too.
        views = [data] if USERS in lower or any(n in data for n in NEEDLES) else []
        if WIDE_USERS in lower or any(n in data for n in WIDE_NEEDLES):
            views += [data[i:].decode("utf-16-le", "replace").encode("utf-8") for i in (0, 1)]
        for view in views:
            if any(m[1].strip().lower() not in NEUTRAL_USERS for m in USER_PATH.finditer(view)):
                found.add("Windows user path")
            found.update(kind for kind, pattern in SECRETS.items() if pattern.search(view))
        rust = rust or bool(RUST_MARK.search(data))
        runtime = runtime or bool(VCRUNTIME.search(data))
        tail = data[-OVERLAP:]
    return found, rust, runtime, digest.hexdigest()


def check(archive, kind, repo, rust_notices=None, runtime_installer=None, runtime_mode="bundled"):
    if runtime_mode not in ("bundled", "separate") or runtime_mode == "separate" and kind != "game":
        raise ValueError("separate runtime mode is restricted to Shipping game ZIPs")
    problems, warnings, facts = [], [], {"members": 0, "bytes scanned": 0, "containers not scanned": 0}
    files, labels = {}, {}
    for number, info in enumerate(archive.infolist(), 1):
        if not info.is_dir():
            name = info.filename.replace("\\", "/")
            # Member names may hold personal data or control characters: messages use the label.
            files[name], labels[name] = info, f"entry #{number}"
    leaves = {}
    for name in files:
        leaves.setdefault(name.rsplit("/", 1)[-1].casefold(), []).append(name)
    digests, rust, needs_runtime = {}, [], []
    for name, info in files.items():
        facts["members"] += 1
        low = name.casefold()
        leaf = low.rsplit("/", 1)[-1]
        if low.endswith(".pdb") or (leaf.startswith("manifest_") and low.endswith(".txt")):
            problems.append(f"build-only file: {labels[name]}")
        if low.endswith(CONTAINERS):
            facts["containers not scanned"] += 1
            continue
        with archive.open(info) as stream:
            found, is_rust, runtime, digests[name] = scan(stream)
        facts["bytes scanned"] += info.file_size
        if leaf == "drift.wav" or digests[name] in PRIVATE_PREVIEW_MEDIA_SHA256:
            problems.append(f"private-preview-only media: {labels[name]}")
        problems += [f"{what}: {labels[name]}" for what in sorted(found)]
        if low.endswith(".exe") and (is_rust or RUST_TOOL_NAME.fullmatch(leaf)):
            rust.append(name)
        if low.endswith(BINARIES) and runtime:
            needs_runtime.append(name)
        # Licence texts name their authors on purpose.
        if not low.endswith(BINARIES) and not re.search(r"(^|/)(licences|licenses|notices)(/|$)", low) \
                and info.file_size < CHUNK and EMAIL.search(archive.read(info)):
            warnings.append(f"e-mail address to read by hand: {labels[name]}")

    for wanted in REPO_LICENCES if kind == "game" else ("LICENSE", "THIRD_PARTY_NOTICES.md"):
        reference = (repo / wanted).read_bytes().replace(b"\r\n", b"\n")
        places = [n for n in leaves.get(wanted.casefold(), []) if n in digests]
        if kind == "game":
            places = [n for n in places if n.casefold().endswith("licences/" + wanted.casefold())]
        if not places:
            problems.append(f"missing licence file: {wanted}")
        # Git may write either line ending on Windows: compare the text.
        elif not any(archive.read(files[n]).replace(b"\r\n", b"\n") == reference for n in places):
            problems.append(f"licence file differs from the checkout: {wanted}")
    if kind == "game" and not any(files[n].file_size for n in leaves.get("readme_first.txt", [])):
        problems.append("missing or empty README_FIRST.txt")

    if kind == "game":
        problems += [f"Rust program in the game ZIP: {labels[name]}" for name in rust]
        facts["Rust programs"], rust = len(rust), []  # refused: its notices no longer matter
    else:
        facts["Rust programs"] = len(rust)
    needed = [(name, f"NOTICES-{name.rsplit('/', 1)[-1][:-4]}.txt") for name in rust]
    for name, wanted in [(rust[0], STD_NOTICE), *needed] if rust else []:
        present = leaves.get(wanted.casefold(), [])
        # The notice of a program repeats the name of that program.
        leaf = name.rsplit("/", 1)[-1].casefold()
        shown = (STD_NOTICE if wanted == STD_NOTICE else
                 f"NOTICES-{leaf[:-4]}.txt" if leaf in KNOWN_PROGRAMS else
                 f"NOTICES-<name of {labels[name]}>.txt")
        if not any(files[n].file_size for n in present):
            problems.append(f"Rust program without {shown}: {labels[name]}")
        elif rust_notices:
            source = rust_notices / wanted
            if not source.is_file():
                problems.append(f"no reference for {shown}: {labels[name]}")
            elif not any(digests[n] == hashlib.sha256(source.read_bytes()).hexdigest() for n in present):
                problems.append(f"notice differs from the reference: {shown}")

    launchers = [name for leaf, names in leaves.items() if LAUNCHER_NAME.fullmatch(leaf) for name in names]
    if kind == "launcher" and not any(files[n].file_size for n in launchers):
        problems.append("missing or empty launcher program (frayshift-launcher*.exe)")
    installers = leaves.get(RUNTIME_INSTALLER, [])
    # A ZIP that holds the launcher cannot avoid the rule by being checked as "tools".
    if kind == "launcher" or (kind == "tools" and launchers):
        programs = []
        for name in installers:
            with archive.open(files[name]) as stream:
                if stream.read(2) == b"MZ":
                    programs.append(name)
        if not programs:
            problems.append(f"launcher ZIP without the separate Visual C++ installer ({RUNTIME_INSTALLER})")
        elif not runtime_installer:
            warnings.append(f"{RUNTIME_INSTALLER} is present but was not compared with Microsoft's file "
                            "(--runtime-installer)")
    elif kind == "game" and runtime_mode == "separate":
        if installers:
            problems.append("runtime installer in separate game ZIP")
        if runtime_installer is None:
            problems.append("separate game needs a trusted local runtime reference (--runtime-installer)")
    elif needs_runtime and not installers:
        (problems if kind == "game" else warnings).append(
            f"Visual C++ runtime needed but its installer is not in the ZIP ({len(needs_runtime)} files)")
    if runtime_installer:
        with runtime_installer.open("rb") as source:
            wanted = hashlib.file_digest(source, "sha256").hexdigest()
        problems += [f"Visual C++ installer differs from the reference: {labels[n]}"
                     for n in installers if digests[n] != wanted]
        if runtime_mode == "separate":
            problems += [f"separate game includes a copy of the runtime reference: {labels[n]}"
                         for n, digest in digests.items() if digest == wanted]
    if runtime_mode == "separate":
        facts["runtime mode"] = runtime_mode
    return problems, warnings, facts


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--sha256", required=True)
    parser.add_argument("--repo", type=Path, required=True, help="checkout of the packaged commit (read only)")
    parser.add_argument("--kind", choices=("game", "tools", "launcher"), default="game")
    parser.add_argument("--rust-notices", type=Path, help="reference folder with the NOTICES-*.txt files")
    parser.add_argument("--runtime-installer", type=Path,
                        help="trusted local copy of Microsoft's vc_redist.x64.exe; read and compared, never started")
    parser.add_argument("--runtime-mode", choices=("bundled", "separate"), default="bundled",
                        help="Shipping game only: whether Microsoft runtime installer is in the game ZIP")
    args = parser.parse_args(argv)
    if args.runtime_mode == "separate" and args.kind != "game":
        parser.error("--runtime-mode separate requires --kind game")
    if not re.fullmatch(r"[a-fA-F0-9]{64}", args.sha256):
        parser.error("--sha256 must be 64 hexadecimal digits")
    sys.path.insert(0, str(args.repo / "Tools" / "release"))
    from check_windows_zip import audit_entries
    try:
        with args.archive.open("rb") as source:
            if hashlib.file_digest(source, "sha256").hexdigest() != args.sha256.lower():
                print("FAIL: SHA-256 mismatch", file=sys.stderr)
                return 1
            source.seek(0)
            with zipfile.ZipFile(source) as archive:
                entries = archive.infolist()
                paths = audit_entries(entries, require_shipping_layout=args.kind == "game",
                                      runtime_installer=args.runtime_mode)
                if args.kind != "game":
                    paths.pop("missing fps.exe at archive root or inside one wrapper", None)
                path_problems = [f"{reason} ({count})" for reason, count in sorted(paths.items())]
                if any(paths.get(reason) for reason in STOP_REASONS):
                    for line in path_problems:
                        print("FAIL:", line, file=sys.stderr)
                    # The same rules, one entry at a time, tell which entries to look at.
                    for number, entry in enumerate(entries, 1):
                        alone = audit_entries([entry])
                        for reason in STOP_REASONS:
                            if alone.get(reason):
                                print(f"FAIL: {reason}: entry #{number}", file=sys.stderr)
                    print("FAIL: contents not checked because of these entries", file=sys.stderr)
                    return 1
                problems, warnings, facts = check(archive, args.kind, args.repo, args.rust_notices,
                                                  args.runtime_installer, args.runtime_mode)
    # RuntimeError: zipfile puts the member name in the message, so a traceback would show it.
    except (OSError, zipfile.BadZipFile, UnicodeError, RuntimeError, zlib.error) as error:
        print(f"FAIL: could not be read ({type(error).__name__})", file=sys.stderr)
        return 1
    problems = path_problems + problems
    print(json.dumps(facts))
    for line in warnings:
        print("WARNING:", line)
    for line in problems:
        print("FAIL:", line, file=sys.stderr)
    if problems:
        return 1
    print("PASS: SHA-256, paths, licence files, private-data patterns, Rust notices. "
          "NOT CHECKED: .pak/.ucas/.utoc contents, legal clearance, signature, startup.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

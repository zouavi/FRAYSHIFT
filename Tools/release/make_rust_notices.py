"""Write the notices of the Rust crates used by the FRAYSHIFT Windows tools.

Offline and read-only on its inputs. Every text comes from the .crate archive whose
SHA-256 is pinned in Cargo.lock, never from the unpacked cache or from the network
(one exception, written in full below: TOKIO).
Output: a notice folder in the format of Tools/release/private_rust_tools.py, plus one
readable text per tool with only the crates that are linked into its executable.
This is an inventory of facts, not legal clearance.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import subprocess
import tarfile
import tomllib

TARGET = "x86_64-pc-windows-msvc"
EXES = {"RixeLauncher": "frayshift-launcher.exe", "RixeIntegrity": "rixe-integrity.exe",
        "RixeBugReport": "rixe-bugreport.exe", "RixeNetCheck": "rixe-netcheck.exe"}
STD_NOTICE = "Rust-stdlib-COPYRIGHT-library.html"
NOTICE = re.compile(r"(licen[cs]e|copying|copyright|notice|unlicense|authors|patents)([-_.].*)?", re.I)
CODE = {".rs", ".c", ".h", ".py", ".toml", ".sh"}
# Texts that apply only to another choice of an "OR" licence: kept in the folder, not in the readable text.
NOT_CHOSEN = {("zstd-sys", "zstd/COPYING"): "GPL-2.0, the alternative to zstd's BSD licence: not chosen"}
# Notices that exist only at the top of a source file compiled into the executable.
EMBEDDED = {"zstd-sys": ["zstd/lib/dictBuilder/divsufsort.c", "zstd/lib/common/threading.c",
                         "zstd/lib/common/xxhash.h"],
            "flate2": ["src/bufreader.rs"]}

# zlib-rs says that src/deflate/sym_buf.rs is "taken from" tokio but ships no tokio notice.
# Precaution: tokio's own LICENSE (MIT, crate tokio 1.55.0) is added to the readable text.
TOKIO = """MIT License

Copyright (c) Tokio Contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
"""
EXTRA = {"zlib-rs": ("src/deflate/sym_buf.rs, taken from tokio", TOKIO)}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def cargo(repo, tool, *args):
    return subprocess.check_output(["cargo", *args, "--locked", "--offline", "--manifest-path",
                                    str(repo / "Tools" / tool / "Cargo.toml")], text=True, encoding="utf-8")


def closure(repo, tool):
    """Same rule as private_rust_tools.required_closure: normal and build, never dev."""
    data = json.loads(cargo(repo, tool, "metadata", "--format-version", "1", "--filter-platform", TARGET))
    nodes = {n["id"]: n for n in data["resolve"]["nodes"]}
    packages = {p["id"]: p for p in data["packages"]}
    pending, seen = [data["resolve"]["root"]], set()
    while pending:
        item = pending.pop()
        if item in seen:
            continue
        seen.add(item)
        pending += [d["pkg"] for d in nodes[item]["deps"] if any(k["kind"] in (None, "build") for k in d["dep_kinds"])]
    return {(packages[i]["name"], packages[i]["version"]): packages[i] for i in seen if packages[i]["source"]}


def linked(repo, tool):
    """Crates of the executable itself: cargo tree honours the enabled features, metadata does not."""
    found = set()
    for line in cargo(repo, tool, "tree", "--target", TARGET, "-e", "normal,no-proc-macro",
                      "--prefix", "none", "-f", "{p}").splitlines():
        match = re.match(r"(\S+) v(\S+)(.*)", line)
        if match and "(proc-macro)" not in match[3] and not re.search(r"\([A-Za-z]:|\(/", match[3]):
            found.add((match[1], match[2]))
    return found


def checksums(repo, tool):
    doc = tomllib.loads((repo / "Tools" / tool / "Cargo.lock").read_text(encoding="utf-8"))
    return {(p["name"], p["version"]): p["checksum"] for p in doc["package"] if "checksum" in p}


def read_crate(path, checksum, name, version):
    if not path.is_file():
        raise ValueError(f"missing archive: {path.name}")
    if sha(path.read_bytes()) != checksum:
        raise ValueError(f"archive differs from Cargo.lock: {path.name}")
    notices, embedded, root = {}, {}, f"{name}-{version}/"
    with tarfile.open(path, "r:gz") as tar:
        for member in tar:
            rel = member.name.removeprefix(root)
            pure = PurePosixPath(rel)
            if not member.isfile() or not member.name.startswith(root):
                continue
            # A pinned archive can still contain invalid Windows paths. Never turn
            # absolute, aliasing or platform-dependent archive names into writes.
            if (pure.is_absolute() or any(not part or part in (".", "..") or
                    part[-1] in ". " or any(ord(c) < 32 or c in '\\:<>"|?*' for c in part)
                    for part in rel.split("/"))):
                raise ValueError("unsafe notice path in crate archive")
            if NOTICE.fullmatch(pure.name) and pure.suffix.lower() not in CODE:
                if rel in notices:
                    raise ValueError("duplicate notice path in crate archive")
                notices[rel] = tar.extractfile(member).read()
            elif rel in EMBEDDED.get(name, ()):
                embedded[rel] = head_comment(tar.extractfile(member).read().decode("utf-8"))
    missing = set(EMBEDDED.get(name, ())) - set(embedded)
    if not notices or missing:
        raise ValueError(f"no licence text, or embedded notice moved, in {path.name}: {sorted(missing)}")
    return notices, embedded


def head_comment(text):
    if text.startswith("/*"):
        return text[:text.index("*/") + 2] + "\n"
    lines = []
    for line in text.splitlines():
        if not line.startswith("//"):
            break
        lines.append(line)
    if not lines:
        raise ValueError("the embedded notice is no longer at the top of the file")
    return "\n".join(lines) + "\n"


def readable(tool, crates, std_sha):
    line = "=" * 78
    out = [f"THIRD-PARTY NOTICES - {EXES[tool]} (Windows x64)", "",
           "This text covers the code of other authors compiled into this executable. It does not",
           "change their licences, nor the licence of FRAYSHIFT itself, and it is not legal advice.", "",
           "1. Rust standard library", f"   Copyright The Rust Project Developers and others. Full notices: {STD_NOTICE}",
           f"   SHA-256 {std_sha}", ""]
    if not crates:
        return "\n".join(out + ["2. Rust crates: none. This tool uses only the standard library.", ""])
    out += [f"2. Rust crates ({len(crates)})", ""]
    texts = {}
    for c in crates:
        label = f"{c['name']} {c['version']}"
        out.append(f"   {label} | {c['license']} | {c['repository'] or 'https://crates.io/crates/' + c['name']}")
        for rel, data in c["notices"].items():
            if (c["name"], rel) in NOT_CHOSEN:
                continue
            text = data.decode("utf-8").replace("\r\n", "\n").strip("\n")
            texts.setdefault(text, []).append(f"{label}: {rel}")
        for rel, text in c["embedded"].items():
            texts.setdefault(text.strip("\n"), []).append(f"{label}: {rel} (notice at the top of the source file)")
        if c["name"] in EXTRA:
            origin, text = EXTRA[c["name"]]
            texts.setdefault(text.strip("\n"), []).append(f"{label}: {origin}")
    out += ["", "   Where a crate offers a choice (OR), all offered texts are reproduced, except the GPL-2.0",
            "   alternative of zstd: zstd is used under its BSD licence.", "", "3. Full texts", ""]
    for text, users in texts.items():
        out += [line, *users, line, "", text, "", ""]
    return "\n".join(out)


def generate(repo, cache, std_notice, output, commit):
    if output.exists() and any(output.iterdir()):
        raise ValueError("use a new or empty output folder")
    output.mkdir(parents=True, exist_ok=True)
    std = std_notice.read_bytes()
    crates, tools, ships = {}, {}, {}
    for tool in EXES:
        graph, locks, ships[tool] = closure(repo, tool), checksums(repo, tool), linked(repo, tool)
        if not ships[tool] <= set(graph):
            raise ValueError(f"linked crate outside the closure of {tool}: {sorted(ships[tool] - set(graph))}")
        tools[tool] = sorted(f"{n}@{v}" for n, v in graph)
        for key, package in graph.items():
            if key in crates:
                if crates[key]["checksum"] != locks[key]:
                    raise ValueError(f"two checksums for {key}")
            else:
                notices, embedded = read_crate(cache / f"{key[0]}-{key[1]}.crate", locks[key], *key)
                crates[key] = {"name": key[0], "version": key[1], "license": package["license"],
                               "repository": package["repository"], "checksum": locks[key], "tools": [],
                               "notices": dict(sorted(notices.items())), "embedded": embedded}
            crates[key]["tools"].append(tool)
    packages = []
    for key, c in sorted(crates.items()):
        files = []
        for rel, data in c["notices"].items():
            path = output / f"{c['name']}-{c['version']}" / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            files.append({"path": rel, "bytes": len(data), "sha256": sha(data)})
        packages.append({"name": c["name"], "version": c["version"], "license": c["license"],
                         "cargo_lock_checksum": c["checksum"], "tools": sorted(c["tools"]),
                         "linked_in": sorted(t for t in EXES if key in ships[t]), "notice_files": files})
    (output / STD_NOTICE).write_bytes(std)
    index = {}
    for tool, exe in EXES.items():
        used = [c for key, c in sorted(crates.items()) if key in ships[tool]]
        text = readable(tool, used, sha(std)).encode("utf-8")
        path = f"NOTICES-{exe.removesuffix('.exe')}.txt"
        (output / path).write_bytes(text)
        index[tool] = {"path": path, "bytes": len(text), "sha256": sha(text)}
    (output / "inventory.json").write_text(json.dumps({
        "source_commit": commit, "target": TARGET,
        "note": "tools/packages: conservative closure (normal and build, no dev). linked_in: crates compiled "
                "into the executable. Not legal clearance.",
        "tools": tools, "readable_notices": index, "packages": packages}, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\n")
    return {t: (len(ships[t]), len(tools[t])) for t in EXES}, len(packages), sum(len(p["notice_files"]) for p in packages)


def require_source(repo, commit):
    """The recorded source ID must identify the actual clean checkout."""
    if not re.fullmatch(r"[0-9a-f]{40}", commit):
        raise ValueError("source commit must be a full lowercase Git SHA")
    def git(*args):
        try:
            return subprocess.check_output(["git", "-C", str(repo), *args],
                                           text=True, encoding="utf-8", stderr=subprocess.DEVNULL)
        except (OSError, subprocess.CalledProcessError) as exc:
            raise ValueError("cannot verify source commit") from exc
    if git("rev-parse", "HEAD").strip() != commit:
        raise ValueError("source commit does not match HEAD")
    if git("status", "--porcelain", "--untracked-files=all").strip():
        raise ValueError("notices require a clean checkout")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("repo", "crate-cache", "std-notice", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--source-commit", required=True)
    a = parser.parse_args()
    repo, output = a.repo.resolve(), a.output.resolve()
    try:
        require_source(repo, a.source_commit)
        if output.is_relative_to(repo) or output.is_relative_to(a.crate_cache.resolve()):
            raise ValueError("notice output must be outside the source and crate cache")
        result = generate(repo, a.crate_cache, a.std_notice, output, a.source_commit)
    except ValueError as error:
        parser.error(str(error))
    print(result)


if __name__ == "__main__":
    main()

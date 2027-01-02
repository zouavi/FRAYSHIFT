"""Build an explicitly private, separate Windows Rust tools bundle from tested binaries.

No network, signing or publication. The executable hashes are pins supplied by the
operator from a trusted local build/test; they are not signatures. A notice index
must have been prepared from the locked dependency graph and verified crate archives.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tomllib
import zipfile

TOOLS = ("RixeIntegrity", "RixeNetCheck")
FILES = ("rixe-integrity.exe", "rixe-netcheck.exe")
HEX = re.compile(r"[0-9a-f]{64}")
SAFE_COMPONENT = re.compile(r"[A-Za-z0-9_.+@-]+")
STD_NOTICE = "Rust-stdlib-COPYRIGHT-library.html"
# rustc writes the crate cache path, so the Windows account name, into the executable.
USER_PATH = re.compile(rb"[a-z]:[\\/]{1,2}users[\\/]", re.I)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def validate_pin(path, pin):
    if not HEX.fullmatch(pin) or not path.is_file() or digest(path) != pin:
        raise ValueError(f"pin mismatch or missing input: {path.name}")


def refuse_user_path(path):
    # Heuristic only: not a full secret scan, never disclose matched bytes or the input name.
    data = path.read_bytes()
    # Windows programs may keep text in UTF-16: read both byte alignments too.
    if any(USER_PATH.search(view) for view in (data, data[::2], data[1::2])):
        raise ValueError("Windows user path in a selected program: rebuild it with "
                         "RUSTFLAGS=--remap-path-prefix=<user profile>=/home")


def under(root, rel):
    # Reject traversal, absolute paths and non-regular/symlinked source entries.
    p = PurePosixPath(rel)
    if p.is_absolute() or not p.parts or any(x in (".", "..") or not SAFE_COMPONENT.fullmatch(x) for x in p.parts):
        raise ValueError("unsafe relative path")
    path = root.joinpath(*p.parts)
    if not path.resolve().is_relative_to(root.resolve()) or any(x.is_symlink() for x in (path, *path.parents) if x != root and x.is_relative_to(root)):
        raise ValueError("notice path escapes selected directory")
    return path


def git(repo, *args):
    return subprocess.check_output(["git", "-C", str(repo), *args])


def require_clean_source(repo, source, tested):
    if git(repo, "rev-parse", "HEAD").decode().strip() != source or git(repo, "status", "--porcelain"):
        raise ValueError("checkout must be clean at the requested source commit")
    # Documentation-only later commits are allowed if both Rust trees are identical.
    if git(repo, "diff", "--name-only", tested, source, "--", *(f"Tools/{t}" for t in TOOLS)).strip():
        raise ValueError("tested Rust source differs from bundle source")


def locked_packages(repo):
    result = {}
    for tool in TOOLS:
        doc = tomllib.loads((repo / "Tools" / tool / "Cargo.lock").read_text(encoding="utf-8"))
        result[tool] = {(p["name"], p["version"]): p["checksum"] for p in doc["package"] if "checksum" in p}
    return result


def required_closure(repo, tool):
    manifest = repo / "Tools" / tool / "Cargo.toml"
    raw = subprocess.check_output([
        "cargo", "metadata", "--locked", "--offline", "--format-version", "1",
        "--filter-platform", "x86_64-pc-windows-msvc", "--manifest-path", str(manifest)
    ])
    metadata = json.loads(raw)
    nodes = {n["id"]: n for n in metadata["resolve"]["nodes"]}
    packages = {p["id"]: p for p in metadata["packages"]}
    root = metadata["resolve"]["root"]
    if root not in nodes:
        raise ValueError("unresolved dependency root")
    pending = [root]
    seen = set()
    while pending:
        item = pending.pop()
        if item in seen:
            continue
        seen.add(item)
        for dep in nodes[item]["deps"]:
            if any(k["kind"] in (None, "build") for k in dep["dep_kinds"]):
                pending.append(dep["pkg"])
    return {f"{packages[p]['name']}@{packages[p]['version']}" for p in seen if p != root}


def validated_inventory(repo, notice_root, stdlib_sha):
    inventory = json.loads((notice_root / "inventory.json").read_text(encoding="utf-8"))
    locked = locked_packages(repo)
    packages = {}
    for p in inventory["packages"]:
        name, version = p["name"], p["version"]
        if not SAFE_COMPONENT.fullmatch(name) or not SAFE_COMPONENT.fullmatch(version):
            raise ValueError("invalid package identity")
        users = sorted(set(p["tools"]).intersection(TOOLS))
        if not users:
            continue
        key = (name, version)
        if key in packages:
            raise ValueError("duplicate package")
        for t in users:
            if locked[t].get(key) != p["cargo_lock_checksum"]:
                raise ValueError("Cargo.lock mismatch for " + name)
        files = p["notice_files"]
        if not files:
            raise ValueError("missing notices for " + name)
        seen = set()
        for f in files:
            rel = f["path"]
            if rel in seen:
                raise ValueError("duplicate notice")
            seen.add(rel)
            validate_pin(under(notice_root, name+"-"+version+"/"+rel), f["sha256"])
            if under(notice_root, name+"-"+version+"/"+rel).stat().st_size != f["bytes"]:
                raise ValueError("notice size mismatch")
        packages[key] = {**p, "tools": users}
    for t in TOOLS:
        expected = required_closure(repo, t)
        if set(inventory["tools"][t]) != expected:
            raise ValueError("notice index differs from actual dependency closure for "+t)
        actual = {f"{p['name']}@{p['version']}" for p in packages.values() if t in p["tools"]}
        if actual != expected:
            raise ValueError("notice inventory closure mismatch for "+t)
    validate_pin(under(notice_root, STD_NOTICE), stdlib_sha)
    return list(packages.values()), inventory["source_commit"]


def readable_notices(notice_root):
    """One text per executable. It also holds notices that exist only inside source files."""
    index = json.loads((notice_root / "inventory.json").read_text(encoding="utf-8")).get("readable_notices", {})
    result = []
    for tool, exe in zip(TOOLS, FILES):
        name = f"NOTICES-{exe.removesuffix('.exe')}.txt"
        if index.get(tool, {}).get("path") != name:
            raise ValueError("missing readable notice for " + tool)
        validate_pin(under(notice_root, name), index[tool]["sha256"])
        result.append(name)
    return result


def run(exe, *args):
    subprocess.run([str(exe), *(str(a) for a in args)], check=True, timeout=180)


def build(args):
    repo, notice_root, output = (p.resolve() for p in (args.repo, args.notices, args.output))
    if output.exists() or output.is_relative_to(repo):
        raise ValueError("use a new output directory outside the repository")
    require_clean_source(repo, args.source_commit, args.tested_commit)
    binaries = [(args.integrity.resolve(), args.integrity_sha256), (args.netcheck.resolve(), args.netcheck_sha256)]
    for file, pin in binaries:
        validate_pin(file, pin)
        refuse_user_path(file)
    packages, notice_basis = validated_inventory(repo, notice_root, args.stdlib_sha256)
    texts = readable_notices(notice_root)

    payload = output / "private-tools"
    payload.mkdir(parents=True)
    for (binary,_), name in zip(binaries, FILES):
        shutil.copyfile(binary, payload/name)
    notices = payload/"Notices"
    notices.mkdir()
    for p in packages:
        dirname=p["name"]+"-"+p["version"]
        for f in p["notice_files"]:
            dest=under(notices, dirname+"/"+f["path"])
            dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(under(notice_root, dirname+"/"+f["path"]),dest)
    for name in (STD_NOTICE, *texts):
        shutil.copyfile(under(notice_root,name),notices/name)
    (notices/"inventory.json").write_text(json.dumps({
        "source_commit":args.source_commit, "dependency_basis_commit":notice_basis,
        "note":"Conservative non-dev closure including build dependencies; not legal clearance or proof of precisely linked code.",
        "tools":TOOLS,"packages":packages},ensure_ascii=False,indent=2),encoding="utf-8")
    for name in ("LICENSE","THIRD_PARTY_NOTICES.md"):
        (payload/name).write_bytes(git(repo,"show",args.source_commit+":"+name))
    for tool in TOOLS:
        (payload/(tool+"-README.md")).write_bytes(git(repo,"show",args.source_commit+":Tools/"+tool+"/README.md"))
    (payload/"READ-ME-FIRST.txt").write_text(
        "FRAYSHIFT private Rust tools, Windows x64, evaluation only. Not a game release.\n"
        "No signature, official downloader or telemetry. Keep this bundle private.\n"
        "Close the game before repair; use a separate known-good copy and an independently trusted manifest pin.\n"
        "NetCheck is an optional diagnostic to a responder, not proof of game-server availability.\n"
        "Needs the Microsoft Visual C++ 2015-2022 Redistributable (x64). It is not in this bundle.\n"
        "No central service; do not expose another port without deciding and configuring it.\n"
        "Original software is noncommercial; third-party and Rust notices are included conservatively, not legal clearance.\n"
        "The payload manifest and hash are outside the ZIP.\n",encoding="utf-8")
    exe=payload/FILES[0]
    manifest=output/"private-tools-manifest.json"
    run(exe,"manifest",payload,"--version",args.source_commit[:12],"-o",manifest)
    pin=digest(manifest)
    (output/"private-tools-manifest.sha256").write_text(pin+"\n",encoding="ascii")
    run(exe,"verify",payload,manifest,"--manifest-sha256",pin)
    archive=output/"FRAYSHIFT-tools-private-win64.zip"
    with zipfile.ZipFile(archive,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=5) as z:
        for path in sorted(payload.rglob("*")):
            if path.is_file():
                info=zipfile.ZipInfo(path.relative_to(payload).as_posix(),date_time=(2026,1,1,0,0,0))
                info.compress_type=zipfile.ZIP_DEFLATED
                z.writestr(info,path.read_bytes(),compresslevel=5)
    run(exe,"verify-zip",archive,manifest,"--manifest-sha256",pin)
    result={"source_commit":args.source_commit,"tested_commit":args.tested_commit,
            "bundle_sha256":digest(archive),"manifest_sha256":pin,"files":sum(p.is_file() for p in payload.rglob("*")),
            "notice_files":sum(len(p["notice_files"]) for p in packages),"dependencies":len(packages),
            "status":"private prototype; no signature or publication"}
    (output/"bundle-result.json").write_text(json.dumps(result,indent=2),encoding="utf-8")
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--private",action="store_true",required=True)
    for name in ("repo","notices","output","integrity","netcheck"):
        parser.add_argument("--"+name,type=Path,required=True)
    for name in ("integrity-sha256","netcheck-sha256","stdlib-sha256","source-commit","tested-commit"):
        parser.add_argument("--"+name,required=True)
    args=parser.parse_args()
    print(json.dumps(build(args),indent=2))
if __name__=="__main__":
    main()

"""Copy the licence texts of the third-party parts of a packaged Windows game beside it.

Run: python Tools/release/collect_third_party_licences.py --engine D:/UE_5.8/Engine
         --package PACKAGE_FOLDER --linker-file fps-Win64-Shipping.exe.rsp --out PACKAGE_FOLDER/licences/third-party
The linker file names every library linked in the game. A library, DLL, program or font that
third_party_components.json does not know stops the script: look up its licence, then add it.
A Shipping program that links a module of Unreal's Developer or Editor folders stops it too: the
Unreal EULA forbids distributing them. Turn the plugin off for the game in fps.uproject.
It copies notices; it does not decide whether a part may be distributed. Source embedded in
Unreal's modules and the content of the paks are listed by hand ("embedded") and not detected.
"""
import argparse
from fnmatch import fnmatch
import json
from pathlib import Path
import re
import sys

COMPONENTS = Path(__file__).with_name("third_party_components.json")
CHECKED_SUFFIXES = {".dll", ".exe", ".ttf", ".otf", ".msi"}


def linked_libraries(linker_text):
    """Third-party libraries of a linker response file, as paths below Engine/."""
    found = set()
    for line in linker_text.splitlines():
        path = line.strip().strip('"').replace("\\", "/")
        if not path.lower().endswith(".lib") or path.startswith("/") or "/" not in path:
            continue  # objects, options and the system libraries of the Windows SDK
        if "/Intermediate/" in path:
            continue  # import libraries of Unreal's own modules
        if "/Engine/" in path:
            path = path.rsplit("/Engine/", 1)[1]
        elif path.startswith("../"):
            path = path[3:]  # the linker runs in Engine/Source
        else:
            path = "Source/" + path
        found.add(path)
    return found


def developer_modules(linker_text, engine):
    """Modules of Unreal's Developer and Editor folders linked in a Shipping program."""
    folders = [engine / "Source" / name for name in ("Developer", "Editor")]
    restricted = {p.name[:-len(".Build.cs")].lower() for f in folders for p in f.rglob("*.Build.cs")}
    found = set()
    for line in linker_text.splitlines():
        match = re.search(r"([^\"]*)/Intermediate/Build/.*/Shipping/([^/\"]+)/[^/]+$", line.replace("\\", "/"))
        if not match:
            continue
        owner, module = match.groups()
        if re.search(r"(^|/)Plugins/(Developer|Editor)/", owner) or (
                module.lower() in restricted and (owner == ".." or owner.endswith("/Engine"))):
            found.add(module)
    return sorted(found)


def package_files(package):
    return {p.relative_to(package).as_posix() for p in package.rglob("*")
            if p.is_file() and p.suffix.lower() in CHECKED_SUFFIXES}


def matches(path, patterns):
    return any(fnmatch(path.lower(), pattern.lower()) for pattern in patterns)


def select(components, libraries, files):
    """Components present, and the paths no component describes."""
    known = lambda paths, key: {p for p in paths if any(matches(p, c.get(key, [])) for c in components)}
    unknown = sorted((libraries - known(libraries, "libs")) | (files - known(files, "files")))
    present = [c for c in components if c.get("embedded")
               or any(matches(p, c.get("libs", [])) for p in libraries)
               or any(matches(p, c.get("files", [])) for p in files)]
    return present, unknown


def read_text(path):
    data = path.read_bytes()
    if data[:2] in (b"\xff\xfe", b"\xfe\xff"):
        return data.decode("utf-16")
    try:
        return data.decode("utf-8-sig")
    except UnicodeDecodeError:
        return data.decode("cp1252", "replace")


def licence_texts(engine, source):
    """(origin, text) of one entry of "texts"."""
    if isinstance(source, dict):
        lines = read_text(engine / source["file"]).splitlines()
        start = next((i for i, line in enumerate(lines) if source["from"] in line), None)
        end = None if start is None else next(
            (i for i in range(start, len(lines)) if source["to"] in lines[i]), None)
        if end is None:
            raise ValueError(f"licence lines not found in {source['file']}")
        return [(source["file"], "\n".join(lines[start:end + 1]))]
    paths = sorted(engine.glob(source)) if "*" in source else [engine / source]
    texts = [(p.relative_to(engine).as_posix(), read_text(p)) for p in paths if p.is_file()]
    if not texts or any(not text.strip() for _, text in texts):
        raise ValueError(f"licence text missing or empty: {source}")
    return texts


def render(engine, component):
    parts = [component["name"], "=" * len(component["name"]), ""]
    if component.get("statement"):
        parts += [component["statement"], ""]
    if component.get("terms"):
        parts += ["Terms: " + component["terms"], ""]
    for source in component.get("texts", []):
        for origin, text in licence_texts(engine, source):
            parts += [f"--- from Unreal Engine: {origin} ---", "", text.strip(), ""]
    for source in component.get("plugin_texts", []):
        plugins = COMPONENTS.resolve().parents[2] / "Plugins"
        for origin, text in licence_texts(plugins, source):
            parts += [f"--- from project plugin: {origin} ---", "", text.strip(), ""]
    return "\n".join(parts)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--engine", type=Path, required=True)
    parser.add_argument("--package", type=Path, required=True)
    parser.add_argument("--linker-file", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        components = json.loads(COMPONENTS.read_text(encoding="utf-8"))["components"]
        linker_text = read_text(args.linker_file)
        libraries = linked_libraries(linker_text)
        files = package_files(args.package)
        if not libraries or not files:
            raise ValueError("no linked library or no program found: wrong linker file or package folder")
        developer = developer_modules(linker_text, args.engine)
        if developer:
            raise ValueError("Developer or Editor code of Unreal in a Shipping program: " + ", ".join(developer))
        present, unknown = select(components, libraries, files)
        if unknown:
            raise ValueError("no licence recorded for: " + ", ".join(unknown))
        pages = {re.sub(r"[^a-z0-9]+", "-", c["name"].lower()).strip("-") + ".txt": render(args.engine, c)
                 for c in present}
    except (OSError, ValueError, KeyError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        return 1
    args.out.mkdir(parents=True, exist_ok=True)
    for name, text in pages.items():
        (args.out / name).write_text(text, encoding="utf-8", newline="\n")
    index = ["Third-party parts of this game and their licence texts", ""]
    index += [f"{component['name']}: {name}" for component, name in zip(present, pages)]
    (args.out / "INDEX.txt").write_text("\n".join(index) + "\n", encoding="utf-8", newline="\n")
    print(f"PASS: {len(pages)} components, {len(libraries)} linked libraries, {len(files)} programs, DLLs and fonts")
    return 0


if __name__ == "__main__":
    sys.exit(main())

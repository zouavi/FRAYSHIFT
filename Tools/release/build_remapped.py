"""Plan, and only on explicit request run, offline Cargo builds with remapped paths.

Default: print a plan as JSON and touch nothing. With --execute: run it.
The summary never contains a real path. A successful build proves nothing about the
content of the binaries: output_proof.py takes the same options plus --target, and proves them.
Needs Python 3.11 or later, Windows paths only.
"""
import argparse
from dataclasses import dataclass
import json
import os
from pathlib import PureWindowsPath
import re
import subprocess
import sys

# Also the build order, whatever the order on the command line.
TOOLS = ("RixeIntegrity", "RixeNetCheck", "RixeBugReport", "RixeLauncher")
BINARIES = {"RixeIntegrity": "rixe-integrity.exe", "RixeNetCheck": "rixe-netcheck.exe",
            "RixeBugReport": "rixe-bugreport.exe", "RixeLauncher": "frayshift-launcher.exe"}
TRIPLE = "x86_64-pc-windows-msvc"  # the only accepted --target
NEUTRAL = {"profile": "/home", "cargo-home": "/cargo", "source": "/src", "target-dir": "/target"}
SEPARATOR = "\x1f"  # defined by Cargo for CARGO_ENCODED_RUSTFLAGS: spaces need no quoting
# Inherited settings that would be lost silently, or would change compiler, profile or output.
CONFLICT = re.compile(
    r"CARGO_ENCODED_RUSTFLAGS|(CARGO_BUILD_|CARGO_TARGET_.+_)?RUSTFLAGS"
    r"|(CARGO_BUILD_)?RUSTC(_WRAPPER|_WORKSPACE_WRAPPER)?|CARGO_BUILD_TARGET|CARGO_PROFILE_.+")


@dataclass(frozen=True)
class Plan:
    cargo: PureWindowsPath
    paths: dict      # role -> path
    manifests: dict  # tool -> path, in build order
    remaps: tuple    # (role, neutral path), least specific first
    commands: dict   # tool -> argv
    env: dict        # complete environment of the child process
    outputs: dict    # tool -> expected executable; empty without an explicit target


def clean_path(role, raw):
    """Accept one spelling only: rustc compares prefixes literally. Never echo the value."""
    if not raw or raw != raw.strip():
        raise ValueError(f"{role}: empty path or surrounding spaces")
    # '=' separates both sides of a remap; control characters include the flag separator.
    if any(ord(c) < 32 or c in '<>"|?*=' for c in raw):
        raise ValueError(f"{role}: forbidden character")
    path = PureWindowsPath(raw[0].upper() + raw[1:])
    if not re.fullmatch(r"[A-Z]:", path.drive) or not path.root:
        raise ValueError(f"{role}: absolute path with a drive letter required")
    names = path.parts[1:]
    if not names:
        raise ValueError(f"{role}: a drive root is too broad")
    if any(n == ".." or n[-1] in ". " or ":" in n or re.search(r"~\d", n) for n in names):
        raise ValueError(f"{role}: ambiguous component ('..', short name, trailing dot or space)")
    return path


def make_plan(cargo, profile, cargo_home, source, target_dir, manifests, environ,
              target=None):
    """Pure function: no disk access, no process, and environ is only read.

    manifests is a sequence of (tool, path) pairs.
    """
    if target not in (None, TRIPLE):
        raise ValueError("target: only " + TRIPLE + " is accepted")
    cargo = clean_path("cargo", cargo)
    if cargo.name.lower() != "cargo.exe":  # a .bat or .cmd would go through cmd.exe
        raise ValueError("cargo: path of cargo.exe required")
    raw = {"profile": profile, "cargo-home": cargo_home, "source": source, "target-dir": target_dir}
    paths = {role: clean_path(role, value) for role, value in raw.items()}
    if len(set(paths.values())) != len(paths):
        raise ValueError("the same path is used for two roles")
    if any(p.is_relative_to(paths["target-dir"]) for r, p in paths.items() if r != "target-dir"):
        raise ValueError("target-dir: must not contain another supplied path")

    given = {}
    for tool, value in manifests:
        if tool not in TOOLS:
            raise ValueError("manifest: unknown tool, expected one of " + ", ".join(TOOLS))
        if tool in given:
            raise ValueError(f"manifest {tool}: supplied twice")
        path = clean_path(f"manifest {tool}", value)
        if path.name != "Cargo.toml" or not path.is_relative_to(paths["source"]):
            raise ValueError(f"manifest {tool}: must be a Cargo.toml inside source")
        if path in given.values():
            raise ValueError(f"manifest {tool}: same file as another tool")
        given[tool] = path
    if not given:
        raise ValueError("manifest: at least one tool required")
    given = {tool: given[tool] for tool in TOOLS if tool in given}

    # A separate build directory could hold older results: outputs would no longer be fresh.
    conflicts = sorted(k.upper() for k, v in environ.items() if v and (
        CONFLICT.fullmatch(k.upper()) or target and k.upper() == "CARGO_BUILD_BUILD_DIR"))
    if conflicts:
        raise ValueError("unset first, conflicting environment: " + ", ".join(conflicts))

    # rustc applies the LAST matching remap: parents first, nested paths after them.
    remaps = tuple((r, NEUTRAL[r]) for r in sorted(paths, key=lambda r: len(paths[r].parts)))
    forced = {
        "CARGO_ENCODED_RUSTFLAGS": SEPARATOR.join(
            f"--remap-path-prefix={paths[role]}={neutral}" for role, neutral in remaps),
        "CARGO_HOME": str(paths["cargo-home"]),  # the cache used is the cache remapped
        "CARGO_NET_OFFLINE": "true",
        "RUSTUP_AUTO_INSTALL": "0",
    }
    env = {k: v for k, v in environ.items() if k.upper() not in forced} | forced
    commands = {tool: [str(cargo), "build", "--release", "--locked", "--offline",
                       "--manifest-path", str(manifest),
                       "--target-dir", str(paths["target-dir"] / tool),
                       *(["--target", target] if target else [])]
                for tool, manifest in given.items()}
    outputs = {tool: paths["target-dir"] / tool / target / "release" / BINARIES[tool]
               for tool in given} if target else {}
    return Plan(cargo, paths, given, remaps, commands, env, outputs)


def summary(plan, status, proofs=()):
    """Built from placeholders only, so no real path can slip in."""
    result = {
        "status": status,
        "remaps_in_order": [f"<{role}>={neutral}" for role, neutral in plan.remaps],
        "commands": [["<cargo>", *argv[1:5], "--manifest-path", f"<manifest:{tool}>",
                      "--target-dir", f"<target-dir>/{tool}", *argv[9:]]
                     for tool, argv in plan.commands.items()],
        "binaries_scanned": bool(proofs),
    }
    if plan.outputs:
        result["expected_outputs"] = [f"<target-dir>/{tool}/{TRIPLE}/release/{path.name}"
                                      for tool, path in plan.outputs.items()]
    if proofs:
        result["proofs"] = list(proofs)
    return result


def check_disk(plan):
    """Existing inputs, spelled as on disk: a link or another letter case defeats the remap."""
    files = {"cargo": plan.cargo, **{f"manifest {t}": p for t, p in plan.manifests.items()}}
    for role, path in {**files, **plan.paths}.items():
        if role in files and not os.path.isfile(path):
            raise ValueError(f"{role}: file not found")
        if role in plan.paths and role != "target-dir" and not os.path.isdir(path):
            raise ValueError(f"{role}: directory not found")
        # cargo.exe itself may be a link (rustup proxy); its path is not remapped.
        if role != "cargo" and os.path.realpath(path) != str(path):
            raise ValueError(f"{role}: link or spelling different from the disk")


def execute(plan):
    """Run in order and stop at the first failure. Cargo's own output may show real paths."""
    check_disk(plan)
    for tool, argv in plan.commands.items():
        try:
            code = subprocess.run(argv, env=plan.env, cwd=str(plan.manifests[tool].parent),
                                  stdin=subprocess.DEVNULL, shell=False).returncode
        except OSError:
            raise RuntimeError(f"{tool}: cargo could not be started") from None
        if code:
            raise RuntimeError(f"{tool}: cargo failed with exit code {code}")


def main(argv=None, prove=None):
    """prove(plan) replaces execute: it builds, checks every output and returns the proofs."""
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    single = ("cargo", "profile", "cargo-home", "source", "target-dir")
    for name in single:  # append: a repeated option is refused, not silently replaced
        parser.add_argument("--" + name, action="append", required=True, metavar="PATH")
    parser.add_argument("--manifest", action="append", required=True, metavar="TOOL=PATH",
                        help="repeat once per tool: " + ", ".join(TOOLS))
    parser.add_argument("--target", action="append", metavar="TRIPLE",
                        help=f"only {TRIPLE}; required by output_proof.py")
    parser.add_argument("--execute", action="store_true", help="really run Cargo (default: plan only)")
    args, unknown = parser.parse_known_args(argv)
    if unknown:
        parser.error(f"{len(unknown)} unrecognized argument(s); quote paths that contain spaces")
    values = {name.replace("-", "_"): getattr(args, name.replace("-", "_")) for name in single}
    try:
        for name, value in values.items():
            if len(value) != 1:
                raise ValueError(f"{name.replace('_', '-')}: supplied more than once")
        if args.target and len(args.target) != 1:
            raise ValueError("target: supplied more than once")
        if prove and not args.target:
            raise ValueError("target: required, --target " + TRIPLE)
        if args.target and args.execute and not prove:
            raise ValueError("target: run output_proof.py, which also proves the outputs")
        pairs = [item.partition("=")[::2] for item in args.manifest]
        plan = make_plan(**{k: v[0] for k, v in values.items()}, manifests=pairs, environ=os.environ,
                         target=args.target[0] if args.target else None)
        proofs = ()
        if args.execute and prove:
            proofs = prove(plan)
        elif args.execute:
            execute(plan)
    except ValueError as error:
        parser.error(str(error))
    except RuntimeError as error:
        print(error, file=sys.stderr)
        return 1
    status = "plan only, nothing executed"
    if args.execute:
        status = "built, every output proved" if proofs else "built, NOT scanned"
    print(json.dumps(summary(plan, status, proofs), indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())

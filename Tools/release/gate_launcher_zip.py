"""Gate a final local launcher ZIP before making its public SHA-256 sidecar.

Windows / Python 3.11+. Pass the digest recorded at assembly on a trusted
machine, not a digest calculated from an untrusted transferred copy. No
building, extraction, execution of package members, download or upload.
Both existing independent validators must pass with their complete expected
output; even a WARNING followed by PASS is a refusal.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

from verify_runtime_installer import NotProven, open_locked

# Exact protocol of the two existing validators. A changed output contract must
# be reviewed here rather than making an unknown result look successful.
INSTALLER_OK = ("PROVEN: the installer in the ZIP is the approved Microsoft file. "
                "NOT CHECKED: revocation, redistribution rights, licences, startup.")
CONTENTS_OK = ("PASS: SHA-256, paths, licence files, private-data patterns, Rust notices. "
               "NOT CHECKED: .pak/.ucas/.utoc contents, legal clearance, signature, startup.")
CONTENT_KEYS = {"members", "bytes scanned", "containers not scanned", "Rust programs"}
REFERENCE_KEYS = {"sha256", "version", "product", "signer", "root", "root_sha256"}


class Refused(Exception):
    """No public checksum produced by this invocation."""


def sha256(stream):
    stream.seek(0)
    return hashlib.file_digest(stream, "sha256").hexdigest()


def is_sha(value):
    return isinstance(value, str) and re.fullmatch(r"[a-fA-F0-9]{64}", value) is not None


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("duplicate key")
        result[key] = value
    return result


def nonstandard_constant(value):
    raise ValueError("nonstandard JSON constant")


def parse_result(result, success, label):
    """Accept precisely a JSON object and the known terminal success line.

    A nonzero code, any stderr, warning/error/unknown/duplicate marker, blank
    output, malformed JSON or extra stdout is an inconclusive proof.
    """
    if result.returncode != 0:
        raise Refused(f"{label}: validator returned exit {result.returncode}")
    if result.stderr:
        raise Refused(f"{label}: validator wrote to stderr")
    lines = result.stdout.splitlines()
    if any(line.startswith("WARNING:") for line in lines):
        raise Refused(f"{label}: validator emitted WARNING; manual review required")
    if len(lines) < 2 or lines[-1] != success:
        raise Refused(f"{label}: missing or unexpected success marker")
    try:
        facts = json.loads("\n".join(lines[:-1]), object_pairs_hook=unique_object,
                           parse_constant=nonstandard_constant)
    except (ValueError, TypeError):
        raise Refused(f"{label}: unexpected proof output (including warnings)") from None
    if not isinstance(facts, dict):
        raise Refused(f"{label}: proof is not an object")
    return facts


def installer_facts(facts, pin, ref_pin):
    if (set(facts) != {"zip_sha256", "member", "size", "reference"} or
            facts["zip_sha256"] != pin or not isinstance(facts["member"], str) or
            not facts["member"] or type(facts["size"]) is not int or facts["size"] <= 0):
        raise Refused("installer: expected launcher proof for this ZIP not found")
    ref = facts["reference"]
    if (not isinstance(ref, dict) or set(ref) != REFERENCE_KEYS or
            any(not isinstance(value, str) or not value for value in ref.values()) or
            ref["sha256"] != ref_pin or not is_sha(ref["root_sha256"])):
        raise Refused("installer: reference proof is missing or does not match the locked reference")


def contents_facts(facts):
    if (set(facts) != CONTENT_KEYS or any(type(value) is not int or value < 0
                                         for value in facts.values()) or
            facts["members"] <= 0 or facts["bytes scanned"] <= 0 or
            facts["Rust programs"] <= 0):
        raise Refused("contents: expected launcher facts not found")


def check_command(script, *args):
    return [sys.executable, "-B", "-X", "utf8", str(Path(__file__).resolve().with_name(script)),
            *map(str, args)]


def run_check(command, *, run):
    # The validators are repo-owned Python scripts, never executables in the ZIP.
    return run(command, capture_output=True, text=True, encoding="utf-8", errors="strict",
               check=False)


def write_success(evidence, sidecar, pin, installer, contents):
    """New evidence only. Existing evidence/checksum is never overwritten."""
    evidence.mkdir()
    for name, result in (("verify-runtime-installer.log", installer),
                         ("verify-release-contents.log", contents)):
        with (evidence / name).open("x", encoding="utf-8", newline="\n") as log:
            log.write(f"zip sha256: {pin}\n")
            log.write(result.stdout)
            if not result.stdout.endswith("\n"):
                log.write("\n")
            log.write("exit code: 0\n")
    # Exclusive creation protects an earlier or competing checksum. A failed
    # write may leave private logs, but never a partial new public checksum.
    created = False
    try:
        with sidecar.open("xb") as file:
            created = True
            file.write(f"{pin}  {sidecar.name[:-7]}\n".encode("ascii"))
            file.flush()
            os.fsync(file.fileno())
    except OSError:
        if created:
            sidecar.unlink(missing_ok=True)
        raise


def preflight(archive, pin, repo, reference, evidence, *, rust_notices=None,
              run=subprocess.run, lock=open_locked):
    """The CLI has no injection/skip flag; test hooks use synthetic files only."""
    if not is_sha(pin):
        raise Refused("expected SHA-256 must be 64 hexadecimal digits")
    pin = pin.lower()
    archive, repo, reference, evidence = (Path(p).absolute() for p in (archive, repo, reference, evidence))
    # Sidecar content is a conventional portable sha256sum line (ASCII, LF).
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._ -]*\.zip", archive.name, re.I):
        raise Refused("archive must have a portable ASCII ZIP filename")
    sidecar = archive.with_name(archive.name + ".sha256")
    if os.path.lexists(sidecar) or os.path.lexists(evidence):
        raise Refused("checksum or evidence directory already exists; preserve it and use fresh output")
    if os.path.normcase(str(evidence.resolve())) == os.path.normcase(str(sidecar.resolve())):
        raise Refused("evidence directory and checksum must be distinct")
    if not repo.is_dir() or not all((repo / name).is_file()
                                   for name in ("LICENSE", "THIRD_PARTY_NOTICES.md")):
        raise Refused("repository licence reference is missing")
    if rust_notices is not None and not Path(rust_notices).is_dir():
        raise Refused("Rust notice reference directory is missing")

    # The Windows lock helper already used by the installer verifier denies
    # write/delete access while open. Retain both handles across all checks and
    # checksum creation, and re-hash both inputs immediately before output.
    with lock(archive) as zip_source, lock(reference) as ref_source:
        if sha256(zip_source) != pin:
            raise Refused("archive does not match the trusted SHA-256")
        ref_pin = sha256(ref_source)
        installer = run_check(check_command("verify_runtime_installer.py", archive,
                              "--sha256", pin, "--reference", reference, "--kind", "launcher"), run=run)
        installer_facts(parse_result(installer, INSTALLER_OK, "installer"), pin, ref_pin)
        args = [archive, "--sha256", pin, "--repo", repo, "--kind", "launcher",
                "--runtime-installer", reference]
        if rust_notices is not None:
            args += ["--rust-notices", Path(rust_notices).absolute()]
        contents = run_check(check_command("verify_release_contents.py", *args), run=run)
        contents_facts(parse_result(contents, CONTENTS_OK, "contents"))
        if sha256(zip_source) != pin or sha256(ref_source) != ref_pin:
            raise Refused("archive or reference changed during validation")
        write_success(evidence, sidecar, pin, installer, contents)
    return pin


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--sha256", required=True, help="trusted digest recorded at ZIP assembly")
    parser.add_argument("--repo", type=Path, required=True, help="checkout of the packaged commit, read only")
    parser.add_argument("--reference", type=Path, required=True, help="approved local Microsoft installer")
    parser.add_argument("--evidence-dir", type=Path, required=True, help="new directory for both private proof logs")
    parser.add_argument("--rust-notices", type=Path, help="optional trusted notice reference folder")
    args = parser.parse_args(argv)
    if not is_sha(args.sha256):
        parser.error("--sha256 must be 64 hexadecimal digits")
    try:
        if sys.platform != "win32":
            raise Refused("Microsoft installer proof requires Windows")
        pin = preflight(args.archive, args.sha256, args.repo, args.reference, args.evidence_dir,
                        rust_notices=args.rust_notices)
    except Refused as error:
        print(f"REFUSED: {error}", file=sys.stderr)
        return 1
    except (OSError, UnicodeError, NotProven, ValueError, subprocess.SubprocessError) as error:
        # Never echo exception messages that could contain a private path.
        print(f"REFUSED: could not complete checks ({type(error).__name__})", file=sys.stderr)
        return 1
    print(json.dumps({"zip_sha256": pin, "status": "both automatic launcher gates passed; not release approval"}))
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Offline, read-only comparison of the files kept from the two Shipping matches of J08 (SHIPPING_J08_PROTOCOL.md).

  template                                                     print an empty session.json (always refused as it is)
  copy FOLDER --zip ZIP --zip-sha256 HASH --runtime-installer MODE   is this extracted copy still exactly the candidate ZIP?
  evidence FOLDER --zip ZIP --zip-sha256 HASH --runtime-installer MODE --commit COMMIT   do profiles, session.json and candidate agree?

Evidence folder, and nothing else in it:
  session.json
  <host|guest>/<0-before|1-match|1-restart|2-match|2-restart>/<Career.txt|Matches.txt>     (0-before may be empty)

Each line says what it rests on. FILE: computed from the files. CROSS: what a person wrote agrees with the files.
DECLARED: a person wrote it, nothing here can confirm it. It starts no game, reads no log and writes nothing.
The checksums of the saves are not signatures: this cannot tell a real match from files made by hand, a restart from a
second copy, or two PCs from one. Exit code 0 is therefore never "J08 passed"; 1: a check failed; 2: unreadable.
"""
from __future__ import annotations

import argparse
import contextlib
import hashlib
import io
import json
import os
import re
import stat
import sys
import zipfile
import zlib
from datetime import datetime, timedelta
from pathlib import Path, PurePosixPath

from career_file import saved_career
from match_evidence_core import (PROFILE_FILES, ROLES, SAME_END, SECONDS_SLACK, XP_PER_KILL, XP_PER_MATCH, XP_WIN_BONUS,
                                 domination_delta_checks, expected_result, read_profile, stored, sums)
from release.check_release_recipe import HEX40, HEX64, unique_keys
from release.check_windows_zip import audit_entries

STAGES = ("0-before", "1-match", "1-restart", "2-match", "2-restart")
TOPOLOGIES = ("one_pc", "two_pcs_same_network", "two_pcs_two_networks")
WARMUP, WARMUP_SLACK = 8, 1.5  # seconds; the slack is the hand on the stopwatch
STOPWATCH_SLACK = 10
TWO_CLOCKS = 60  # seconds between the clocks of two PCs
WINDOW_SLACK = timedelta(seconds=60)
MATCH_OBSERVED = ("both_connected_before_warmup", "nobody_left_before_result", "same_result_seen_by_both",
                  "host_restarted_and_career_shown", "guest_restarted_and_career_shown")
OBSERVED = ("only_verified_copies_played", "copies_verified_before_match_1", "copies_verified_after_restart_2",
            "no_test_command_or_rule_override")
FILE, CROSS, DECLARED = "FILE", "CROSS", "DECLARED"


class Refused(ValueError):
    """session.json cannot be used. The message never repeats a value."""


def template() -> dict:
    def one_match():
        return {"mode": None, "map": None, "score_red_blue": [None, None], "score_limit": None, "time_limit_seconds": None,
                "ended_by": None, "warmup_seconds": None, "play_seconds": None, "started_utc": None, "left_utc": None,
                "observed": dict.fromkeys(MATCH_OBSERVED, False)}
    return {"schema": 1, "candidate": {"commit": None, "game_zip_sha256": None, "game_version": None}, "topology": None,
            "observed": dict.fromkeys(OBSERVED, False), "matches": [one_match(), one_match()]}


def same_shape(found, model) -> bool:
    """The keys of the template, no more and no less: a free note could hold a connection code or a name."""
    if isinstance(model, dict):
        return isinstance(found, dict) and found.keys() == model.keys() and all(same_shape(found[k], model[k]) for k in model)
    if isinstance(model, list):
        return isinstance(found, list) and len(found) == len(model) and all(map(same_shape, found, model))
    return not isinstance(found, (dict, list))


def utc(value) -> datetime:
    try:
        return datetime.strptime(value, "%Y-%m-%dT%H:%M:%SZ")
    except (TypeError, ValueError):
        raise Refused("a time is not written like 2027-01-31T20:15:00Z") from None


def read_session(file: Path) -> dict:
    if file.stat().st_size > 64 * 1024:
        raise Refused("session exceeds size limit")
    session = json.loads(file.read_text(encoding="utf-8-sig"), object_pairs_hook=unique_keys)
    if not same_shape(session, template()) or type(session["schema"]) is not int or session["schema"] != 1:
        raise Refused("session.json does not have exactly the keys of the template")
    candidate = session["candidate"]
    if not isinstance(candidate["game_version"], str) or not re.fullmatch(r"[A-Za-z0-9_.-]{1,16}", candidate["game_version"]):
        raise Refused("invalid game version")
    if session["topology"] not in TOPOLOGIES:
        raise Refused("unknown topology")
    for m in session["matches"]:
        if m["mode"] not in ("t", "d") or m["ended_by"] not in ("score_limit", "time_limit"):
            raise Refused("mode must be t or d, ended_by score_limit or time_limit")
        if not all(type(v) is int and v >= 0 for v in m["score_red_blue"]) \
                or not all(type(m[k]) is int and m[k] > 0 for k in ("score_limit", "time_limit_seconds")) \
                or not all(type(m[k]) in (int, float) and 0 < m[k] <= 99999 for k in ("warmup_seconds", "play_seconds")):
            raise Refused("a score, a limit or a duration is missing or is not a number")
        if not isinstance(m["map"], str) or not re.fullmatch(r"[A-Za-z0-9_.-]{1,40}", m["map"]):
            raise Refused("invalid map name")
        m["started_utc"], m["left_utc"] = utc(m["started_utc"]), utc(m["left_utc"])
    return session


def fresh(folder: Path) -> bool:
    """A profile that never played: no save, or valid saves that hold nothing."""
    try:
        return folder.is_dir() and not saved_career(folder / "Career.txt") \
            and (not (folder / "Matches.txt").exists() or not stored(folder))
    except (OSError, ValueError):
        return False


def team_delta_checks(before: dict[str, int], after: dict[str, int], row) -> dict[str, bool]:
    """The team counterpart of domination_delta_checks: what one team match alone adds to a career."""
    grown = {k: d for k in before.keys() | after.keys() if (d := after.get(k, 0) - before.get(k, 0))}
    wanted = {**sums([row]), "kills": row.kills, "deaths": row.deaths, "assists": row.assists}
    return {
        "team_counters": {k: grown.get(k, 0) for k in wanted} == wanted,
        "team_xp": grown.get("xp", 0) == XP_PER_KILL * row.kills + XP_PER_MATCH + XP_WIN_BONUS * (row.result == "w"),
        "team_other_modes_unchanged": not any(k.startswith(("dom_", "gungame_")) for k in grown),
    }


def check_match(m: dict, before: dict, after: dict, clocks: int) -> dict[str, tuple[str, bool]]:
    """One match. before / after: (career, rows) of each role, None when unreadable."""
    red, blue = m["score_red_blue"]
    code = 3 if red == blue else 1 if red > blue else 2
    limit, by_score = m["time_limit_seconds"], m["ended_by"] == "score_limit"
    out = {
        "warmup_8_seconds": (DECLARED, abs(m["warmup_seconds"] - WARMUP) <= WARMUP_SLACK),
        # started_utc is noted before the warmup and left_utc after the result.
        # Their own elapsed interval must at least fit the declared stopwatch.
        "session_duration": (DECLARED, (m["left_utc"] - m["started_utc"]).total_seconds()
                             + STOPWATCH_SLACK >= m["warmup_seconds"] + m["play_seconds"]),
        "score_agrees_with_end": (DECLARED, (max(red, blue) >= m["score_limit"]) == by_score),
        **{name: (DECLARED, m["observed"][name] is True) for name in MATCH_OBSERVED},
    }
    new = {}
    for role in ROLES:
        row = None
        if before[role] is not None and after[role] is not None:
            (old_career, old_rows), (career, rows) = before[role], after[role]
            if len(rows) == len(old_rows) + 1 and rows[:-1] == old_rows:
                row = rows[-1]
        new[role] = row
        out[f"{role}_one_new_row"] = (FILE, row is not None)
        if row is None:
            continue
        delta = domination_delta_checks(old_career, career, old_rows, rows) if row.domination \
            else team_delta_checks(old_career, career, row)
        out |= {f"{role}_{name}": (FILE, ok) for name, ok in delta.items()}
        out[f"{role}_role_and_two_humans"] = (FILE, row.hosted == (role == "host") and row.humans == len(ROLES))
        out[f"{role}_mode_and_map"] = (CROSS, (row.mode, row.map) == (m["mode"], m["map"]))
        out[f"{role}_result_follows_score"] = (CROSS, row.result == expected_result(code, row.side))
        out[f"{role}_normal_duration"] = (CROSS, 0 < row.seconds <= limit + SECONDS_SLACK if by_score
                                          else abs(row.seconds - limit) <= SECONDS_SLACK)
        out[f"{role}_stopwatch"] = (CROSS, abs(row.seconds - m["play_seconds"]) <= STOPWATCH_SLACK)
        ended = datetime.strptime(row.ended, "%Y%m%d%H%M%S")
        out[f"{role}_ended_in_session"] = (CROSS, m["started_utc"] - WINDOW_SLACK <= ended <= m["left_utc"] + WINDOW_SLACK)
    one, two = new["host"], new["guest"]
    both = one is not None and two is not None
    out["opposite_sides"] = (FILE, both and {one.side, two.side} == {0, 1})
    out["same_version_and_bots"] = (FILE, both and (one.version, one.bots) == (two.version, two.bots))
    out["same_end"] = (FILE, both and abs((datetime.strptime(one.ended, "%Y%m%d%H%M%S")
                                           - datetime.strptime(two.ended, "%Y%m%d%H%M%S")).total_seconds()) <= clocks)
    return out


def stat_token(info):
    if info.st_ino == 0:
        raise Refused("file identity unavailable")
    return (info.st_mode, info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns)


def same_archive_identity(path_token: tuple, opened_token: tuple, *, windows: bool) -> bool:
    # Windows path metadata and handle metadata can report different ctime for
    # the same unchanged NTFS file. Compare every other identity field across
    # the two views, and compare each complete token to its own later snapshot.
    # The SHA-256 and ZIP parser also read the same opened handle.
    return path_token[:-1] == opened_token[:-1] if windows else path_token == opened_token


def checked_stat(path: Path):
    info = path.lstat()
    if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400):
        raise Refused("linked or reparse path in evidence or copy")
    return info


def tree_snapshot(root: Path) -> dict[str, tuple]:
    """Reject links and case-folded aliases before descending/reading any file."""
    found = {}
    seen = set()
    pending = [root]
    while pending:
        item = pending.pop()
        st = checked_stat(item)
        name = item.relative_to(root).as_posix()
        if name.casefold() in seen:
            raise Refused("ambiguous Windows path in evidence or copy")
        seen.add(name.casefold())
        if stat.S_ISDIR(st.st_mode):
            pending.extend(item.iterdir())
        elif not stat.S_ISREG(st.st_mode):
            raise Refused("non-regular file in evidence or copy")
        found[name] = stat_token(st)
    return found


def tree_files(root: Path) -> set[str]:
    return {name for name, identity in tree_snapshot(root).items() if stat.S_ISREG(identity[0])}


def check(root: Path, session: dict, zip_sha256: str, commit: str) -> dict[str, tuple[str, bool]]:
    """Every check by name: (what it rests on, result). zip_sha256 was computed from the ZIP by the caller."""
    allowed = {"session.json"} | {f"{role}/{stage}/{name}" for role in ROLES for stage in STAGES for name in PROFILE_FILES}
    found = tree_files(root)
    candidate, matches = session["candidate"], session["matches"]
    out = {
        "only_expected_files": (FILE, found <= allowed),
        "session_names_this_zip": (CROSS, candidate["game_zip_sha256"] == zip_sha256),
        "session_names_this_commit": (CROSS, candidate["commit"] == commit),
        "two_maps": (CROSS, matches[0]["map"] != matches[1]["map"]),
        "sessions_in_order": (DECLARED, matches[0]["started_utc"] < matches[0]["left_utc"]
                              <= matches[1]["started_utc"] < matches[1]["left_utc"]),
        **{name: (DECLARED, session["observed"][name] is True) for name in OBSERVED},
    }
    if not found <= allowed:
        return out
    state = {}
    # The readers print full paths, which may hold the name of a Windows account: nothing of theirs is shown.
    with contextlib.redirect_stdout(io.StringIO()):
        for role in ROLES:
            empty = fresh(root / role / STAGES[0])
            out[f"{role}_fresh_profile"] = (FILE, empty)
            state[role, STAGES[0]] = ({}, []) if empty else None
            for stage in STAGES[1:]:
                state[role, stage] = read_profile(root / role / stage)
                out[f"{role}_{stage}_readable"] = (FILE, state[role, stage] is not None)
        clocks = SAME_END if session["topology"] == "one_pc" else TWO_CLOCKS
        for i, m in enumerate(matches, 1):
            before, after, again = ({role: state[role, stage] for role in ROLES} for stage in STAGES[2 * i - 2:2 * i + 1])
            out |= {f"match{i}_{name}": result for name, result in check_match(m, before, after, clocks).items()}
            for role in ROLES:
                out[f"match{i}_{role}_unchanged_by_restart"] = (FILE, after[role] is not None and after[role] == again[role])
    last = [state[role, STAGES[-1]] for role in ROLES]
    versions = {row.version for profile in last if profile for row in profile[1]}
    out["one_game_version"] = (CROSS, all(last) and versions == {candidate["game_version"]})
    return out


def sha256(file: Path) -> str:
    with file.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def same_content(archive: zipfile.ZipFile, info: zipfile.ZipInfo, file: Path) -> bool:
    if not file.is_file() or file.stat().st_size != info.file_size:
        return False
    with archive.open(info) as wanted, file.open("rb") as found:
        while chunk := wanted.read(1 << 20):
            if found.read(len(chunk)) != chunk:
                return False
        return not found.read(1)  # a file appended during comparison is not identical


def require_shipping_archive(archive: zipfile.ZipFile, *, runtime_installer: str):
    entries = archive.infolist()
    # Use the same strict layout rule as release preflight, not a second weaker policy.
    if audit_entries(entries, require_shipping_layout=True, runtime_installer=runtime_installer) or any("\\" in info.orig_filename for info in entries):
        raise Refused("unsafe or unexpected Shipping ZIP layout")


def compare_copy(archive: zipfile.ZipFile, folder: Path) -> dict[str, int]:
    """Compare a copy against the already authenticated open archive handle."""
    names, different = set(), 0
    before = tree_snapshot(folder)
    present = {name.casefold(): name for name, identity in before.items() if stat.S_ISREG(identity[0])}
    for info in archive.infolist():
        if info.is_dir():
            continue
        name = PurePosixPath(info.filename)
        key = name.as_posix().casefold()  # Windows names
        if name.is_absolute() or ".." in name.parts or ":" in info.filename or key in names:
            raise Refused("the ZIP holds an unsafe or repeated name")
        names.add(key)
        different += key not in present or not same_content(archive, info, folder.joinpath(*PurePosixPath(present[key]).parts))
    if tree_snapshot(folder) != before:
        raise Refused("extracted copy changed during verification")
    return {"files": len(names), "different": different, "extra": len(present.keys() - names)}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("template")
    for name in ("copy", "evidence"):
        one = commands.add_parser(name)
        one.add_argument("folder", type=Path)
        one.add_argument("--zip", type=Path, required=True, help="the candidate game ZIP")
        one.add_argument("--zip-sha256", required=True, help="its digest, from the release record and not from this ZIP")
        one.add_argument("--runtime-installer", choices=("bundled", "separate"), required=True,
                         help="explicit delivery mode from the release record; never infer it from the ZIP")
        if name == "evidence":
            one.add_argument("--commit", required=True, help="the 40 characters of the candidate commit")
    args = parser.parse_args(argv)
    if args.command == "template":
        print(json.dumps(template(), indent=2))
        return 0
    if not HEX64.fullmatch(args.zip_sha256):
        parser.error("--zip-sha256 must be 64 lowercase hexadecimal characters")
    if args.command == "evidence" and not HEX40.fullmatch(args.commit):
        parser.error("--commit must be 40 lowercase hexadecimal characters")
    try:
        if not args.folder.is_dir():
            raise Refused("folder not found")
        zip_info = checked_stat(args.zip)
        if not stat.S_ISREG(zip_info.st_mode):
            raise Refused("candidate ZIP is not a regular file")
        zip_identity = stat_token(zip_info)
        # Hash and inspect exactly the same opened file. A path reopened after
        # hashing could otherwise refer to a replacement archive.
        with args.zip.open("rb") as source:
            opened_identity = stat_token(os.fstat(source.fileno()))
            if not same_archive_identity(zip_identity, opened_identity, windows=os.name == "nt"):
                raise Refused("candidate ZIP changed before verification")
            digest = hashlib.file_digest(source, "sha256").hexdigest()
            if digest != args.zip_sha256:
                print("FAIL     FILE     zip_is_the_candidate")
                return 1
            source.seek(0)
            with zipfile.ZipFile(source) as archive:
                require_shipping_archive(archive, runtime_installer=args.runtime_installer)
                if args.command == "copy":
                    count = compare_copy(archive, args.folder)
                else:
                    before = tree_snapshot(args.folder)  # reject links before reading session.json
                    checks = check(args.folder, read_session(args.folder / "session.json"), digest, args.commit)
                    if tree_snapshot(args.folder) != before:
                        raise Refused("evidence changed during verification")
            if stat_token(os.fstat(source.fileno())) != opened_identity or stat_token(checked_stat(args.zip)) != zip_identity:
                raise Refused("candidate ZIP changed during verification")
        print(f"candidate ZIP sha256 {digest}")
        print(f"runtime installer layout: {args.runtime_installer}")
        if args.command == "copy":
            print(", ".join(f"{k}: {v}" for k, v in count.items()))
            good = count["files"] > 0 and not count["different"] and not count["extra"]
            print("IDENTICAL now. This does not say which copy was played." if good else "FAIL: this copy is not the candidate")
            return 0 if good else 1
    except Refused as error:
        print(f"UNREADABLE: {error}", file=sys.stderr)
        return 2
    except (OSError, ValueError, RuntimeError, EOFError, zipfile.BadZipFile, zlib.error) as error:
        print(f"UNREADABLE: {type(error).__name__}", file=sys.stderr)  # no message: it may hold a private path
        return 2
    for name, (basis, ok) in checks.items():
        print(f"{'ok' if ok else 'FAIL':<8} {basis:<8} {name}")
    passed = sum(ok for _, ok in checks.values())
    print(f"{passed}/{len(checks)} checks")
    if passed != len(checks):
        return 1
    print("CONSISTENT. This is not J08: DECLARED lines rest on a person's word, and neither the real matches, nor the "
          "restarts, nor two PCs are proven by these files. The owner decides.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

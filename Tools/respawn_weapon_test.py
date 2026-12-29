#!/usr/bin/env python3
"""Packaged test: a player who comes back after a death always has its weapon in hand (spec 3). Windows, one PC.

A headless listen host and one loopback client. On the host, an enemy kills the client in several lives
(rixe.test.hurt). In every life the client must hold a weapon that is shown, belongs to its pawn and gives its pose
to the arms and to the body: "On Weapon Activated" sets both, with the ammunition display. The other players that
the client sees are held to the same rule, except the arms, which only their owner sees.

A weapon can reach the client before its pawn: that is when the hands stayed empty. It depends on the network, so a run
where it never happened proves nothing about the fix: the verdict is then INCONCLUSIVE (exit code 3), run it again.

The build must contain the test commands (RunUAT ... -ubtargs="-ProjectDefine:RIXE_TEST_AIM=1"). Never publish it.

Example:
  python Tools/respawn_weapon_test.py --build D:/RIXE_Builds/dev-<sha>-aim/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path
from uuid import uuid4

from match_rules_test import CAP_FPS, NULL_RHI
from net_name_test import BAD, MAP, text, wait_for

PLAYER = "Victim1"
LIFE = 4            # seconds between the return and the next hit
GRACE = 1           # reports (one per second) left to the network at the start of a life
HANDS = re.compile(r"Hands: (.+) pawn=(\d+) local=(\d) alive=(\d) weapon=(\S+) owned=(\d) shown=(\d) arms=(\d) body=(\d)")
EARLY = re.compile(r"LogRixeWeapon: .* arrived before its player .*: owner set")
DEATH = re.compile(rf"LogRixeScore: Death of {PLAYER} \(")


def lives(log: str, local: bool) -> dict[str, list[tuple[str, bool]]]:
    """{pawn: [(line, holds its weapon)]} of the reports made while that pawn was alive."""
    found: dict[str, list[tuple[str, bool]]] = {}
    for m in HANDS.finditer(log):
        _, pawn, mine, alive, weapon, owned, shown, arms, body = m.groups()
        if (mine == "1") == local and alive == "1":
            good = weapon != "none" and owned == shown == body == "1" and (arms == "1" or not local)
            found.setdefault(pawn, []).append((m.group(0), good))
    return found


def empty_hands(log: str, local: bool) -> list[str]:
    """First bad report of every life, after the grace."""
    bad = ((line for line, good in reports[GRACE:] if not good) for reports in lives(log, local).values())
    return [line for line in (next(b, None) for b in bad) if line]


def seen_lives(log: str) -> int:
    """Lives of the client that lasted long enough to be judged."""
    return sum(len(reports) > GRACE for reports in lives(log, True).values())


def verdict(ok, early):
    """The last line and the exit code, from the checks and the number of weapons that arrived before their player."""
    if not ok:
        return "FAILED", 1
    if not early:
        return "INCONCLUSIVE: no weapon arrived before its player, run it again", 3
    return "PASSED", 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--deaths", type=int, default=10)
    ap.add_argument("--timeout", type=int, default=240)
    ap.add_argument("--tag", default=f"respawn-{uuid4().hex}", help="Fresh test directory name")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,64}", args.tag) or args.deaths < 1:
        ap.error("invalid --tag or --deaths")
    root = args.build.resolve() / "fps/Saved/Logs" / args.tag
    if root.exists():
        ap.error("choose a fresh --tag to preserve prior results")
    root.mkdir(parents=True)
    paths = {role: root / role / "game.log" for role in ("host", PLAYER)}
    codes = {role: root / role / "Saved/Logs/rixe_code.txt" for role in paths}
    procs: dict[str, subprocess.Popen] = {}
    steps: list[str] = []

    def start(role: str, commands: str) -> None:
        options = f'-UserDir="{(root / role).as_posix()}" -abslog="{paths[role].as_posix()}"'
        procs[role] = subprocess.Popen(f'"{exe}" {MAP} -ExecCmds="{commands}" {NULL_RHI} {CAP_FPS} -nosound -unattended {options}')

    def step(name: str, cond, seconds: int) -> None:
        if not wait_for(cond, seconds, *procs.values()):
            raise RuntimeError(name)

    try:
        for role in paths:
            (root / role).mkdir()
        start("host", f"rixe.test.connecthost 0,rixe.test.rename 1 Host,rixe.test.hurt {PLAYER} {LIFE} 600 {args.deaths}")
        step("the host never created its code", lambda: "Connection code created" in text(paths["host"])
             and codes["host"].is_file(), args.timeout)
        codes[PLAYER].parent.mkdir(parents=True)
        codes[PLAYER].write_bytes(codes["host"].read_bytes())
        start(PLAYER, f"rixe.test.rename 1 {PLAYER[:-1]},rixe.test.connectjoin 4,rixe.test.report 1")
        step(f"{PLAYER} did not die {args.deaths} times",
             lambda: len(DEATH.findall(text(paths["host"]))) >= args.deaths, args.timeout)
        time.sleep(10)      # the last return
    except (RuntimeError, OSError) as exc:
        steps.append(str(exc))
    finally:
        for proc in procs.values():
            if proc.poll() is None:
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
        time.sleep(2)
        for code in codes.values():
            code.unlink(missing_ok=True)

    logs = {role: text(path) for role, path in paths.items()}
    client = logs[PLAYER]
    joined = client[max(client.find("mode=client"), 0):]
    mine, others = empty_hands(joined, True), empty_hands(joined, False)
    early = len(EARLY.findall(joined))
    checks = {
        "every_life_seen": seen_lives(joined) >= args.deaths,
        "weapon_in_hand": not mine,
        "others_hold_theirs": bool(lives(joined, False)) and not others,
        "no_errors": all(log and not BAD.search(log) for log in logs.values()),
    }
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    print(f"  {seen_lives(joined)} lives of the client, {len(lives(joined, False))} of the others; "
          f"weapons that arrived before their player: {early}")
    for line in (mine + others)[:8]:
        print("  empty: " + line[:200])
    for s in steps:
        print("STEP FAILED: " + s)
    word, code = verdict(all(checks.values()) and not steps, early)
    print(word, f"(logs: {root})")
    return code


if __name__ == "__main__":
    raise SystemExit(main())

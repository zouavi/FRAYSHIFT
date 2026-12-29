#!/usr/bin/env python3
"""Packaged test of the kill given by a wounded player who leaves (spec 3, decision of 25 November 2026). Windows, one PC.

A headless listen host and three loopback clients, one after the other. On the host, a living enemy hits each of
them once (rixe.test.hurt, 10 health: nobody dies of it):

  * Quitter1 leaves by itself about 2 s after the hit: that enemy gets a kill and its team a point;
  * Dropper1 is frozen just after the hit (killing it would close the connection at once on one PC), so the host only
    notices when the connection times out (15 s here, 60 s in the game): the silence is not counted in the 5 s, so the enemy still gets both;
  * Late1 leaves about 8 s after the hit: nobody gets anything.

The leaver never gets a death, and at the end the team scores are exactly the credited deaths plus the two quits.
The build must contain the test commands (RunUAT ... -ubtargs="-ProjectDefine:RIXE_TEST_AIM=1"). Never publish it.

Example:
  python Tools/net_quit_credit_test.py --build D:/RIXE_Builds/dev-<sha>-aim/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path
from uuid import uuid4

from match_rules_test import BOARD, CAP_FPS, LOG_EVERY, ROW, NULL_RHI
from net_conditions_test import TIMEOUT_INI, suspend
from net_name_test import BAD, MAP, REPORT, text, wait_for

TIMEOUT = 15        # seconds before a silent connection is dropped
QUITTER, DROPPER, LATE = "Quitter1", "Dropper1", "Late1"
HIT_AFTER = 6       # seconds after the player's pawn, seen by the host
LEAVE_AFTER = {QUITTER: 2, LATE: 8}     # seconds after the hit, seen by the player
HURT = re.compile(r"rixe\.test\.hurt (\S+): \d+ from (\S+) \(team (\d)\)")
QUIT = re.compile(r"Quit of (\S+) credited to (\S+) \(hit (-?[\d.]+) s before, silent for (-?[\d.]+) s\)\.")
DEATH = re.compile(r"LogRixeScore: Death of (\S+) \(team (-?\d+)\) by (\S+) \(team (-?\d+)\): outcome (\d+)\.")
CREDITED = ("0", "1")       # EnemyKill, LastEnemyKill


def boards(host: str) -> list[tuple[int, tuple[int, int], dict[str, tuple[int, int]]]]:
    """(place in the log, (red, blue), {name: (kills, deaths)}) of every scoreboard line of the host."""
    return [(m.start(), (int(m.group(2)), int(m.group(3))),
             {name: (int(k), int(d)) for _, name, k, d in ROW.findall(m.group(4))})
            for m in BOARD.finditer(host) if m.group(1) == "host"]


def quit_of(host: str, name: str) -> re.Match | None:
    """The only credited quit of that player, given to the enemy who hit it last, within the 5 s."""
    hits = [m for m in HURT.finditer(host) if m.group(1) == name]
    quits = [m for m in QUIT.finditer(host) if m.group(1) == name]
    if len(hits) != 1 or len(quits) != 1 or quits[0].start() < hits[0].end():
        return None
    ok = quits[0].group(2) == hits[0].group(2) and 0.0 <= float(quits[0].group(3)) <= 5.0
    return quits[0] if ok else None


def kill_given(host: str, name: str) -> bool:
    """The enemy's kills rise by one on the scoreboard, besides those of the deaths logged in between."""
    left = quit_of(host, name)
    if not left:
        return False
    enemy, all_boards = left.group(2), boards(host)
    before = [b for b in all_boards if b[0] < left.start() and enemy in b[2]]
    after = [b for b in all_boards if b[0] > left.end() and enemy in b[2]]
    if not before or not after:
        return False
    between = host[before[-1][0]:after[0][0]]
    others = sum(1 for m in DEATH.finditer(between) if m.group(3) == enemy and m.group(5) == "0")
    return after[0][2][enemy][0] == before[-1][2][enemy][0] + 1 + others


def no_death(host: str, name: str) -> bool:
    """The player was on the scoreboard and never had a death."""
    rows = [b[2][name] for b in boards(host) if name in b[2]]
    return bool(rows) and all(deaths == 0 for _, deaths in rows)


def team_points(host: str) -> bool:
    """Last scores of the host = credited deaths of the other team + credited quits."""
    all_boards = boards(host)
    if not all_boards:
        return False
    place, score, _ = all_boards[-1]
    expected = [0, 0]
    for m in DEATH.finditer(host[:place]):
        if m.group(5) in CREDITED and m.group(2) in ("0", "1"):
            expected[1 - int(m.group(2))] += 1
    teams = {m.group(1): int(m.group(3)) for m in HURT.finditer(host)}
    for m in QUIT.finditer(host[:place]):
        if teams.get(m.group(1)) not in (0, 1):
            return False
        expected[teams[m.group(1)]] += 1
    print(f"score {score}, expected {tuple(expected)}")
    return score == tuple(expected)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=240)
    ap.add_argument("--tag", default=f"quit-{uuid4().hex}", help="Fresh test directory name")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,64}", args.tag):
        ap.error("invalid --tag")
    root = args.build.resolve() / "fps/Saved/Logs" / args.tag
    if root.exists():
        ap.error("choose a fresh --tag to preserve prior results")
    root.mkdir(parents=True)
    roles = ("host", QUITTER, DROPPER, LATE)
    paths = {role: root / role / "game.log" for role in roles}
    codes = {role: root / role / "Saved/Logs/rixe_code.txt" for role in roles}
    quiet = f"{NULL_RHI} {CAP_FPS} {TIMEOUT_INI.format(TIMEOUT)} -nosound -unattended {LOG_EVERY}"
    procs: dict[str, subprocess.Popen] = {}
    steps: list[str] = []

    def start(role: str, commands: str, invitation: bytes | None = None) -> None:
        (root / role).mkdir()
        if invitation is not None:
            codes[role].parent.mkdir(parents=True)
            codes[role].write_bytes(invitation)
        options = f'-UserDir="{(root / role).as_posix()}" -abslog="{paths[role].as_posix()}"'
        procs[role] = subprocess.Popen(f'"{exe}" {MAP} -ExecCmds="{commands}" {quiet} {options}')

    def close(role: str) -> None:
        if procs[role].poll() is None:
            subprocess.run(["taskkill", "/PID", str(procs[role].pid), "/T", "/F"], capture_output=True)

    def step(name: str, cond, *alive: str, seconds: int | None = None) -> None:
        if not wait_for(cond, seconds or args.timeout, *(procs[r] for r in alive)):
            raise RuntimeError(name)

    def host_log() -> str:
        return text(paths["host"])

    def players() -> int:
        found = REPORT.findall(host_log())
        return int(found[-1][0]) if found else 0

    try:
        start("host", "rixe.test.connecthost 0,rixe.test.report 2,"
              + ",".join(f"rixe.test.hurt {name} {HIT_AFTER}" for name in (QUITTER, DROPPER, LATE)))
        step("the host never created its code", lambda: "Connection code created" in host_log()
             and codes["host"].is_file(), "host")
        invitation = codes["host"].read_bytes()
        for name in (QUITTER, DROPPER, LATE):
            leave = f",rixe.test.leavehurt {LEAVE_AFTER[name]}" if name in LEAVE_AFTER else ""
            start(name, f"rixe.test.rename 1 {name[:-1]},rixe.test.connectjoin 4{leave}", invitation)
            step(f"{name} was never hit", lambda: any(m.group(1) == name for m in HURT.finditer(host_log())), "host", name)
            if name == DROPPER and not suspend(procs[name].pid):
                raise RuntimeError(f"{name} could not be frozen")
            step(f"{name} never left", lambda: players() == 1, "host", seconds=TIMEOUT + 60)
            time.sleep(4)       # scoreboards after the exit
            close(name)
    except (RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        steps.append(str(exc))
    finally:
        for role in procs:
            close(role)
        time.sleep(2)
        for code in codes.values():
            code.unlink(missing_ok=True)

    logs = {role: text(path) for role, path in paths.items()}
    host = logs["host"]
    dropped = quit_of(host, DROPPER)
    checks = {
        "quit_gives_kill": kill_given(host, QUITTER),
        "drop_gives_kill": kill_given(host, DROPPER),
        "drop_was_silent": bool(dropped) and float(dropped.group(4)) >= TIMEOUT - 3,
        "late_quit_gives_nothing": any(m.group(1) == LATE for m in HURT.finditer(host)) and f"Quit of {LATE} " not in host,
        "no_death_for_leavers": all(no_death(host, name) for name in (QUITTER, DROPPER, LATE)),
        "team_points": team_points(host),
        "one_match": "ProcessServerTravel" not in host,
        "no_errors": all(log and not BAD.search(log) for log in logs.values()),
    }
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    for line in re.findall(r"(?:rixe\.test\.hurt \S+: |Quit of ).*", host):
        print(f"  host: {line.strip()[:160]}")
    for s in steps:
        print("STEP FAILED: " + s)
    ok = all(checks.values()) and not steps
    print("PASSED" if ok else "FAILED", f"(logs: {root})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

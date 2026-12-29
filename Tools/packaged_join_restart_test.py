#!/usr/bin/env python3
"""Packaged test of a player who joins just before a match restart (issue 296, Windows, one PC).

The host restarts the match a chosen time after each login it accepts (rixe.test.restartonjoin); one client joins again
and again. So the race of a login accepted for a match that is about to end happens on purpose, many times per run.

For every join, the report tells:
  * race: the host sent the player who had just joined to the next match ("sent to another level");
  * orphan: the client got a new controller while the old one had not begun play ("was replaced by ... before");
  * old_hud: widgets the old controller had built, because it had begun play ("was built for a controller replaced");
  * pawn and HUD: what the last report of that join shows, compared with the control joins, which have no restart.

The verdict is INCONCLUSIVE (exit 3) when fewer than --min-orphans joins had the orphan controller, or fewer than
--min-old-huds an old HUD: a run in which the race did not happen proves nothing. --keep turns the correction off, on the same package.

It only proves loopback behaviour on one machine. Needs a package with the test commands (never a published one).

Example:
  python Tools/packaged_join_restart_test.py --build D:/RIXE_Builds/dev-<sha>-aim/Windows --logs D:/logs/run1
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from dataclasses import dataclass, field
from pathlib import Path

from match_rules_test import CAP_FPS, OVERRIDE, NULL_RHI_ARGS
from packaged_late_join_test import MAPS, NET_ERRORS, SCRIPT_ERRORS, count, stop, text, wait_for

LOGIN = re.compile(r"rixe\.test\.restartonjoin: login (\d+), restart after (-?[\d.]+) s")
SENT_AWAY = "Client joined but was sent to another level"
WELCOME = "Welcomed by server"
ORPHAN = re.compile(r"Controller (\S+) was replaced by (\S+) before it began play: (removed|kept)\.")
OLD_HUD = re.compile(r"Widget (\S+) was built for a controller replaced by (\S+): (removed|kept)\.")
CONTROLLER = re.compile(r"Controller: (\S+) player=([01]) play=([01]) pawn=([01]) widgets=(\d+)")
REPORT = re.compile(r"Report: world=(\d+) mode=client map=(\S+) time=\d+ pawn=(\S+) team=(-?\d+) widgets\[([^\]]*)\]")
# The network profile of Tools/net_conditions_test.py: a longer round trip keeps the old controller longer.
BAD_NETWORK = "-PktEmulationProfile=Bad"
# A negative delay is a control: a join without a restart.
DELAYS = [-1.0, 0.1, 0.3, 0.5, 0.7, 0.9, 0.1, 0.2, 0.3, -1.0]


@dataclass
class Join:
    delay: float
    race: bool = False
    orphans: int = 0
    old_huds: int = 0
    errors: list[str] = field(default_factory=list)
    net_errors: list[str] = field(default_factory=list)
    pawn: bool = False
    controllers: int = 0
    widgets: frozenset[str] = frozenset()


def host_joins(log: str) -> list[Join]:
    """One entry per login the host accepted, with its delay and whether the player was sent to the next match."""
    joins: list[Join] = []
    for line in log.splitlines():
        if m := LOGIN.search(line):
            joins.append(Join(float(m.group(2))))
        elif SENT_AWAY in line and joins:
            joins[-1].race = True
    return joins


def client_parts(log: str) -> list[list[str]]:
    """The client's log cut at each welcome of the host; what comes before the first one is left out."""
    parts: list[list[str]] = []
    for line in log.splitlines():
        if WELCOME in line:
            parts.append([])
        elif parts:
            parts[-1].append(line)
    return parts


def read_client(join: Join, lines: list[str]) -> None:
    """Fills in what the client saw during one join. The state is the one of its last report."""
    controllers = 0
    for line in lines:
        if ORPHAN.search(line):
            join.orphans += 1
        elif OLD_HUD.search(line):
            join.old_huds += 1
        elif CONTROLLER.search(line):
            controllers += 1
        elif m := REPORT.search(line):
            join.pawn = m.group(3) != "none"
            join.widgets = frozenset(m.group(5).split())
            join.controllers, controllers = controllers, 0
        if SCRIPT_ERRORS.search(line):
            join.errors.append(line)
        if NET_ERRORS.search(line):
            join.net_errors.append(line)


def judge(joins: list[Join], expected: int, min_orphans: int, min_old_huds: int = 0) -> tuple[str, list[str]]:
    """PASSED, FAILED or INCONCLUSIVE, with the reasons."""
    controls = [j for j in joins if j.delay < 0]
    why = []
    if len(joins) != expected:
        why.append(f"{len(joins)} joins instead of {expected}")
    if not controls or not all(j.pawn and j.widgets for j in controls):
        why.append("no complete control join (a character and a HUD without a restart)")
    # A widget that only one control has is a passing one (a message, a death screen).
    hud = frozenset.intersection(*(j.widgets for j in controls)) if controls else frozenset()
    for number, join in enumerate(joins, 1):
        if not join.pawn:
            why.append(f"join {number}: no character at the end")
        if hud - join.widgets:
            why.append(f"join {number}: HUD without {' '.join(sorted(hud - join.widgets))}, "
                       f"it has {' '.join(sorted(join.widgets - hud)) or 'nothing else'}")
        if join.controllers != 1:
            why.append(f"join {number}: {join.controllers} controllers at the end")
        if join.errors:
            why.append(f"join {number}: {len(join.errors)} script errors")
        if join.net_errors:
            why.append(f"join {number}: {len(join.net_errors)} network errors")
    if why:
        return "FAILED", why
    orphans = sum(1 for j in joins if j.orphans)
    if orphans < min_orphans:
        return "INCONCLUSIVE", [f"the race left an unplayed controller in {orphans} joins, {min_orphans} wanted"]
    old_huds = sum(1 for j in joins if j.old_huds)
    if old_huds < min_old_huds:
        return "INCONCLUSIVE", [f"the race left an old HUD in {old_huds} joins, {min_old_huds} wanted"]
    return "PASSED", []


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder with the test commands")
    ap.add_argument("--logs", required=True, type=Path, help="New folder for the logs and the players' data")
    ap.add_argument("--map", choices=MAPS, default="arena")
    ap.add_argument("--keep", action="store_true", help="Correction off (rixe.net.DropUnplayedController=0)")
    ap.add_argument("--good-network", action="store_true", help="No emulated bad network")
    ap.add_argument("--delays", type=float, nargs="+", default=DELAYS, help="Restart S s after each login (negative: none)")
    ap.add_argument("--stay", type=int, default=20, help="Seconds between two joins")
    ap.add_argument("--min-orphans", type=int, default=1)
    ap.add_argument("--min-old-huds", type=int, default=0)
    ap.add_argument("--timeout", type=int, default=240)
    args = ap.parse_args()

    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    tasks = subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True)
    if tasks.returncode or b"fps.exe" in tasks.stdout.lower():
        print("FAILED: another fps.exe is running, or tasklist failed", file=sys.stderr)
        return 2
    args.logs.mkdir(parents=True, exist_ok=False)
    logs = args.logs.resolve()
    network = [] if args.good_network else [BAD_NETWORK]

    def start(role: str, where: str, commands: list[str], *more: str) -> tuple[subprocess.Popen, Path]:
        log = logs / f"{role}.log"
        user = logs / f"{role}_user"
        user.mkdir()
        return subprocess.Popen([str(exe), "fps", where, *NULL_RHI_ARGS, CAP_FPS, "-nosound", "-unattended", *network, *more,
                                 f"-ExecCmds={','.join(commands)}", f"-UserDir={user.as_posix()}",
                                 f"-abslog={log.as_posix()}"]), log

    # A long match: the only restarts are the ones asked for.
    host, host_log = start("host", f"{MAPS[args.map]}?listen",
                           ["rixe.test.report 5", "rixe.test.restartonjoin " + " ".join(f"{d:g}" for d in args.delays)],
                           OVERRIDE.format("ScoreLimit", 1000), OVERRIDE.format("TimeLimit", 3600))
    client = client_log = None
    steps: list[str] = []
    try:
        if not wait_for(lambda: count(host_log, r"listening on port 7777") >= 1, args.timeout, host):
            steps.append("host never listened")
        else:
            time.sleep(10)
            again = [f"rixe.test.after {args.stay * n} open 127.0.0.1" for n in range(1, len(args.delays))]
            client, client_log = start("client", "127.0.0.1", ["rixe.test.report 2", *again],
                                       f"-ini:Engine:[ConsoleVariables]:rixe.net.DropUnplayedController={0 if args.keep else 1}")
            if not wait_for(lambda: count(client_log, WELCOME) >= len(args.delays),
                            args.timeout + args.stay * len(args.delays), host, client):
                steps.append("not every join was welcomed, or a game exited")
            time.sleep(args.stay)
    finally:
        # What happens while the games are being stopped is not part of the test.
        host_text, client_text = text(host_log), text(client_log) if client_log else ""
        for role, proc in (("client", client), ("host", host)):
            if proc is not None:
                stop(proc, role, steps)

    joins = host_joins(host_text)
    parts = client_parts(client_text)
    if len(parts) != len(joins):
        steps.append(f"{len(parts)} welcomes for {len(joins)} logins")
    for join, lines in zip(joins, parts):
        read_client(join, lines)
    for number, j in enumerate(joins, 1):
        print(f"join {number}: delay={j.delay:g} race={int(j.race)} orphans={j.orphans} old_hud={j.old_huds} errors={len(j.errors)} "
              f"pawn={int(j.pawn)} controllers={j.controllers} widgets={len(j.widgets)}")
    host_bad = [ln for ln in host_text.splitlines() if SCRIPT_ERRORS.search(ln)]
    verdict, why = judge(joins, len(args.delays), args.min_orphans, args.min_old_huds)
    why += steps + ([f"{len(host_bad)} script errors on the host"] if host_bad else [])
    if steps or host_bad:
        verdict = "FAILED"
    for line in ([e for j in joins for e in j.errors] + host_bad)[:8]:
        print("  " + line[:220])
    for reason in why:
        print("  - " + reason)
    print(f"correction={'off' if args.keep else 'on'} races={sum(j.race for j in joins)} "
          f"orphan_joins={sum(1 for j in joins if j.orphans)} "
          f"old_hud_joins={sum(1 for j in joins if j.old_huds)} error_joins={sum(1 for j in joins if j.errors)}")
    print(verdict, f"(logs: {logs})")
    return {"PASSED": 0, "FAILED": 1, "INCONCLUSIVE": 3}[verdict]


if __name__ == "__main__":
    raise SystemExit(main())

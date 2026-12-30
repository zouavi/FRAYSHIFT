#!/usr/bin/env python3
"""Team pings test (spec 46.1): who gets them, and the server's own limit, in a packaged Development build (Windows).

A host and two players on one PC. Each one asks for its own kind of ping all the time, through the command that skips
the limit of the player's own machine (`rixe.test.ping`):

  host "Host": help, every 3 s; player "Ann": regroup, every 3 s; player "Flood": defend, 10 times a second.

  * a player who shares the team of the sender shows the ping, a player of the other team never does;
  * the server lets at most 4 pings of one player through in 10 s, at least 0.5 s apart, whatever the machine asks.

The game chooses the teams: when all three are on one side, nothing shows that enemies are left out, and the verdict is
INCONCLUSIVE (exit code 3): run it again. One PC says nothing about a real network.

Example:
  python Tools/net_pings_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
import time
from datetime import datetime
from pathlib import Path

from match_rules_test import CAP_FPS, MAP, wait_for, NULL_RHI_ARGS
from net_name_test import BAD, REPORT

KINDS = {"Host": 4, "Ann": 5, "Flood": 6}
NEW_KINDS = {"Host": 7, "Ann": 8, "Flood": 9}
ASKS = {"Host": "3 400", "Ann": "3 400", "Flood": "0.1 1000"}
SHOWN = re.compile(r"^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3})\].*LogRixeRadar: Ping (\d+) shown", re.M)
STAMP = re.compile(r"^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3})\].*?(Report: players=.*)$", re.M)
WINDOW, MOST, GAP = 10.0, 4, 0.5
LATE = 0.25         # a ping waits for a frame of the server and of the player: the times of a log are that much apart
LOOK = 30.0         # seconds watched once everybody is in the match


def text(path: Path) -> str:
    if path.is_file():
        return path.read_text(encoding="utf-8", errors="replace")
    f = path.parent / path.stem / "Saved" / "Logs" / "fps.log"
    return f.read_text(encoding="utf-8", errors="replace") if f.is_file() else ""


def when(stamp: str) -> float:
    return datetime.strptime(stamp, "%Y.%m.%d-%H.%M.%S:%f").timestamp()


def pings(log: str, kind: int, since: float = 0.0) -> list[float]:
    """When a player's screen showed the pings of one kind."""
    return [when(t) for t, k in SHOWN.findall(log) if int(k) == kind and when(t) >= since]


def host_name(host: str) -> str:
    """The name of the host, alone in its first report: rixe.test.rename only works for a player who joined."""
    alone = re.search(r"Report: players=1 \[([^\s\[]+?):", host)
    return alone.group(1) if alone else ""


def teams(report: str, host: str) -> dict[str, int]:
    """The team of each player with a pawn, by the name used by the test."""
    found = {}
    for name, team in re.findall(r"([^\s\[]+?):pawn:team(-?\d+)", report):
        wanted = "Host" if name == host else next((k for k in ("Ann", "Flood") if name.startswith(k)), "")
        if wanted and int(team) >= 0:
            found[wanted] = int(team)
    return found


def last_teams(host: str) -> dict[str, int]:
    """The teams in the latest report of the host."""
    reports = STAMP.findall(host)
    return teams(reports[-1][1], host_name(host)) if reports else {}


def together(host: str) -> list[tuple[float, dict[str, int]]]:
    """Every report of the host that has the three players and their teams."""
    name = host_name(host)
    seen = [(when(t), teams(r, name)) for t, r in STAMP.findall(host) if REPORT.search(r)]
    return [(t, sides) for t, sides in seen if len(sides) == len(KINDS)]


def too_many(times: list[float]) -> bool:
    """More pings than the server's limit allows, with some room for the time of a frame."""
    close = any(b - a < GAP - LATE for a, b in zip(times, times[1:]))
    return close or any(b - a < WINDOW - LATE for a, b in zip(times, times[MOST:]))


def check(logs: dict[str, str]) -> dict[str, bool]:
    reports = together(logs["Host"])
    if not reports or any(sides != reports[0][1] for _, sides in reports):
        return {"three_players_in_steady_teams": False}
    since, sides = reports[0]
    since += 1.0        # what was sent before the last player had a team is not judged
    mates = [(a, b) for a in KINDS for b in KINDS if a != b and sides[a] == sides[b]]
    enemies = [(a, b) for a in KINDS for b in KINDS if a != b and sides[a] != sides[b]]
    flood = pings(logs["Flood"], KINDS["Flood"], since)
    return {
        "three_players_in_steady_teams": True,
        "own_pings_shown": all(pings(logs[a], KINDS[a], since) for a in KINDS),
        "team_mates_get_them": all(pings(logs[b], KINDS[a], since) for a, b in mates),
        "enemies_never_get_them": not any(pings(logs[b], KINDS[a], since) for a, b in enemies),
        "flood_limited": len(flood) > MOST and not too_many(flood),
        "no_errors": all(log and not BAD.search(log) for log in logs.values()),
        "both_sides_played": bool(enemies),
    }


def verdict(checks: dict[str, bool]) -> tuple[str, int]:
    wrong = {name for name, ok in checks.items() if not ok}
    if not wrong:
        return "PASSED", 0
    if wrong == {"both_sides_played"}:
        return "INCONCLUSIVE: the three players were in one team, run it again", 3
    return "FAILED", 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", type=Path, required=True, help="Packaged Windows Development folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=180, help="Seconds allowed for each step (default 180)")
    ap.add_argument("--port", type=int, default=7794, help="Host port (default 7794)")
    ap.add_argument("--new-messages", action="store_true", help="Test reloading, well played and thanks instead")
    args = ap.parse_args()
    if args.new_messages:
        KINDS.update(NEW_KINDS)
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    parent = args.build.resolve() / "fps" / "Saved" / "Logs"
    parent.mkdir(parents=True, exist_ok=True)
    root = Path(tempfile.mkdtemp(prefix="pings_", dir=parent))
    paths = {name: root / f"{name}.log" for name in KINDS}
    running: list[subprocess.Popen] = []
    steps: list[str] = []

    def start(name: str, place: str, *more: str) -> None:
        (root / name).mkdir()
        rename = "" if name == "Host" else f"rixe.test.rename 1 {name},"
        commands = f"{rename}rixe.test.report 2,rixe.test.ping {KINDS[name]} {ASKS[name]}"
        running.append(subprocess.Popen([str(exe), "fps", place, *more, CAP_FPS, *NULL_RHI_ARGS, "-nosound", "-unattended",
                                         "-nosteam", f"-abslog={paths[name]}", f"-UserDir={root / name}",
                                         f"-ExecCmds={commands}"]))

    try:
        start("Host", f"{MAP}?listen", f"-port={args.port}")
        if not wait_for(lambda: "Host" in last_teams(text(paths["Host"])), args.timeout, *running):
            steps.append("the host never had a team")
        else:
            for name in ("Ann", "Flood"):
                start(name, f"127.0.0.1:{args.port}")
                if not wait_for(lambda: name in last_teams(text(paths["Host"])), args.timeout, *running):
                    steps.append(f"{name} never joined")
                    break
            else:
                if not wait_for(lambda: bool(together(text(paths["Host"]))), args.timeout, *running):
                    steps.append("the three players never had a pawn at the same time")
                time.sleep(LOOK)
    finally:
        for game in running:
            if game.poll() is None:
                subprocess.run(["taskkill", "/PID", str(game.pid), "/T", "/F"], capture_output=True)
                game.wait(30)
    logs = {name: text(path) for name, path in paths.items()}
    found = together(logs["Host"])
    if found:
        since = found[0][0] + 1.0
        print(f"  teams: {found[0][1]}")
        for name in KINDS:
            print(f"  {name} showed " + ", ".join(f"{len(pings(logs[name], KINDS[a], since))} of {a}" for a in KINDS))
    checks = check(logs)
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    for s in steps:
        print("STEP FAILED: " + s)
    said, code = ("FAILED", 1) if steps else verdict(checks)
    print(said, f"(logs: {root})")
    return code


if __name__ == "__main__":
    sys.exit(main())

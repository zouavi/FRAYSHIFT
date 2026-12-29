#!/usr/bin/env python3
"""Gun Game through the private lobby, in a packaged Development build. Windows, one PC, loopback only.

The host starts from the home screen, picks Gun Game on Depot and creates the private lobby (rixe.test.lobby).
Two guests join with the code. The three players get ready, play ROUNDS matches and come back to the same lobby
each time. The host then goes home and plays a team match, without restarting the game.

  --win    the players shoot and every Gun Game must be won with the last weapon. Needs a private build made with
           RIXE_TEST_AIM=1; never publish such a build.

Each process uses a fresh user directory. The logs can hold connection options: keep them local.

Example:
  python Tools/net_lobby_gungame_test.py --build D:/RIXE_Builds/dev-<sha>/Windows --time-limit 40
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path
from uuid import uuid4

from match_rules_test import BAD, CAP_FPS, GUN_DEATH, GUN_ON, GUN_OVER, GUN_RULES, LOG_EVERY, OVERRIDE, RULES, ladder, text, wait_for, NULL_RHI

ROLES = ("host", "guest1", "guest2")
IN_LOBBY = re.compile(r"rixe\.test\.lobby: in lobby, gungame (\d), map (\S+)")
LAUNCH = re.compile(r"rixe\.test\.lobby: launch (\d+), gungame (\d), (\d+) members")
HOME = re.compile(r"rixe\.test\.lobby: home, creating (\S+)")
WELCOME = "Welcomed by server"
DEPOT = "/Game/Rixe/Maps/Lvl_RixeDepot"


def won_with_last_weapon(host: str, rounds: int, last: str) -> bool:
    """Every Gun Game ended on a kill with the last weapon, never on time."""
    results = GUN_OVER.findall(host)
    kills = [m for line in host.splitlines() if line.endswith(", match over.") and (m := GUN_DEATH.search(line))]
    return (len(results) == len(kills) == rounds and "Gun Game time up:" not in host
            and all(k.group(3) == last and r == f"{k.group(2)} wins" for k, r in zip(kills, results)))


def until_the_host_leaves(log: str) -> str:
    """The guest log without the disconnection expected once the host goes home from the last lobby."""
    last = max((found.end() for found in IN_LOBBY.finditer(log)), default=0)
    return log[:last] + re.split(r"Host closed|NetworkFailure", log[last:])[0]


def evaluate(logs: dict[str, str], rounds: int, win: bool = False) -> dict[str, bool]:
    host, guests = logs["host"], [logs[r] for r in ROLES[1:]]
    # Leaving the lobby closes the host's server: what the guests log after that is expected.
    before, left, after = host.partition(f"rixe.test.lobby: {rounds} matches done, going home")
    launches = LAUNCH.findall(before)
    lobbies = [IN_LOBBY.findall(g) for g in guests]
    checks = {
        "home_asks_for_gun_game": HOME.findall(before) == [DEPOT + "?GunGame"],
        "launched_with_everyone": launches == [(str(i + 1), "1", "3") for i in range(rounds)],
        "gun_game_every_match": len(GUN_RULES.findall(before)) == rounds and not RULES.search(before)
                                and GUN_ON.findall(before) == [str(len(ladder()))] * rounds,
        "every_match_ended": len(GUN_OVER.findall(before)) == rounds,
        "guests_see_the_mode": all(seen == [("1", DEPOT)] * (rounds + 1) for seen in lobbies),
        "one_connection_each": before.count("Join succeeded") >= 2 and all(g.count(WELCOME) == 1 for g in guests),
        "back_home": bool(left) and HOME.findall(after) == [DEPOT],
        "team_match_after": LAUNCH.findall(after) == [(str(rounds + 1), "0", "1")] and bool(RULES.search(after))
                            and not GUN_ON.search(after),
        "no_errors": not BAD.search(before) and not BAD.search(after)
                     and all(g and not BAD.search(until_the_host_leaves(g)) for g in guests),
    }
    if win:
        checks["won_with_the_last_weapon"] = won_with_last_weapon(before, rounds, ladder()[-1])
    return checks


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--rounds", type=int, default=2)
    ap.add_argument("--time-limit", type=int, default=40, help="Seconds of each match")
    ap.add_argument("--timeout", type=int, default=240, help="Seconds allowed for each step")
    ap.add_argument("--win", action="store_true")
    ap.add_argument("--windowed", action="store_true", help="Render the host in a window")
    ap.add_argument("--exec", default="", help="More console commands for the host, comma separated")
    ap.add_argument("--tag", default=f"lobbygun-{uuid4().hex[:8]}", help="Fresh test directory name")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    root = args.build.resolve() / "fps/Saved/Logs" / args.tag
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,64}", args.tag) or root.exists():
        ap.error("choose a fresh --tag of letters, digits, - or _")
    paths = {role: root / role / "game.log" for role in ROLES}
    codes = {role: root / role / "Saved/Logs/rixe_code.txt" for role in ROLES}
    procs: dict[str, subprocess.Popen] = {}
    steps: list[str] = []
    aim = ",rixe.test.aim 1500" if args.win else ""

    def start(role: str, commands: str) -> None:
        user = root / role
        codes[role].parent.mkdir(parents=True)
        if role != "host":
            codes[role].write_bytes(codes["host"].read_bytes())
        view = "-windowed -ResX=960 -ResY=600 -WinX=40 -WinY=40" if args.windowed and role == "host" else NULL_RHI
        procs[role] = subprocess.Popen(
            f'"{exe}" -ExecCmds="{commands}{aim}" {view} {CAP_FPS} -nosound -unattended {LOG_EVERY} '
            f'{OVERRIDE.format("TimeLimit", args.time_limit)} {OVERRIDE.format("ScoreLimit", 1000)} '
            f'-UserDir="{user.as_posix()}" -abslog="{paths[role].as_posix()}"')

    def host_has(pattern: re.Pattern, number: int, seconds: float, what: str, *roles: str) -> None:
        if not wait_for(lambda: len(pattern.findall(text(paths["host"]))) >= number, seconds, *(procs[r] for r in roles)):
            raise RuntimeError(what)

    try:
        start("host", f"rixe.test.lobby host 1 3 {args.rounds}" + (f",{args.exec}" if args.exec else ""))
        if not wait_for(lambda: codes["host"].is_file(), args.timeout, procs["host"]):
            raise RuntimeError("the host never opened its lobby")
        for role in ROLES[1:]:
            start(role, "rixe.test.connectjoin 2,rixe.test.lobby guest")
        for number in range(1, args.rounds + 1):
            host_has(LAUNCH, number, args.timeout, f"match {number} was never launched", *ROLES)
            host_has(GUN_OVER, number, args.time_limit + args.timeout, f"match {number} never ended", *ROLES)
        host_has(LAUNCH, args.rounds + 1, args.timeout, "no match after going home", "host")
        host_has(RULES, 1, args.timeout, "the last match has no team rules", "host")
        time.sleep(5)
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
    checks = evaluate(logs, args.rounds, args.win)
    for name, ok in checks.items():
        print(f"{name}={ok}")
    for line in re.findall(r"rixe\.test\.lobby: .*|Gun Game over: .*|Match rules: .*", logs["host"]):
        print("  " + line.strip())
    for role, log in logs.items():
        for bad in [line for line in log.splitlines() if BAD.search(line)][:5]:
            print(f"  {role}: {bad[:200]}")
    for step in steps:
        print("STEP FAILED: " + step)
    ok = all(checks.values()) and not steps
    print("PASSED" if ok else "FAILED", f"(logs: {root})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

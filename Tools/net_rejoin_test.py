#!/usr/bin/env python3
"""Packaged rejoin test: a player who loses the connection comes back alone, to the same place. Windows, one PC.

A listen host opens a private game (rixe.test.connecthost, 127.0.0.1) and two clients join with its code:

  * "drop": it shoots until it has a kill or a death (rixe.test.aim), then its process is frozen for longer than the
    host's time-out, then resumed. The host keeps the place, the client notices the loss, retries by itself and must
    get the same name, team and score back;
  * "kick": the host kicks it. No place may be kept. Its game only sees a lost connection, so it may try once: the host
    refuses its code and it must stop there;
  * then the host itself is frozen, so that an attempt stays without an answer: "drop" must not take it for a return and
    must come back once the host answers; "move", a third client, hosts its own game during that attempt and must keep it;
  * at the end the host is closed: the first client retries, then gives up by itself when the time is over.

The time-outs and the retry time are shortened on the command line (Development builds only). One PC and the
loopback address: this proves neither a second machine nor Internet. The logs can contain travel options, so keep
them local. Only the test's own copies of rixe_code.txt are removed.

The build must be made with -ubtargs="-ProjectDefine:RIXE_TEST_AIM=1": bots leave an idle player alone, so without
it the score stays at 0/0 and nothing would be proven. Never publish such a build.

Example:
  python Tools/net_rejoin_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path
from uuid import uuid4

from match_rules_test import CAP_FPS, LOG_EVERY, last_board, NULL_RHI
from net_conditions_test import TIMEOUT_INI, suspend
from net_name_test import BAD, MAP, REPORT, text, wait_for

TIMEOUT = 15        # seconds before a silent connection is dropped
FREEZE = TIMEOUT + 10
RETRY_FOR = 90      # seconds a client keeps trying (and a host keeps a place)
KICKED = "Kicked1"
DROPPED = re.compile(r"Rejoin: (\S+) dropped out \(team (-?\d+), (\d+)/(\d+)\), place kept for (\d+) s\.")
BACK = re.compile(r"Rejoin: (\S+) is back after (\d+) s \((same|new) match, (team -?\d+ kept|team balanced), (\d+)/(\d+)\)\.")
MOVED = "Rejoin: stopped, the player opened another map."
LOST = "Rejoin: connection lost, trying to come back."
RETURNED = re.compile(r"Rejoin: back in the match after (\d+) attempts\.")
GAVE_UP = re.compile(r"Rejoin: given up after (\d+) attempts\.")
MODE = re.compile(r"Report: world=\d+ mode=(\w+) ")


def came_back(host: str, client: str) -> bool:
    """The first dropout of the host log came back in the same match with its name, team and score."""
    gone, back = DROPPED.search(host), BACK.search(host)
    if not gone or not back or back.start() < gone.end():
        return False
    name, team, kills, deaths, _ = gone.groups()
    if (back.group(1), back.group(3), back.group(4)) != (name, "same", f"team {team} kept"):
        return False
    if (back.group(5), back.group(6)) != (kills, deaths) or (kills, deaths) == ("0", "0"):
        return False    # a score of 0/0 would prove nothing
    lost, returned = client.find(LOST), RETURNED.search(client)
    if lost < 0 or not returned or returned.start() < lost or int(returned.group(1)) < 1:
        return False
    # The scoreboards of both sides show the player with at least the kept score. The client's boards end with that stay:
    # once the connection is lost again it logs empty ones.
    stay = client[returned.end():].split(LOST)[0]
    for log, side in ((host[back.end():], "host"), (stay, "client")):
        board = last_board(log, side)
        rows = [r for r in board[2] if r[1] == name] if board else []
        if len(rows) != 1 or int(rows[0][2]) < int(kills) or int(rows[0][3]) < int(deaths):
            return False
    return True


def remote_scored(host: str) -> bool:
    """The host's last scoreboard shows a remote player with a kill or a death (the host's own row ends with "local")."""
    boards = re.findall(r"Scoreboard \(host, [^)]*\):(.*)", host)
    rows = re.findall(r"\[[RBF] \S+ K(\d+) D(\d+)\]", boards[-1]) if boards else []
    return any(row != ("0", "0") for row in rows)


def kick_is_final(host: str, client: str) -> bool:
    """A kicked player keeps no place; its game may try once, is refused and stops."""
    if f"Removed {KICKED}." not in host or f"Rejoin: {KICKED} " in host or RETURNED.search(client):
        return False
    if "Rejoin: " not in client:
        return True
    end = GAVE_UP.search(client)
    return (bool(end) and int(end.group(1)) == 1 and client.count(LOST) == 1 and client.count("Rejoin: attempt ") == 1
            and "Rejoin: " not in client[end.end():])


def gave_up(client: str) -> bool:
    """After the last return, the closed host starts a new series that ends by itself."""
    returns = list(RETURNED.finditer(client))
    if not returns:
        return False
    after = client[returns[-1].end():]
    end = GAVE_UP.search(after)
    return bool(end) and 0 <= after.find(LOST) < end.start() and int(end.group(1)) >= 1


def last_series(client: str) -> str:
    """The log since the last lost connection, empty without one."""
    lost = client.rfind(LOST)
    return client[lost:] if lost >= 0 else ""


def is_trying(client: str) -> bool:
    return "Rejoin: attempt " in last_series(client)


def waited_for_answer(frozen: str, client: str) -> bool:
    """While the host was frozen the attempt was not taken for a return; the client came back afterwards."""
    if not client.startswith(frozen) or not is_trying(frozen) or RETURNED.search(last_series(frozen)):
        return False
    return bool(RETURNED.search(client[len(frozen):]))


def kept_hosting(client: str) -> bool:
    """The player who hosted during an attempt still hosts at the end, and never tried again."""
    series = last_series(client)
    start = series.find(MOVED)
    if start < 0 or not is_trying(series[:start]) or "Rejoin: " in series[start + len(MOVED):]:
        return False
    modes = MODE.findall(series[start:])
    return len(modes) >= 10 and set(modes) == {"host"}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=300)
    ap.add_argument("--tag", default=f"rejoin-{uuid4().hex}", help="Fresh test directory name")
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
    paths = {role: root / role / "game.log" for role in ("host", "drop", "kick", "move")}
    codes = {role: root / role / "Saved/Logs/rixe_code.txt" for role in paths}
    settings = " ".join(f"-ini:Game:[/Script/fps.RixeRejoinSettings]:{key}={RETRY_FOR}"
                        for key in ("GraceSeconds", "GunGameGraceSeconds"))
    quiet = f"{NULL_RHI} {CAP_FPS} {TIMEOUT_INI.format(TIMEOUT)} {settings} -nosound -unattended {LOG_EVERY}"
    procs: dict[str, subprocess.Popen] = {}
    steps: list[str] = []
    frozen = ""

    def start(role: str, arguments: str, invitation: bytes | None = None) -> None:
        user = root / role
        user.mkdir()
        if invitation is not None:
            codes[role].parent.mkdir(parents=True)
            codes[role].write_bytes(invitation)
        options = f'-UserDir="{user.as_posix()}" -abslog="{paths[role].as_posix()}"'
        procs[role] = subprocess.Popen(f'"{exe}" {arguments} {quiet} {options}')

    def step(name: str, cond, *roles: str, seconds: int | None = None) -> None:
        if not wait_for(cond, seconds or args.timeout, *(procs[r] for r in roles)):
            raise RuntimeError(name)

    def players() -> int:
        found = REPORT.findall(text(paths["host"]))
        return int(found[-1][0]) if found else 0

    def client_score() -> bool:
        return remote_scored(text(paths["host"]))

    try:
        start("host", f'{MAP} -ExecCmds="rixe.test.connecthost 0,rixe.test.report 2,'
                      f'rixe.test.whenplayer {KICKED} /kick {KICKED}"')
        step("the host never created its code", lambda: "Connection code created" in text(paths["host"])
             and codes["host"].is_file(), "host")
        invitation = codes["host"].read_bytes()
        start("drop", f'{MAP} -ExecCmds="rixe.test.connectjoin 4,rixe.test.aim"', invitation)
        step("the first client never joined", lambda: players() == 2, "host", "drop")
        step("the first client never scored nor died", client_score, "host", "drop")
        if not suspend(procs["drop"].pid):
            raise RuntimeError("the client could not be frozen")
        try:
            step("the host kept no place", lambda: DROPPED.search(text(paths["host"])), "host", "drop",
                 seconds=FREEZE + 60)
            time.sleep(FREEZE - TIMEOUT)
        finally:
            suspend(procs["drop"].pid, resume=True)
        step("the client did not come back", lambda: BACK.search(text(paths["host"]))
             and RETURNED.search(text(paths["drop"])), "host", "drop")
        time.sleep(10)      # scoreboards of both sides
        start("kick", f'{MAP} -ExecCmds="rixe.test.rename 1 Kicked,rixe.test.connectjoin 4"', invitation)
        step("the second client was not kicked", lambda: f"Removed {KICKED}." in text(paths["host"]), "host", "drop", "kick")
        time.sleep(TIMEOUT + 15)    # long enough for a wrong retry
        if procs["kick"].poll() is not None or players() != 2:
            raise RuntimeError("the kicked client came back or closed")
        subprocess.run(["taskkill", "/PID", str(procs.pop("kick").pid), "/T", "/F"], capture_output=True)
        start("move", f'{MAP} -ExecCmds="rixe.test.rename 1 Mover,rixe.test.connectjoin 4,rixe.test.report 2,'
                      f'rixe.test.whenretry open {MAP}?listen"', invitation)
        step("the third client never joined", lambda: players() == 3, "host", "drop", "move")
        time.sleep(5)
        if not suspend(procs["host"].pid):
            raise RuntimeError("the host could not be frozen")
        try:
            step("no attempt while the host was frozen", lambda: all(text(paths[r]).count(LOST) == n
                 and is_trying(text(paths[r])) for r, n in (("drop", 2), ("move", 1))), "host", "drop", "move",
                 seconds=TIMEOUT + 60)
            time.sleep(5)       # the attempt is still without an answer: several checks of the client
            frozen = text(paths["drop"])
        finally:
            suspend(procs["host"].pid, resume=True)
        step("the client did not come back to the unfrozen host",
             lambda: waited_for_answer(frozen, text(paths["drop"])), "host", "drop", "move")
        step("the third client does not host", lambda: MOVED in text(paths["move"]), "move", seconds=60)
        time.sleep(10)
        subprocess.run(["taskkill", "/PID", str(procs["host"].pid), "/T", "/F"], capture_output=True)
        step("the client never gave up", lambda: gave_up(text(paths["drop"])), "drop")
    except (RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        steps.append(str(exc))
    finally:
        for proc in procs.values():
            if proc.poll() is None:
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
        time.sleep(2)
        for code in codes.values():
            code.unlink(missing_ok=True)

    logs = {role: text(path) for role, path in paths.items()}
    checks = {
        "came_back_same_place": came_back(logs["host"], logs["drop"]),
        "kick_is_final": kick_is_final(logs["host"], logs["kick"]),
        "waited_for_answer": waited_for_answer(frozen, logs["drop"]),
        "kept_hosting": kept_hosting(logs["move"]),
        "gave_up_alone": gave_up(logs["drop"]),
        "no_errors": all(log and not BAD.search(log) for log in logs.values()),
    }
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    for role, log in logs.items():
        for line in re.findall(r"Rejoin: .*", log)[:20]:
            print(f"  {role}: {line.strip()[:160]}")
    for s in steps:
        print("STEP FAILED: " + s)
    ok = all(checks.values()) and not steps
    print("PASSED" if ok else "FAILED", f"(logs: {root})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

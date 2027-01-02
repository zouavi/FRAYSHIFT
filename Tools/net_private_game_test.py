#!/usr/bin/env python3
"""Packaged private-game test: once the host has made a connection code, an address alone is refused. Windows, one PC.

A listen host creates a connection code for 127.0.0.1 (rixe.test.connecthost), then three loopback clients try to join:

  * the first one only knows the address: the host refuses it and it never gets a player;
  * the second one uses the code: it joins under a temporary name;
  * the third uses the same code after revocation: it is refused and the existing guest stays.

It also checks that the match clock starts, and that no log holds an error. The connection code is a test value
for the loopback address. Each process uses a fresh user directory. The private test logs can contain
travel options, so keep them local. Only the test's own copies of rixe_code.txt are removed.

Example:
  python Tools/net_private_game_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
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
from net_name_test import BAD, MAP, PLAYER, REPORT, text, wait_for

REFUSED = "Connection code refused: RIXE_CODE_REQUIRED"
REVOKE = "rixe.test.connecthost: code revoked"
DENIED = "Connection code refused: RIXE_CODE_REVOKED"
WELCOME = "Welcomed by server"
NAMES = {"host": "LocalHostOnly", "code": "LocalGuestOnly"}


def private_profiles(root: Path, logs: dict[str, str]) -> bool:
    """Require the seeded profiles to be loaded and absent from every other process's log."""
    for role, name in NAMES.items():
        local_id = text(root / role / "Saved/RixeLocal/Profile.txt").strip().lstrip("\ufeff")
        if not re.fullmatch(r"[a-fA-F0-9]{32}", local_id) or f"Votre pseudonyme : {name}" not in logs[role]:
            return False
        for peer, log in logs.items():
            if peer != role and (name.casefold() in log.casefold() or local_id.lower() in log.lower()):
                return False
    return True


def retained_aliases(host: str, guest: str) -> bool:
    before, _, after = host.partition(REVOKE)
    if DENIED not in after:
        return False
    reports = REPORT.findall(before)
    later = REPORT.findall(after.partition(DENIED)[2])
    if not reports or not later:
        return False
    names = set(PLAYER.findall(reports[-1][1]))
    if reports[-1][0] != "2" or len(names) != 2 or not all(re.fullmatch(r"Joueur-?\d+(?:_\d+)?", n) for n in names):
        return False
    for log, side in ((after.partition(DENIED)[2], "host"), (guest, "client")):
        board = last_board(log, side)
        if not board or len(board[2]) != 2 or {row[1] for row in board[2]} != names:
            return False
    return all(n == "2" and set(PLAYER.findall(rows)) == names for n, rows in later)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=240)
    ap.add_argument("--tag", default=f"private-{uuid4().hex}", help="Fresh test directory name")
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
    roles = ("host", "address", "code", "revoked")
    paths = {role: root / role / "game.log" for role in roles}
    host_log = paths["host"]
    codes = {role: root / role / "Saved/Logs/rixe_code.txt" for role in ("host", "code", "revoked")}
    quiet = f"{NULL_RHI} {CAP_FPS} -nosound -unattended -language=fr {LOG_EVERY}"

    def most_players() -> int:
        return max((int(m.group(1)) for m in REPORT.finditer(text(host_log))), default=0)

    procs: list[subprocess.Popen] = []
    steps: list[str] = []
    players_after_refusal = -1

    def start(role: str, arguments: str, invitation: bytes | None = None) -> None:
        user = root / role
        user.mkdir()
        if role in NAMES:
            profile = user / "Saved/RixeLocal"
            profile.mkdir(parents=True)
            (profile / "Pseudonym.txt").write_text(NAMES[role], encoding="utf-8")
        if invitation is not None:
            codes[role].parent.mkdir(parents=True)
            codes[role].write_bytes(invitation)
        options = f'-UserDir="{user.as_posix()}" -abslog="{paths[role].as_posix()}"'
        procs.append(subprocess.Popen(f'"{exe}" {arguments} {quiet} {options}'))

    try:
        start("host", f'{MAP} -ExecCmds="rixe.test.connecthost 75,rixe.test.report 2,rixe.test.chat 4 /profil pseudo"')
        if not wait_for(lambda: "Connection code created" in text(host_log) and codes["host"].is_file(),
                        args.timeout, *procs):
            raise RuntimeError("the host never created its code")
        start("address", "127.0.0.1")
        if not wait_for(lambda: REFUSED in text(host_log), args.timeout, *procs):
            raise RuntimeError("the client without a code was not refused")
        time.sleep(10)
        players_after_refusal = most_players()
        address = procs[-1]
        if address.poll() is not None:
            raise RuntimeError("the address-only client exited after refusal")
        address.terminate()
        address.wait(timeout=10)
        procs.pop()
        invitation = codes["host"].read_bytes()
        start("code", f'{MAP} -ExecCmds="rixe.test.chat 1 /profil pseudo,rixe.test.connectjoin 4"', invitation)
        if not wait_for(lambda: most_players() >= 2, args.timeout, *procs):
            raise RuntimeError("the client with the code never joined")
        if not wait_for(lambda: REVOKE in text(host_log), args.timeout, *procs):
            raise RuntimeError("the host did not revoke the code")
        start("revoked", f'{MAP} -ExecCmds="rixe.test.connectjoin 2"', invitation)
        if not wait_for(lambda: DENIED in text(host_log), args.timeout, *procs):
            raise RuntimeError("the revoked code was not refused")
        time.sleep(8)
        if any(proc.poll() is not None for proc in procs):
            raise RuntimeError("a process exited before the final player report")
    except (RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        steps.append(str(exc))
    finally:
        for proc in reversed(procs):
            if proc.poll() is None:
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
        time.sleep(2)
        for code in codes.values():
            code.unlink(missing_ok=True)

    logs = {role: text(path) for role, path in paths.items()}
    h = logs["host"]
    checks = {
        "address_alone_refused": REFUSED in h and players_after_refusal == 1 and WELCOME not in logs["address"],
        "code_accepted": most_players() == 2 and logs["code"].count(WELCOME) == 1,
        "revoked_refused": DENIED in h and "rixe.test.connectjoin: joining" in logs["revoked"]
                           and WELCOME not in logs["revoked"],
        "aliases_retained": retained_aliases(h, logs["code"]),
        "private_profiles": private_profiles(root, logs),
        "clock_started": "Match clock started" in h,
        "no_errors": all(log and not BAD.search(log) for log in logs.values()),
    }
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    for line in re.findall(r"Match clock started.*", h):
        print(line.strip())
    for s in steps:
        print("STEP FAILED: " + s)
    ok = all(checks.values()) and not steps
    print("PASSED" if ok else "FAILED", f"(logs: {root})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

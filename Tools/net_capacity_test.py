#!/usr/bin/env python3
"""Packaged player-cap test (Windows, one PC, loopback).

The human seat limit is the engine's AGameSession::MaxPlayers, set in
Config/DefaultGame.ini (6v6 = 12, DECISIONS_ONLINE_MODES_2026-12-03.md).
Starting 13 game processes on one PC is not practical, so the test lowers the
cap on the host only with an -ini override and checks the mechanism:

  1. a listen host starts with MaxPlayers=--cap (default 2; the host is a player);
  2. --cap - 1 clients join one after the other and must be welcomed;
  3. one more client joins and must be refused with "Server full", while the
     host and the admitted clients keep running, and is shown "Partie complète" (start page or chat box);
  4. without the override (--default-run), --clients clients all join, to show
     the shipped cap is not lower than that.

Bots do not log in and never use a seat. It does not test EOS, separate
machines or the private-code seat count. Run it with no other fps.exe open.

Example:
  python Tools/net_capacity_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path

from match_rules_test import CAP_FPS, NULL_RHI_ARGS

MAP = "/Game/Variant_Shooter/Lvl_ArenaShooter"
LIGHT = [*NULL_RHI_ARGS, CAP_FPS, "-nosound", "-unattended"]
MATCH_FULL_MESSAGE = r"Network error shown to the player: (?:Partie complète : il n'y a plus de place\.|Match full\.|对局已满。)(?=[ \t]*\r?\n|[ \t]*$)"


def text(path: Path) -> str:
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def count(path: Path, pattern: str) -> int:
    return len(re.findall(pattern, text(path)))


def kill(proc: subprocess.Popen | None) -> None:
    if proc is not None and proc.poll() is None:
        subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)


def wait_for(cond, seconds: float, *alive: subprocess.Popen) -> bool:
    deadline = time.time() + seconds
    while not cond():
        if time.time() > deadline or any(p.poll() is not None for p in alive):
            return False
        time.sleep(2)
    return True


def run(exe: Path, logs: Path, tag: str, cap: int | None, clients: int, expect_refused: bool, timeout: int,
        port: int) -> list[str]:
    host_log = logs / f"{tag}_host.log"
    c_logs = [logs / f"{tag}_client{i}.log" for i in range(1, clients + 1)]
    for old in (host_log, *c_logs):
        old.unlink(missing_ok=True)
    override = [f"-ini:Game:[/Script/Engine.GameSession]:MaxPlayers={cap}"] if cap else []
    host = subprocess.Popen([str(exe), "fps", f"{MAP}?listen", f"-port={port}", *LIGHT, *override, f"-log={host_log.name}"])
    procs: list[subprocess.Popen] = []
    fails: list[str] = []
    try:
        if not wait_for(lambda: count(host_log, f"listening on port {port}") >= 1, timeout, host):
            return ["host never listened"]
        for i, log in enumerate(c_logs, 1):
            procs.append(subprocess.Popen([str(exe), "fps", f"127.0.0.1:{port}", *LIGHT, f"-log={log.name}"]))
            last = expect_refused and i == len(c_logs)
            if last:
                if not wait_for(lambda: count(log, r"Server full") >= 1, timeout, host):
                    fails.append(f"client {i} was not refused with 'Server full'")
                if count(log, r"Welcomed by server"):
                    fails.append(f"client {i} was welcomed past the cap")
                if not wait_for(lambda: count(log, MATCH_FULL_MESSAGE) >= 1, 30, host):
                    fails.append(f"client {i} was not shown the 'match full' message")
            elif not wait_for(lambda: count(log, r"Welcomed by server") >= 1, timeout, host, procs[-1]):
                fails.append(f"client {i} was not welcomed")
                break
        time.sleep(10)
        if host.poll() is not None:
            fails.append("host exited")
        for i, p in enumerate(procs[: len(c_logs) - (1 if expect_refused else 0)], 1):
            if p.poll() is not None:
                fails.append(f"admitted client {i} exited")
        refused = count(host_log, r"Server full")
        print(f"[{tag}] cap={cap or 'config'} clients={clients} welcomed="
              f"{sum(1 for l in c_logs if count(l, r'Welcomed by server'))} host_refusals={refused}")
    finally:
        for p in (*procs, host):
            kill(p)
        time.sleep(3)
    return fails


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--cap", type=int, default=2, help="Lowered MaxPlayers for the refusal run (host included)")
    ap.add_argument("--clients", type=int, default=3, help="Clients for the run with the shipped cap")
    ap.add_argument("--timeout", type=int, default=180)
    ap.add_argument("--port", type=int, default=7791, help="Host port (default 7791)")
    ap.add_argument("--tag", default="cap")
    args = ap.parse_args()

    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    logs = args.build / "fps" / "Saved" / "Logs"

    fails = run(exe, logs, f"{args.tag}_low", args.cap, args.cap, True, args.timeout, args.port)
    fails += run(exe, logs, f"{args.tag}_cfg", None, args.clients, False, args.timeout, args.port)
    for f in fails:
        print(f"STEP FAILED: {f}")
    print("FAILED" if fails else "PASSED", f"(logs: {logs})")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())

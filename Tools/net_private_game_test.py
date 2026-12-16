#!/usr/bin/env python3
"""Packaged private-game test: once the host has made a connection code, an address alone is refused. Windows, one PC.

A listen host creates a connection code for 127.0.0.1 (rixe.test.connecthost), then two loopback clients try to join:

  * the first one only knows the address: the host refuses it and it never gets a player;
  * the second one uses the code: it joins, and the host reports two players.

It also checks that the match clock starts, and that no log holds an error. The connection code is a test value
for the loopback address; the host's test command writes it to Saved/Logs/rixe_code.txt and it is never printed.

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

from net_name_test import BAD, MAP, REPORT, text, wait_for

REFUSED = "Connection code refused: RIXE_CODE_REQUIRED"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=240)
    ap.add_argument("--tag", default="private")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if "fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True, text=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    logs = args.build / "fps" / "Saved" / "Logs"
    host_log, address_log, code_log = (logs / f"{args.tag}_{n}.log" for n in ("host", "address", "code"))
    for old in (host_log, address_log, code_log):
        old.unlink(missing_ok=True)
    quiet = "-nullrhi -nosound -unattended"

    def most_players() -> int:
        return max((int(m.group(1)) for m in REPORT.finditer(text(host_log))), default=0)

    procs: list[subprocess.Popen] = []
    steps: list[str] = []
    players_after_refusal = -1

    def start(arguments: str, log: Path) -> None:
        procs.append(subprocess.Popen(f'"{exe}" {arguments} {quiet} -log={log.name}'))

    try:
        start(f'{MAP} -ExecCmds="rixe.test.connecthost,rixe.test.report 2"', host_log)
        if not wait_for(lambda: "Connection code created" in text(host_log), args.timeout, *procs):
            raise RuntimeError("the host never created its code")
        start("127.0.0.1", address_log)
        if not wait_for(lambda: REFUSED in text(host_log), args.timeout, *procs):
            raise RuntimeError("the client without a code was not refused")
        time.sleep(10)
        players_after_refusal = most_players()
        start(f'{MAP} -ExecCmds="rixe.test.connectjoin 2"', code_log)
        if not wait_for(lambda: most_players() >= 2, args.timeout, *procs):
            raise RuntimeError("the client with the code never joined")
        time.sleep(15)
    except RuntimeError as exc:
        steps.append(str(exc))
    finally:
        for proc in reversed(procs):
            if proc.poll() is None:
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
        time.sleep(2)
        (logs / "rixe_code.txt").unlink(missing_ok=True)

    h = text(host_log)
    checks = {
        "address_alone_refused": REFUSED in h and players_after_refusal == 1,
        "code_accepted": most_players() == 2,
        "clock_started": "Match clock started" in h,
        "no_errors": not any(BAD.search(t) for t in (h, text(address_log), text(code_log))),
    }
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    for line in re.findall(r"Match clock started.*", h):
        print(line.strip())
    for s in steps:
        print("STEP FAILED: " + s)
    ok = all(checks.values()) and not steps
    print("PASSED" if ok else "FAILED", f"(logs: {host_log}, {address_log}, {code_log})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

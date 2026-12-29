#!/usr/bin/env python3
"""Packaged player-name rules test (audit L12: the server no longer trusts a client's name). Windows, one PC.

A listen host and three loopback clients, each asking for names with setname once in the match (the login ?Name=
is replaced by the online subsystem's own nickname, so setname is the path that carries a chosen name):

  * clients A and B ask for the same hostile name (':', the chat line marker, an invisible Hangul filler,
    longer than 20 characters);
  * client C asks for 12 short names, one per second.

Checks (log based, from the host's player report):
  * A and B end up as exactly the cleaned 20-character name and its 18-character prefix plus "_2";
  * no name ever holds ':', the marker, the filler or more than 20 characters, and no two players share a name;
  * C gets its first renames only: the last accepted one is number 4 or 5 (5 per minute, the nickname applied at
    launch may use one) and the host logs the refusal;
  * no Blueprint runtime error, Accessed None, ensure or crash.

Example:
  python Tools/net_name_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path

from match_rules_test import CAP_FPS, NULL_RHI

MAP = "/Game/Variant_Shooter/Lvl_ArenaShooter"
FORBIDDEN = (":", "\u00a6", "\u3164")
# The test command appends a counter, which falls after the 20th character and is clipped away.
HOSTILE = "Ev:il\u00a6Long\u3164_name_abcdefghij"
CLEANED = "Ev_il_Long_name_abcd"
SECOND = "Ev_il_Long_name_ab_2"
REPORT = re.compile(r"Report: players=(\d+) \[(.*)\]")
PLAYER = re.compile(r"(\S+?):(?:pawn|nopawn):team-?\d+")
BAD = re.compile(r"Blueprint Runtime Error|Accessed None|Fatal error|Unhandled Exception|Ensure condition failed")


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""


def wait_for(cond, seconds: float, *alive: subprocess.Popen) -> bool:
    deadline = time.time() + seconds
    while not cond():
        if time.time() > deadline or any(p.poll() is not None for p in alive):
            return False
        time.sleep(2)
    return True


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=240)
    ap.add_argument("--tag", default="names")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    logs = args.build / "fps" / "Saved" / "Logs"
    host_log, a_log, b_log, c_log = (logs / f"{args.tag}_{n}.log" for n in ("host", "clientA", "clientB", "clientC"))
    for old in (host_log, a_log, b_log, c_log):
        old.unlink(missing_ok=True)
    quiet = f"{NULL_RHI} {CAP_FPS} -nosound -unattended"

    def client(log: Path, rename: str) -> subprocess.Popen:
        return subprocess.Popen(f'"{exe}" 127.0.0.1 {quiet} -ExecCmds="rixe.test.rename {rename}" -log={log.name}')

    procs: list[subprocess.Popen] = []
    steps: list[str] = []
    try:
        host = subprocess.Popen(f'"{exe}" {MAP}?listen {quiet} -ExecCmds="rixe.test.report 2" -log={host_log.name}')
        procs.append(host)
        if not wait_for(lambda: "listening on port 7777" in text(host_log), args.timeout, host):
            raise RuntimeError("host never listened")
        for log, rename, done in ((a_log, f"1 {HOSTILE}", "request 1 sent"), (b_log, f"1 {HOSTILE}", "request 1 sent"),
                                  (c_log, "12 Rn", "request 12 sent")):
            procs.append(client(log, rename))
            if not wait_for(lambda: "rename: " + done in text(log), args.timeout, *procs):
                raise RuntimeError(f"{log.name}: the renames were not sent")
        time.sleep(6)
    except RuntimeError as exc:
        steps.append(str(exc))
    finally:
        for proc in reversed(procs):
            if proc.poll() is None:
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
        time.sleep(2)

    h = text(host_log)
    reports = [PLAYER.findall(m.group(2)) for m in REPORT.finditer(h) if m.group(1) == "4"]
    names = {n for r in (PLAYER.findall(m.group(2)) for m in REPORT.finditer(h)) for n in r}
    last = reports[-1] if reports else []
    short = [int(n[2:]) for n in names if re.fullmatch(r"Rn\d+", n)]
    print(f"names seen: {sorted(names)}".encode("ascii", "backslashreplace").decode())
    print(f"last report: {last}".encode("ascii", "backslashreplace").decode())
    checks = {
        "four_players_reported": len(last) == 4,
        "hostile_name_cleaned": CLEANED in last,
        "same_name_made_unique": SECOND in last,
        "no_forbidden_character": bool(names) and not any(c in n for n in names for c in FORBIDDEN),
        "at_most_20": bool(names) and all(len(n) <= 20 for n in names),
        "always_unique": bool(reports) and all(len({n.lower() for n in r}) == len(r) for r in reports),
        "rate_limit_5_per_minute": bool(short) and max(short) in (4, 5) and f"Rn{max(short)}" in last,
        "refusal_logged": "name change refused" in h,
        "no_errors": not any(BAD.search(t) for t in (h, text(a_log), text(b_log), text(c_log))),
    }
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    for s in steps:
        print("STEP FAILED: " + s)
    ok = all(checks.values()) and not steps
    print("PASSED" if ok else "FAILED", f"(logs: {host_log}, {a_log}, {b_log}, {c_log})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

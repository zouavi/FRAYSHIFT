#!/usr/bin/env python3
"""Server moderation test (kick, ban, moderator, kept bans). Windows, one PC, editor binary (compiled editor module).

A listen host and loopback clients (at most three processes at once: a removed client is closed). Every client has
the address 127.0.0.1, which the ban uses:
  * client B (Bob1) joins and the host makes him a moderator;
  * client A (Alice1) joins and the host kicks her: pawn gone, no pawn left without a controller, Bob stays;
  * client E (Eve1) joins and Bob, the moderator, kicks her from his own game;
  * client C (Carl1) joins and is banned for 7 days: removed the same way;
  * client D joins from the banned address and is removed at login, Bob still stays;
  * the host is restarted and client F is still refused (the ban is on disk, in <logs>/moderation_admin).

Example:
  python Tools/net_moderation_test.py --editor D:/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe
"""
from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAP = "/Game/Variant_Shooter/Lvl_ArenaShooter"
PORT = 7792
REPORT = re.compile(r"Report: players=(\d+) \[(.*)\]")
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


def last_names(log: Path) -> set[str]:
    reports = REPORT.findall(text(log))
    return {entry.split(":")[0] for entry in reports[-1][1].split()} if reports else set()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--editor", required=True, type=Path, help="Path of UnrealEditor.exe")
    ap.add_argument("--timeout", type=int, default=300, help="Seconds allowed for each step")
    ap.add_argument("--logs", type=Path, default=ROOT / "Saved" / "Logs", help="Folder for the five log files")
    args = ap.parse_args()
    if not args.editor.is_file():
        print(f"FAILED: {args.editor} not found", file=sys.stderr)
        return 2
    logs = args.logs.resolve()
    logs.mkdir(parents=True, exist_ok=True)
    names = ("host", "A", "B", "C", "D", "E", "host2", "F")
    log = {n: logs / f"moderation_{n}.log" for n in names}
    admin = logs / "moderation_admin"
    shutil.rmtree(admin, ignore_errors=True)
    for old in log.values():
        old.unlink(missing_ok=True)
    procs: list[subprocess.Popen] = []

    def launch(name: str, target: str, cmds: str) -> subprocess.Popen:
        line = (f'"{args.editor}" "{ROOT / "fps.uproject"}" {target} -game -nullrhi -nosound -unattended '
                f'-nosteam -port={PORT} -ExecCmds="{cmds}" -abslog="{log[name]}" -RixeAdminDir="{admin}"')
        procs.append(subprocess.Popen(line))
        return procs[-1]

    def client(name: str, player: str, extra: str = "") -> subprocess.Popen:
        return launch(name, f"127.0.0.1:{PORT}", f"rixe.test.rename 1 {player}{extra}")

    def close(proc: subprocess.Popen) -> None:
        if proc.poll() is None:
            subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)

    steps: list[str] = []

    def step(label: str, cond, *alive: subprocess.Popen) -> None:
        if not wait_for(cond, args.timeout, *alive):
            raise RuntimeError(label)
        print("ok: " + label, flush=True)

    bystander = None
    first_report: set[str] = set()
    bystander_alive = False
    try:
        host = launch("host", f"{MAP}?listen",
                      "rixe.test.report 2, rixe.test.whenplayer Alice1 /kick Alice1, "
                      "rixe.test.whenplayer Carl1 /ban Carl1 7j, rixe.test.whenplayer Bob1 /modo Bob1")
        step("host listening", lambda: f"listening on port {PORT}" in text(log["host"]), host)
        bystander = client("B", "Bob", ", rixe.test.modkick Eve1")
        step("Bob joined", lambda: "Bob1" in last_names(log["host"]), host)
        alice = client("A", "Alice")
        step("Alice kicked", lambda: "whenplayer Alice1: pawn " in text(log["host"]), host)
        close(alice)
        eve = client("E", "Eve")
        step("Eve kicked by the moderator", lambda: "Removed Eve1." in text(log["host"]), host)
        close(eve)
        carl = client("C", "Carl")
        step("Carl banned", lambda: "whenplayer Carl1: pawn " in text(log["host"]), host)
        close(carl)
        dana = client("D", "Dana")
        step("banned address refused", lambda: "Removed a player from a banned address" in text(log["host"]), host)
        time.sleep(10)
        first_report = last_names(log["host"])
        bystander_alive = bystander.poll() is None
        for proc in (dana, bystander, host):
            close(proc)
        time.sleep(5)
        host2 = launch("host2", f"{MAP}?listen", "rixe.test.report 2, rixe.bans")
        step("host restarted", lambda: f"listening on port {PORT}" in text(log["host2"]), host2)
        client("F", "Finn")
        step("ban kept after a restart",
             lambda: "Removed a player from a banned address" in text(log["host2"]), host2)
    except RuntimeError as exc:
        steps.append(str(exc))
    finally:
        for proc in reversed(procs):
            close(proc)
        time.sleep(2)

    h = text(log["host"])
    final = first_report or last_names(log["host"])
    print(f"last report: {sorted(final)}".encode("ascii", "backslashreplace").decode())
    for line in (h + text(log["B"]) + text(log["host2"])).splitlines():
        if "rixe.test.whenplayer" in line or "LogRixeModeration" in line:
            print(line.encode("ascii", "backslashreplace").decode())
    checks = {
        "kick_pawn_gone": "whenplayer Alice1: pawn gone, uncontrolled=0" in h,
        "ban_pawn_gone": "whenplayer Carl1: pawn gone, uncontrolled=0" in h,
        "moderator_kick": "Removed Eve1." in h and "rixe.test.modkick Eve1: " in text(log["B"]),
        "kicked_and_banned_absent": bool(final) and not final & {"Alice1", "Carl1", "Dana1", "Eve1"} and len(final) == 2,
        "bystander_stays": "Bob1" in final and bystander_alive,
        "ban_kept_after_restart": "Removed a player from a banned address" in text(log["host2"]) and "Carl1 (" in text(log["host2"]),
        "no_errors": not any(BAD.search(text(p)) for p in log.values()),
    }
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    for s in steps:
        print("STEP FAILED: " + s)
    ok = all(checks.values()) and not steps
    print("PASSED" if ok else "FAILED", f"(logs: {logs}/moderation_*.log)")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

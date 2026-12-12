#!/usr/bin/env python3
"""Server moderation test (kick and ban). Windows, one PC, editor binary (needs a compiled editor module).

A listen host and loopback clients (at most three processes at once: a removed client is closed). Every client has
the address 127.0.0.1, which the ban uses:
  * clients A (Alice1) and B (Bob1) join; the host kicks Alice1: her pawn is gone, no pawn is left without a
    controller, Bob stays;
  * client C (Carl1) joins and is banned: removed the same way;
  * client D joins from the banned address and is removed at login, Bob still stays.

Example:
  python Tools/net_moderation_test.py --editor D:/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAP = "/Game/Variant_Shooter/Lvl_ArenaShooter"
PORT = 17810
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
    names = ("host", "A", "B", "C", "D")
    log = {n: logs / f"moderation_{n}.log" for n in names}
    for old in log.values():
        old.unlink(missing_ok=True)
    procs: list[subprocess.Popen] = []

    def launch(name: str, target: str, cmds: str) -> subprocess.Popen:
        line = (f'"{args.editor}" "{ROOT / "fps.uproject"}" {target} -game -nullrhi -nosound -unattended '
                f'-nosteam -port={PORT} -ExecCmds="{cmds}" -abslog="{log[name]}"')
        procs.append(subprocess.Popen(line))
        return procs[-1]

    def client(name: str, player: str) -> subprocess.Popen:
        return launch(name, f"127.0.0.1:{PORT}", f"rixe.test.rename 1 {player}")

    def close(proc: subprocess.Popen) -> None:
        if proc.poll() is None:
            subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)

    steps: list[str] = []

    def step(label: str, cond, *alive: subprocess.Popen) -> None:
        if not wait_for(cond, args.timeout, *alive):
            raise RuntimeError(label)
        print("ok: " + label, flush=True)

    bystander = None
    try:
        host = launch("host", f"{MAP}?listen",
                      "rixe.test.report 2, rixe.test.whenplayer Alice1 /kick Alice1, "
                      "rixe.test.whenplayer Carl1 /ban Carl1")
        step("host listening", lambda: f"listening on port {PORT}" in text(log["host"]), host)
        bystander = client("B", "Bob")
        step("Bob joined", lambda: "Bob1" in last_names(log["host"]), host)
        alice = client("A", "Alice")
        step("Alice kicked", lambda: "whenplayer Alice1: pawn " in text(log["host"]), host)
        close(alice)
        carl = client("C", "Carl")
        step("Carl banned", lambda: "whenplayer Carl1: pawn " in text(log["host"]), host)
        close(carl)
        client("D", "Dana")
        step("banned address refused", lambda: "Removed a player from a banned address" in text(log["host"]), host)
        time.sleep(10)
    except RuntimeError as exc:
        steps.append(str(exc))
    finally:
        alive_b = bystander is not None and bystander.poll() is None
        for proc in reversed(procs):
            close(proc)
        time.sleep(2)

    h = text(log["host"])
    final = last_names(log["host"])
    print(f"last report: {sorted(final)}".encode("ascii", "backslashreplace").decode())
    for line in h.splitlines():
        if "rixe.test.whenplayer" in line or "LogRixeModeration" in line:
            print(line.encode("ascii", "backslashreplace").decode())
    checks = {
        "kick_pawn_gone": "whenplayer Alice1: pawn gone, uncontrolled=0" in h,
        "ban_pawn_gone": "whenplayer Carl1: pawn gone, uncontrolled=0" in h,
        "kicked_and_banned_absent": bool(final) and not final & {"Alice1", "Carl1", "Dana1"} and len(final) == 2,
        "bystander_stays": "Bob1" in final and alive_b,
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

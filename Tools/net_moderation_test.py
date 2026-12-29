#!/usr/bin/env python3
"""Server moderation test (kick, ban, moderator, kept bans). Windows, one PC, Development package or compiled editor module.

A listen host and loopback clients (at most three processes at once: a removed client is closed). Every client has
the address 127.0.0.1, which the ban uses:
  * client B (Bob1) joins and the host makes him a moderator;
  * client A (Alice1) joins and the host kicks her: pawn gone, no pawn left without a controller, Bob stays;
  * client E (Eve1) joins and Bob, the moderator, kicks her from his own game;
  * client C (Carl1) joins and is banned for 7 days: removed the same way;
  * client D joins from the banned address and is removed at login, Bob still stays;
  * the host is restarted and client F is still refused (the ban is on disk, in the run-specific moderation_admin folder).

Examples:
  python Tools/net_moderation_test.py --build D:/RIXE_Builds/dev-<sha>/Windows --map depot
  python Tools/net_moderation_test.py --editor D:/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from match_rules_test import CAP_FPS, NULL_RHI_ARGS
from packaged_listen_restart_test import MAPS, stalled_against, stalled_characters

ROOT = Path(__file__).resolve().parents[1]
PORT = 7792
REPORT = re.compile(r"Report: players=(\d+) \[(.*)\]")
BAD = re.compile(r"Blueprint Runtime Error|Accessed None|Fatal error|Unhandled Exception|Ensure condition failed")


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""


def wait_for(cond, seconds: float, *alive: subprocess.Popen) -> bool:
    deadline = time.monotonic() + seconds
    while time.monotonic() <= deadline:
        if any(p.poll() is not None for p in alive):
            return False
        if cond():
            return all(p.poll() is None for p in alive)
        time.sleep(2)
    return False


def last_names(log: Path, *, after: str = "") -> set[str]:
    content = text(log)
    if after:
        _, marker, content = content.rpartition(after)
        if not marker:
            return set()
    reports = REPORT.findall(content)
    return {entry.split(":")[0] for entry in reports[-1][1].split()} if reports else set()


def all_names(log: Path) -> set[str]:
    """Every name that was in a report of the host. A match restart gives back the nickname of the session, so a name
    asked by a test may be in the reports only for a moment."""
    return {entry.split(":")[0] for _, names in REPORT.findall(text(log)) for entry in names.split()}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    source = ap.add_mutually_exclusive_group(required=True)
    source.add_argument("--build", type=Path, help="Packaged Windows Development folder")
    source.add_argument("--editor", type=Path, help="Path of UnrealEditor.exe")
    ap.add_argument("--map", choices=MAPS, default="arena")
    ap.add_argument("--timeout", type=int, default=300, help="Seconds allowed for each step")
    ap.add_argument("--shutdown-timeout", type=int, default=30, help="Seconds to wait after killing each process")
    ap.add_argument("--logs", type=Path, default=ROOT / "Saved" / "Logs", help="Parent of the new evidence directory")
    args = ap.parse_args()
    exe = args.editor or args.build / "fps/Binaries/Win64/fps.exe"
    if not exe.is_file():
        ap.error(f"{exe} not found")
    if args.timeout <= 0:
        ap.error("--timeout must be positive")
    if args.shutdown_timeout <= 0:
        ap.error("--shutdown-timeout must be positive")
    args.logs.mkdir(parents=True, exist_ok=True)
    logs = Path(tempfile.mkdtemp(prefix="moderation_", dir=args.logs.resolve()))
    print(f"Local evidence: {logs}", flush=True)
    names = ("host", "A", "B", "C", "D", "E", "host2", "F")
    log = {n: logs / f"moderation_{n}.log" for n in names}
    admin = logs / "moderation_admin"
    admin.mkdir()
    procs: list[subprocess.Popen] = []

    def launch(name: str, target: str, cmds: str) -> subprocess.Popen:
        # Only the two host instances share the ban store. Each process has its own profile.
        user = logs / name
        user.mkdir()
        target_args = [str(ROOT / "fps.uproject"), target, "-game"] if args.editor else ["fps", target]
        argv = [str(exe), *target_args, *NULL_RHI_ARGS, CAP_FPS, "-nosound", "-unattended", "-nosteam",
                f"-port={PORT}", f"-ExecCmds={cmds}", f"-abslog={log[name]}", f"-UserDir={user}"]
        if name in ("host", "host2"):
            argv.append(f"-RixeAdminDir={admin}")
        procs.append(subprocess.Popen(argv))
        return procs[-1]

    def client(name: str, player: str, extra: str = "") -> subprocess.Popen:
        return launch(name, f"127.0.0.1:{PORT}", f"rixe.test.rename 1 {player}{extra}")

    def close(proc: subprocess.Popen) -> None:
        if proc.poll() is None:
            start = time.monotonic()
            proc.kill()
            proc.wait(timeout=args.shutdown_timeout)
            print(f"forced exit pid={proc.pid} in {time.monotonic() - start:.2f}s", flush=True)

    steps: list[str] = []

    def step(label: str, cond, *alive: subprocess.Popen) -> None:
        if not wait_for(cond, args.timeout, *alive):
            raise RuntimeError(label)
        print("ok: " + label, flush=True)

    refused = "Removed a player from a banned address"
    bystander = None
    final: set[str] = set()
    bystander_alive = False
    try:
        host = launch("host", f"{MAPS[args.map]}?listen",
                      "rixe.test.report 2, rixe.test.whenplayer Alice1 /kick Alice1, "
                      "rixe.test.whenplayer Carl1 /ban Carl1 7j, rixe.test.whenplayer Bob1 /modo Bob1")
        step("host listening", lambda: f"listening on port {PORT}" in text(log["host"]), host)
        bystander = client("B", "Bob", ", rixe.test.modkick Eve1")
        step("Bob joined", lambda: "Bob1" in last_names(log["host"]), host, bystander)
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
        step("banned address refused", lambda: refused in text(log["host"]), host, bystander)
        step("host still reports Bob after the refusal",
             lambda: "Bob1" in last_names(log["host"], after=refused), host, bystander)
        final = last_names(log["host"], after=refused)
        bystander_alive = bystander.poll() is None
        for proc in (dana, bystander, host):
            close(proc)
        time.sleep(5)
        host2 = launch("host2", f"{MAPS[args.map]}?listen", "rixe.test.report 2, rixe.bans")
        step("host restarted", lambda: f"listening on port {PORT}" in text(log["host2"]), host2)
        client("F", "Finn")
        step("ban kept after a restart",
             lambda: refused in text(log["host2"]), host2)
        step("only the host remains", lambda: len(last_names(log["host2"], after=refused)) == 1, host2)
    except (RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        steps.append(str(exc))
    finally:
        for proc in reversed(procs):
            try:
                close(proc)
            except (OSError, subprocess.TimeoutExpired) as exc:
                steps.append(f"cleanup failed for pid {proc.pid}: {exc}")
        time.sleep(2)

    h = text(log["host"])
    print(f"last report: {sorted(final)}".encode("ascii", "backslashreplace").decode())
    for line in (h + text(log["B"]) + text(log["host2"])).splitlines():
        if "rixe.test.whenplayer" in line or "LogRixeModeration" in line:
            print(line.encode("ascii", "backslashreplace").decode())
    for role, path in log.items():
        count, stalled = stalled_characters(text(path))
        if count:
            print(f"stuck_warnings {role}={count} stalled={stalled_against(text(path), stalled) or stalled}")
        if stalled:
            steps.append(f"{role}: character movement stalled")
    expected = Path(MAPS[args.map]).name
    checks = {
        "both_hosts_on_map": all(f" mode=host map={expected} " in text(log[key]) for key in ("host", "host2")),
        "kick_pawn_gone": "Removed Alice1." in h and "whenplayer Alice1: pawn gone, uncontrolled=0" in h,
        "ban_pawn_gone": "Removed Carl1 and banned the address." in h and "whenplayer Carl1: pawn gone, uncontrolled=0" in h,
        "moderator_kick": "Removed Eve1." in h and "rixe.test.modkick Eve1: " in text(log["B"]),
        "kicked_and_banned_absent": bool(final) and not final & {"Alice1", "Carl1", "Dana1", "Eve1"} and len(final) == 2,
        "bystander_stays": "Bob1" in final and bystander_alive,
        "ban_kept_after_restart": (admin / "ServerBans.txt").is_file()
            and refused in text(log["host2"]) and "Carl1 (" in text(log["host2"]),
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

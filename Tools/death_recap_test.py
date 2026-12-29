#!/usr/bin/env python3
"""Packaged test of the death recap (spec 36.1). Windows, one PC.

A headless listen host and two loopback clients. On the host, a living enemy hits Victim1 twice (rixe.test.hurt):
30 health, then enough to kill. The test commands give no weapon, so the recap must say "arme inconnue".

  * Victim1 gets one recap for that death: the enemy of the server's second hit, both hits in order, the first one
    of 30, never more than a full health in all, and the times count back from the death;
  * every other recap also answers one death of the player who shows it, so Witness1 never sees Victim1's.

Real weapon names are checked by match_rules_test.py --case gungame --aim.
The build must contain the test commands (RunUAT ... -ubtargs="-ProjectDefine:RIXE_TEST_AIM=1"). Never publish it.

Example:
  python Tools/death_recap_test.py --build D:/RIXE_Builds/dev-<sha>-aim/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path
from uuid import uuid4

from match_rules_test import CAP_FPS, LOG_EVERY, NULL_RHI
from net_name_test import BAD, MAP, text, wait_for

VICTIM, WITNESS = "Victim1", "Witness1"
HITS = ((6, 30), (9, 5000))         # seconds after the victim's pawn, damage
HURT = re.compile(r"rixe\.test\.hurt (\S+): (\d+) from (.+) \(team (\d)\)")
DEATH = re.compile(r"LogRixeScore: Death of (.+) \(team (-?\d+)\) by (.+) \(team (-?\d+)\): outcome (\d+)\.")
RECAP = re.compile(r"Death recap shown: (.+)")
LAST = re.compile(r"(?:Dernier coup : |Final hit: |最后一击：)(?:(.+?)(?: \(|（)([^()（）]+)[)）]|(.+))$")
ROW = re.compile(r"-(\d+\.\d) s   (.+?)(?: \(([^()]+)\))?   -(\d+) (?:PV|HP|生命值)")
UNKNOWN_WEAPONS = {"arme inconnue", "unknown weapon", "未知武器"}
FULL_HEALTH = 500       # the largest health the game gives today (a known excess at respawn)


def recaps(log: str) -> list[list[str]]:
    """The lines of every recap a player's game showed."""
    return [m.group(1).strip().split(" | ") for m in RECAP.finditer(log)]


def deaths(host: str, name: str) -> list[re.Match]:
    return [m for m in DEATH.finditer(host) if m.group(1) == name]


def victim_recap(host: str, victim: str) -> list[str] | None:
    """The recap of the death that followed the two test hits, if it says what the server did."""
    hits = [m for m in HURT.finditer(host) if m.group(1) == VICTIM]
    killed = [m for m in deaths(host, VICTIM) if len(hits) == 2 and m.start() > hits[1].start()]
    shown = recaps(victim)
    index = len([m for m in deaths(host, VICTIM) if len(hits) == 2 and m.start() < hits[1].start()])
    if len(hits) != 2 or not killed or len(shown) <= index:
        return None
    lines = shown[index]
    last = LAST.match(lines[0])
    rows = [m for m in map(ROW.match, lines) if m]
    ok = (killed[0].group(3) == hits[1].group(3) and bool(last)
          and last.group(1) == hits[1].group(3) and last.group(2) in UNKNOWN_WEAPONS)
    ours = [r for r in rows if r.group(3) in UNKNOWN_WEAPONS]
    ok = ok and len(ours) == 2 and [r.group(2) for r in ours] == [m.group(3) for m in hits]
    ok = ok and ours[0].group(4) == "30" and 0 < int(ours[1].group(4))
    ok = ok and sum(int(r.group(4)) for r in rows) <= FULL_HEALTH
    ok = ok and float(ours[0].group(1)) >= 2.0 and float(ours[1].group(1)) <= 0.5
    return lines if ok else None


def one_recap_per_death(host: str, log: str, name: str) -> bool:
    return len(recaps(log)) == len(deaths(host, name))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=240)
    ap.add_argument("--tag", default=f"recap-{uuid4().hex}", help="Fresh test directory name")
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
    roles = ("host", WITNESS, VICTIM)
    paths = {role: root / role / "game.log" for role in roles}
    codes = {role: root / role / "Saved/Logs/rixe_code.txt" for role in roles}
    quiet = f"{NULL_RHI} {CAP_FPS} -nosound -unattended {LOG_EVERY}"
    procs: dict[str, subprocess.Popen] = {}
    steps: list[str] = []

    def start(role: str, commands: str, invitation: bytes | None = None) -> None:
        (root / role).mkdir()
        if invitation is not None:
            codes[role].parent.mkdir(parents=True)
            codes[role].write_bytes(invitation)
        options = f'-UserDir="{(root / role).as_posix()}" -abslog="{paths[role].as_posix()}"'
        procs[role] = subprocess.Popen(f'"{exe}" {MAP} -ExecCmds="{commands}" {quiet} {options}')

    def step(name: str, cond, *alive: str) -> None:
        if not wait_for(cond, args.timeout, *(procs[r] for r in alive)):
            raise RuntimeError(name)

    def host_log() -> str:
        return text(paths["host"])

    try:
        start("host", "rixe.test.connecthost 0,rixe.test.report 2,rixe.test.rename 1 Host,"
              + ",".join(f"rixe.test.hurt {VICTIM} {after} {damage}" for after, damage in HITS))
        step("the host never created its code", lambda: "Connection code created" in host_log()
             and codes["host"].is_file(), "host")
        invitation = codes["host"].read_bytes()
        for name in (WITNESS, VICTIM):
            start(name, f"rixe.test.rename 1 {name[:-1]},rixe.test.connectjoin 4", invitation)
            step(f"{name} never joined", lambda: f" {name} K" in host_log(), "host", name)
        step(f"{VICTIM} never died", lambda: bool(deaths(host_log(), VICTIM)), *roles)
        step(f"{VICTIM} saw no recap", lambda: bool(recaps(text(paths[VICTIM]))), *roles)
        time.sleep(6)       # respawn, and any recap sent to the wrong player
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
    host = logs["host"]
    shown = victim_recap(host, logs[VICTIM])
    checks = {
        "victim_recap_true": bool(shown),
        "victim_one_recap_per_death": one_recap_per_death(host, logs[VICTIM], VICTIM),
        "witness_only_its_own": one_recap_per_death(host, logs[WITNESS], WITNESS),
        "no_errors": all(log and not BAD.search(log) for log in logs.values()),
    }
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    for line in re.findall(rf"(?:rixe\.test\.hurt {VICTIM}: |Death of {VICTIM} ).*", host):
        print(f"  host: {line.strip()[:160]}")
    for role in (VICTIM, WITNESS):
        for lines in recaps(logs[role]):
            print(f"  {role}: {' | '.join(lines)[:260]}")
    for s in steps:
        print("STEP FAILED: " + s)
    ok = all(checks.values()) and not steps
    print("PASSED" if ok else "FAILED", f"(logs: {root})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

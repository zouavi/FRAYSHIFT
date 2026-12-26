#!/usr/bin/env python3
"""Packaged listen-host match-restart regression test (audit item 15, Windows).

Launches a packaged Development build as a command-line listen host and a
loopback client, lets the bots play until the host has run N server travels
(match restarts), then checks the logs. Default (seamless travel, the client
stays connected through every restart):

  * host and client both finish a seamless travel for every restart;
  * the host listens once and the client is "Welcomed by server" once;
  * after every restart the host and the client are in different teams;
  * after the last restart the client has a pawn again and no widget on its
    screen is duplicated or missing;
  * no network failure, travel failure, Blueprint runtime error or
    Accessed None appears in either log;
  * no character stays stuck in geometry (host or client view). Unreal logs at
    most one "stuck and failed to move" warning per second and character, so one
    warning is a passing overlap and three in a row are a stall of 2 s or more.

With --reconnect (rixe.match.SeamlessRestart=0, the previous behaviour):

  * the host listens on port 7777 again after every ProcessServerTravel;
  * the client is "Welcomed by server" once initially and once per travel.

It only proves loopback behaviour on one machine. It does not test separate
machines, Internet latency, the in-game "Heberger" button or a dedicated server.

For #296, run Arena then Depot, then repeat Depot alone from a cold start.
Each invocation retains separate user directories, logs, process status and
any Unreal dumps written there under a fresh local temporary directory.
The JSON records the terminal stage/outcome and the exit codes observed at
that stage separately from cleanup. Keep dumps private. A missing dump does
not rule out a crash.

Example (PowerShell):
  $build = "D:/RIXE_Builds/dev-<sha>/Windows"
  python Tools/packaged_listen_restart_test.py --build $build --map arena --tag sequence
  python Tools/packaged_listen_restart_test.py --build $build --map depot --tag sequence
  python Tools/packaged_listen_restart_test.py --build $build --map depot --tag standalone
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import tempfile
import time
from datetime import datetime
from pathlib import Path

MAPS = {
    "arena": "/Game/Variant_Shooter/Lvl_ArenaShooter",
    "depot": "/Game/Rixe/Maps/Lvl_RixeDepot",
}
# Standard matches go to 100 eliminations or 10 minutes (owner decision of 3 Dec 2026). This test needs
# match restarts, so its host plays to 20 instead (test-only override, Development builds only).
SHORT_MATCH = "-ini:Engine:[ConsoleVariables]:rixe.match.ScoreLimit=20"
BAD = re.compile(r"NetworkFailure|TravelFailure|Connection TIMED OUT|Blueprint Runtime Error|Accessed None"
                 r"|Fatal error|Ensure condition failed")
RECONNECT = "-ini:Engine:[ConsoleVariables]:rixe.match.SeamlessRestart=0"
REPORT = '-ExecCmds="rixe.test.report 3"'
FINISHED = "----SeamlessTravel finished"
CLIENT_REPORT = re.compile(r"Report: world=\d+ mode=client map=\S+ time=\d+ pawn=(\S+) team=(-?\d+) widgets\[(.*)\]")
HOST_PLAYERS = re.compile(r"Report: players=(\d+) \[(.*)\]")
STUCK = re.compile(r"^\[([\d.\-:]+)\]\[[ \d]*\]LogCharacterMovement: (\S+) is stuck and failed to move!", re.M)
STALL_WARNINGS, STALL_GAP_SECONDS = 3, 2.0
# The empty world Unreal passes through during a seamless travel.
TRANSITION = re.compile(r"Untitled_\d+")


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""


def count(path: Path, pattern: str) -> int:
    return len(re.findall(pattern, text(path)))


def widgets(listing: str) -> dict[str, int]:
    return {name: int(n) for name, n in (item.rsplit("=", 1) for item in listing.split())}


def stalled_characters(log: str) -> tuple[int, list[str]]:
    """Number of stuck warnings, and the characters that stayed stuck (consecutive warnings)."""
    last: dict[str, datetime] = {}
    run: dict[str, int] = {}
    stalled = set()
    total = 0
    for m in STUCK.finditer(log):
        total += 1
        when, name = datetime.strptime(m.group(1), "%Y.%m.%d-%H.%M.%S:%f"), m.group(2)
        near = name in last and (when - last[name]).total_seconds() <= STALL_GAP_SECONDS
        run[name] = run[name] + 1 if near else 1
        last[name] = when
        if run[name] >= STALL_WARNINGS:
            stalled.add(name)
    return total, sorted(stalled)


def stalled_against(log: str, names: list[str]) -> list[str]:
    """What the stalled characters pushed against: "character: actor component"."""
    return sorted({f"{m.group(2)}: {hit.group(1)} {hit.group(2)}" for m in STUCK.finditer(log) if m.group(2) in names
                   for hit in re.finditer(r"Actor:(\S+) Component:(\S+)", log[m.start():].split("\n", 1)[0])})


def after_last_travel(path: Path) -> tuple[str, str]:
    """A log split at the first and the last finished seamless travel: (before the first, after the last)."""
    t = text(path)
    first, last = t.find(FINISHED), t.rfind(FINISHED)
    return (t[:first], t[last:]) if first >= 0 else (t, "")


def map_after_each_restart(log: str, role: str, expected: str) -> bool:
    """Require a report on the chosen map before and after each seamless travel."""
    # A report may fall inside the travel, in the empty transition world, with or without a pawn.
    # Check only playable worlds, requiring at least one per round.
    report = re.compile(rf"Report: world=\d+ mode={role} map=(\S+) time=\d+ pawn=(?!none\b)\S+")
    return all({name for name in report.findall(part) if not TRANSITION.fullmatch(name)} == {expected}
               for part in log.split(FINISHED))


def seamless_checks(host_log: Path, client_log: Path) -> dict[str, bool]:
    before, after = after_last_travel(client_log)
    seen_before = [widgets(m.group(3)) for m in CLIENT_REPORT.finditer(before) if m.group(1) != "none"]
    seen_after = [(m.group(1), widgets(m.group(3))) for m in CLIENT_REPORT.finditer(after)]
    with_pawn = [w for pawn, w in seen_after if pawn != "none"]
    most = {}
    for listing in seen_before:
        for name, n in listing.items():
            most[name] = max(n, most.get(name, 0))
    extra = sorted({f"{name}={n}" for w in with_pawn for name, n in w.items() if n > max(1, most.get(name, 0))})
    # Persistent overlays and HUD seen while alive before the first restart must be back after the last one.
    always = set(seen_before[-1]) if seen_before else set()
    missing = sorted(name for name in always if with_pawn and name not in with_pawn[-1])
    print(f"widgets before: {seen_before[-1] if seen_before else None}")
    print(f"widgets after : {with_pawn[-1] if with_pawn else None}")
    print(f"duplicated={extra} missing={missing}")
    # Teams after every restart (each part of the host log that follows a finished travel).
    restarts = text(host_log).split(FINISHED)[1:]
    balanced = []
    for index, part in enumerate(restarts, 1):
        seen = []
        for m in HOST_PLAYERS.finditer(part):
            teams = re.findall(r":pawn:team(-?\d+)", m.group(2))
            if m.group(1) == "2" and len(teams) == 2:
                seen.append(sorted(teams) == ["0", "1"])
                if len(seen) == 1:
                    print(f"host players after restart {index}: {m.group(2)}")
        balanced.append(bool(seen) and all(seen))
    teams_ok = bool(balanced) and all(balanced)
    return {
        "client_reported_before_restart": bool(seen_before),
        "client_pawn_after_restart": bool(with_pawn),
        "no_duplicated_widget": bool(with_pawn) and not extra,
        "no_missing_widget": bool(with_pawn) and not missing,
        "teams_balanced_after_every_restart": teams_ok,
    }


def role_options(root: Path, role: str) -> tuple[Path, str]:
    user = root / role
    user.mkdir()
    log = user / "game.log"
    return log, f'-UserDir="{user.as_posix()}" -abslog="{log.as_posix()}"'


def exit_record(pid: int, before: int | None, final: int | None) -> dict:
    # A zero exit before cleanup is still an unexpected exit.
    return {"pid": pid, "exited_before_cleanup": before is not None, "exit_code": final,
            "exit_hex": None if final is None else f"0x{final & 0xFFFFFFFF:08X}"}


def process_codes(processes):
    return {role: proc.poll() for role, proc in processes.items() if proc is not None}


def wait_for_stage(processes, deadline, ready=None):
    """Return the first exit snapshot, timeout, or successful stage completion."""
    while True:
        codes = process_codes(processes)
        if any(code is not None for code in codes.values()):
            return "early_exit", codes
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            return ("complete" if ready is None else "timeout"), codes
        if ready is not None and ready():
            return "complete", codes
        time.sleep(min(2, remaining))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--map", choices=MAPS, default="arena", help="Map to host and restart")
    ap.add_argument("--travels", type=int, default=2, help="Server travels to wait for (default 2)")
    ap.add_argument("--timeout", type=int, default=900, help="Seconds before giving up (default 900)")
    ap.add_argument("--tag", default="restart_test", help="Log file prefix")
    ap.add_argument("--reconnect", action="store_true",
                    help="Check the previous behaviour: seamless travel off, the client reconnects")
    ap.add_argument("--client-args", default="",
                    help="Extra client switches for diagnosis, e.g. --client-args=-forcelogflush")
    args = ap.parse_args()
    if args.timeout < 1:
        ap.error("--timeout must be positive")
    if args.travels < 1:
        ap.error("--travels must be positive")
    if not re.fullmatch(r"[a-zA-Z0-9_-]+", args.tag):
        ap.error("--tag must be a plain log prefix")

    # Launch the real game binary: the root fps.exe is a bootstrap that spawns it and
    # exits, so killing the bootstrap would leave the game running on port 7777.
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    # Localized tasklist output can use an OEM code page even in Python UTF-8 mode.
    tasks = subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True)
    if tasks.returncode:
        print("FAILED: tasklist could not check for a running game", file=sys.stderr)
        return 2
    if b"fps.exe" in tasks.stdout.lower():
        print("FAILED: another fps.exe is already running (it may hold port 7777); close it first", file=sys.stderr)
        return 2

    root = Path(tempfile.mkdtemp(prefix=f"frayshift_{args.tag}_{args.map}_")).resolve()
    print(f"Local evidence: {root}", flush=True)
    host_log, host_options = role_options(root, "host")
    client_log, client_options = role_options(root, "client")

    mode = f" {RECONNECT}" if args.reconnect else ""
    def caught_up() -> bool:
        if args.reconnect:
            return count(client_log, r"Welcomed by server") >= args.travels + 1
        return count(client_log, FINISHED) >= args.travels and count(host_log, FINISHED) >= args.travels

    processes = {"client": None, "host": None}
    client_alive = False
    completed = False
    observed = {}
    stage, outcome = "launch_host", "launch_failed"
    try:
        try:
            processes["host"] = subprocess.Popen(
                f'"{exe}" fps {MAPS[args.map]}?listen -windowed -ResX=640 -ResY=360 -WinX=0 -WinY=0 '
                f'{SHORT_MATCH}{mode} {REPORT} {host_options}')
            deadline = time.monotonic() + args.timeout
            stage = "host_listen"
            outcome, observed = wait_for_stage(
                processes, deadline, lambda: count(host_log, r"listening on port 7777") >= 1)
            if outcome != "complete":
                print("FAILED: host never listened", file=sys.stderr)
                return 1
            stage, outcome = "launch_client", "launch_failed"
            processes["client"] = subprocess.Popen(
                f'"{exe}" fps 127.0.0.1 -windowed -ResX=640 -ResY=360 -WinX=660 -WinY=0 '
                f'{REPORT} {client_options} {args.client_args}')
        except OSError as exc:
            print(f"FAILED: {stage}: {exc}", file=sys.stderr)
            return 1

        stage = "match_restarts"
        outcome, observed = wait_for_stage(
            processes, deadline,
            lambda: count(host_log, r"ProcessServerTravel") >= args.travels and caught_up())
        completed = outcome == "complete"
        if completed:
            # Continue playing only after the requested travels actually finish.
            stage = "post_restart"
            outcome, observed = wait_for_stage(processes, time.monotonic() + 20)
        client_alive = outcome == "complete"
    finally:
        # Keep the first abnormal snapshot separate from the pre-cleanup/final codes.
        before = process_codes(processes)
        for role, code in before.items():
            if code is not None:
                client_alive = False
                print(f"Early {role} exit on {args.map}: {code} (0x{code & 0xFFFFFFFF:08X})",
                      file=sys.stderr, flush=True)
        records = {}
        for role, proc in processes.items():
            if proc is None:
                records[role] = None
                continue
            if before[role] is None:
                try:
                    subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
                except OSError as exc:
                    client_alive = False
                    print(f"FAILED: could not clean up {role}: {exc}", file=sys.stderr)
            try:
                proc.wait(timeout=30)  # a force-killed game can take over 5 s to leave on a slow disk
            except subprocess.TimeoutExpired:
                client_alive = False
                print(f"FAILED: {role} still running after cleanup", file=sys.stderr)
            records[role] = exit_record(proc.pid, before[role], proc.returncode)
        evidence = {"map": args.map, "requested_travels": args.travels, "reconnect": args.reconnect,
                    "stage": stage, "outcome": outcome, "observed_exit_codes": observed,
                    "processes": records, "dumps": [str(p.relative_to(root)) for p in root.rglob("*.dmp")]}
        (root / "processes.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")

    travels = count(host_log, r"ProcessServerTravel")
    listens = count(host_log, r"listening on port 7777")
    welcomes = count(client_log, r"Welcomed by server")
    bad = [line for p in (host_log, client_log) if p.is_file()
           for line in p.read_text(encoding="utf-8", errors="replace").splitlines() if BAD.search(line)]
    print(f"travels={travels} host_listens={listens} client_welcomes={welcomes} bad_lines={len(bad)}")
    for line in bad[:10]:
        print("  " + line[:200])
    stalls = {}
    for role, log in (("host", host_log), ("client", client_log)):
        total, stalls[role] = stalled_characters(text(log))
        print(f"stuck_warnings {role}={total} stalled={stalled_against(text(log), stalls[role]) or stalls[role]}")
    checks = {
        "no_stalled_character": not any(stalls.values()),
        "short_match_override": "Match rules: first team to 20," in text(host_log),
        "travels": travels >= args.travels,
        "alive": client_alive,
        "completed_in_time": completed,
        "no_errors": not bad,
    }
    if args.reconnect:
        checks["reconnect_mode"] = "Match restart: players reconnect." in text(host_log)
        checks["host_listens_again"] = listens >= travels + 1
        checks["client_rewelcomed"] = welcomes >= travels + 1
    else:
        host_done, client_done = count(host_log, FINISHED), count(client_log, FINISHED)
        print(f"seamless_finished host={host_done} client={client_done}")
        checks["seamless_mode"] = "Match restart: players stay connected" in text(host_log)
        checks["host_travelled"] = host_done >= args.travels
        checks["client_travelled"] = client_done >= args.travels
        checks["client_never_reconnected"] = listens == 1 and welcomes == 1 and count(host_log, "Join succeeded") == 1
        checks["new_match_each_time"] = count(host_log, r"Match rules: first team to") >= args.travels + 1
        expected = MAPS[args.map].rsplit("/", 1)[1]
        for role, log in (("host", host_log), ("client", client_log)):
            checks[f"{role}_stayed_on_{args.map}"] = map_after_each_restart(text(log), role, expected)
        checks.update(seamless_checks(host_log, client_log))
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    ok = all(checks.values())
    print("PASSED" if ok else "FAILED", f"(logs: {host_log}, {client_log})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

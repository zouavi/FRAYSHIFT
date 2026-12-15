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
  * flag three consecutive movement warnings for the same character within
    one world, at most two seconds apart. Verify visible stalls in both views.

Use --movement-logs HOST CLIENT --map arena to review two existing loopback
logs by timestamp without launching the game. Keep logs local. See #292.

With --reconnect (rixe.match.SeamlessRestart=0, the previous behaviour):

  * the host listens on port 7777 again after every ProcessServerTravel;
  * the client is "Welcomed by server" once initially and once per travel.

It only proves loopback behaviour on one machine. It does not test separate
machines, Internet latency, the in-game "Heberger" button or a dedicated server.

Example:
  python Tools/packaged_listen_restart_test.py --build D:/RIXE_Builds/dev-<sha>/Windows --map depot
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from datetime import datetime
from pathlib import Path
from typing import NamedTuple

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
TIMESTAMP = re.compile(r"^\[([\d.\-:]+)\]\[[ \d]*\]", re.M)
TIME_FORMAT = "%Y.%m.%d-%H.%M.%S:%f"
STUCK = re.compile(TIMESTAMP.pattern + r"LogCharacterMovement: (?:Warning: )?(\S+) is stuck and failed to move!")
NUMBER = r"([-+]?\d+(?:\.\d+)?)"
LOCATION = re.compile(rf"\bLocation[:= ]+\(?X={NUMBER},?\s*Y={NUMBER},?\s*Z={NUMBER}")
DEPTH = re.compile(rf"\bPenetrationDepth[:= ]+{NUMBER}")
STALL_WARNINGS, STALL_GAP_SECONDS = 3, 2.0


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""


def count(path: Path, pattern: str) -> int:
    return len(re.findall(pattern, text(path)))


def widgets(listing: str) -> dict[str, int]:
    return {name: int(n) for name, n in (item.rsplit("=", 1) for item in listing.split())}


class MovementWarning(NamedTuple):
    when: datetime
    line: int
    name: str
    streak: int
    location: str
    depth: str


def movement_warnings(log: str) -> list[MovementWarning]:
    """Track independent warning sequences within each world of a single role."""
    last: dict[str, MovementWarning] = {}
    warnings = []
    for line_number, line in enumerate(log.splitlines(), 1):
        if any(marker in line for marker in (FINISHED, "ProcessServerTravel", "Welcomed by server",
                                              "Match rules: first team to")):
            last.clear()  # a new world can reuse the previous world's actor names
        if "LogCharacterMovement:" not in line or "is stuck and failed to move!" not in line:
            continue
        match = STUCK.match(line.lstrip("\ufeff"))
        if not match:
            raise ValueError(f"unrecognised movement warning at line {line_number}")
        when = datetime.strptime(match[1], TIME_FORMAT)
        name = match[2]
        previous = last.get(name)
        if previous and when == previous.when:
            continue  # duplicate line, not another second of evidence
        consecutive = previous and 0 < (when - previous.when).total_seconds() <= STALL_GAP_SECONDS
        streak = previous.streak + 1 if consecutive else 1
        location = LOCATION.search(line)
        depth = DEPTH.search(line)
        warning = MovementWarning(when, line_number, name, streak,
                                  ",".join(location.groups()) if location else "?",
                                  depth[1] if depth else "?")
        last[name] = warning
        warnings.append(warning)
    return warnings


def stalled_characters(log: str) -> tuple[int, list[str]]:
    warnings = movement_warnings(log)
    return len(warnings), sorted({w.name for w in warnings if w.streak >= STALL_WARNINGS})


def inspect_movement(host: Path, client: Path, map_name: str) -> int:
    """Interleave local reports by wall time without assuming shared actor names."""
    if not host.is_file() or not client.is_file() or host.samefile(client):
        raise ValueError("provide two distinct host and client log files")
    timeline = []
    spans = []
    expected = MAPS[map_name].rsplit("/", 1)[1]
    for role, path in (("host", host), ("client", client)):
        log = text(path).lstrip("\ufeff")
        reports = re.findall(r"Report: world=\d+ mode=(\S+) map=(\S+) time=\d+ pawn=(?!none\b)\S+", log)
        if set(reports) != {(role, expected)}:
            raise ValueError(f"{path}: missing or mismatched {role} report for {expected}")
        stamps = TIMESTAMP.findall(log)
        if not stamps:
            raise ValueError(f"{path}: no timestamped entries")
        spans.append((datetime.strptime(stamps[0], TIME_FORMAT), datetime.strptime(stamps[-1], TIME_FORMAT)))
        timeline.extend((warning, role) for warning in movement_warnings(log))
    if max(start for start, _ in spans) > min(end for _, end in spans):
        raise ValueError("the two logs do not overlap in time")
    print("Movement warnings only. Check both views in the same loopback run.")
    for warning, role in sorted(timeline, key=lambda item: item[0].when):
        label = " REVIEW" if warning.streak >= STALL_WARNINGS else ""
        print(f"{warning.when.isoformat(timespec='milliseconds')} {role}:{warning.line} "
              f"{warning.name} xyz={warning.location} depth={warning.depth} streak={warning.streak}{label}")
    print(f"warnings={len(timeline)}")
    return int(any(w.streak >= STALL_WARNINGS for w, _ in timeline))


def after_last_travel(path: Path) -> tuple[str, str]:
    """A log split at the first and the last finished seamless travel: (before the first, after the last)."""
    t = text(path)
    first, last = t.find(FINISHED), t.rfind(FINISHED)
    return (t[:first], t[last:]) if first >= 0 else (t, "")


def map_after_each_restart(log: str, role: str, expected: str) -> bool:
    """Require a report on the chosen map before and after each seamless travel."""
    # During travel Unreal may report an empty transition world (Untitled_1).
    # Check only playable worlds, requiring at least one per round.
    report = re.compile(rf"Report: world=\d+ mode={role} map=(\S+) time=\d+ pawn=(?!none\b)\S+")
    return all(set(report.findall(part)) == {expected} for part in log.split(FINISHED))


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


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    source = ap.add_mutually_exclusive_group(required=True)
    source.add_argument("--build", type=Path, help="Packaged Windows folder containing fps.exe")
    source.add_argument("--movement-logs", type=Path, nargs=2, metavar=("HOST", "CLIENT"),
                      help="Review movement warnings from two local logs without launching the game")
    ap.add_argument("--map", choices=MAPS, default="arena", help="Map to host and restart")
    ap.add_argument("--travels", type=int, default=2, help="Server travels to wait for (default 2)")
    ap.add_argument("--timeout", type=int, default=900, help="Seconds before giving up (default 900)")
    ap.add_argument("--tag", default="restart_test", help="Log file prefix")
    ap.add_argument("--reconnect", action="store_true",
                    help="Check the previous behaviour: seamless travel off, the client reconnects")
    args = ap.parse_args()
    if args.movement_logs:
        try:
            return inspect_movement(*args.movement_logs, args.map)
        except (ValueError, OSError) as exc:
            ap.error(str(exc))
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
    logs = args.build / "fps" / "Saved" / "Logs"
    host_log, client_log = logs / f"{args.tag}_host.log", logs / f"{args.tag}_client.log"
    busy = subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True, text=True).stdout
    if "fps.exe" in busy:
        print("FAILED: another fps.exe is already running (it may hold port 7777); close it first", file=sys.stderr)
        return 2

    for old in (host_log, client_log):
        old.unlink(missing_ok=True)

    mode = f" {RECONNECT}" if args.reconnect else ""
    host = subprocess.Popen(f'"{exe}" fps {MAPS[args.map]}?listen -windowed -ResX=640 -ResY=360 -WinX=0 -WinY=0 '
                            f'{SHORT_MATCH}{mode} {REPORT} -log={host_log.name}')

    def caught_up() -> bool:
        if args.reconnect:
            return count(client_log, r"Welcomed by server") >= args.travels + 1
        return count(client_log, FINISHED) >= args.travels and count(host_log, FINISHED) >= args.travels
    client = None
    client_alive = False
    completed = False
    try:
        deadline = time.time() + args.timeout
        while count(host_log, r"listening on port 7777") < 1:
            if time.time() > deadline or host.poll() is not None:
                print("FAILED: host never listened", file=sys.stderr)
                return 1
            time.sleep(2)
        client = subprocess.Popen(f'"{exe}" fps 127.0.0.1 -windowed -ResX=640 -ResY=360 -WinX=660 -WinY=0 '
                                  f'{REPORT} -log={client_log.name}')
        while count(host_log, r"ProcessServerTravel") < args.travels or not caught_up():
            if time.time() > deadline or host.poll() is not None or client.poll() is not None:
                break
            time.sleep(2)
        else:
            completed = True
        time.sleep(20)  # play on after the last restart (stops before the next one: a match lasts about 60 s)
        client_alive = client.poll() is None and host.poll() is None
    finally:
        # Record failures before cleanup so taskkill cannot mask the original exit status.
        for role, proc in (("host", host), ("client", client)):
            if proc is not None and (code := proc.poll()) is not None:
                print(f"Early {role} exit on {args.map}: {code} (0x{code & 0xFFFFFFFF:08X})",
                      file=sys.stderr, flush=True)
        for proc in (client, host):
            if proc is not None and proc.poll() is None:
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
        time.sleep(2)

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
        try:
            total, stalls[role] = stalled_characters(text(log))
        except ValueError as exc:
            print(f"FAILED: {role} {log}: {exc}", file=sys.stderr)
            return 1
        print(f"stuck_warnings {role}={total} stalled={stalls[role]}")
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

#!/usr/bin/env python3
"""Packaged late-join and reconnect test (phase 2 item 5, Windows, one PC).

Scenario, on a packaged Development build:

  1. a command-line listen host starts Arena or Depot; bots play alone for
     --warmup seconds, so the match is already in progress;
  2. client A joins late and plays for --play seconds;
  3. client A is killed without a clean disconnect (crash / cable pulled);
  4. after --gap seconds a fresh client B joins and plays for --play-after
     seconds, long enough to cross at least one match restart (server travel).

The report gives, for every join the host accepted, how many seconds after
the start of the current match (the last "Match rules:" line) it came,
so a join right after a restart can be told apart from a real late join.

Checks (from the logs):

  * client A stayed alive until the forced drop and stopped before B started;
  * the host process is still running at the end and kept listening;
  * the host accepted both joins ("Join succeeded" twice);
  * client A and client B are each "Welcomed by server";
  * playable pawns on the chosen map, including host and B after each restart;
  * no Blueprint runtime error, Accessed None, fatal error or failed ensure;
  * no network or travel failure on client B, nor on client A before it was
    killed; on the host, only a time-out of A's dropped connection is allowed
    (reported separately; on Windows loopback the host usually closes it at
    once instead, because the dead port is reported unreachable).

It only proves loopback behaviour on one machine. It does not test separate
machines, Internet latency or packet loss, EOS, the in-game "Heberger" button
or a dedicated server. Run it with no other fps.exe open (port 7777).

Example:
  python Tools/packaged_late_join_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path

from net_test_log_paths import plan_log_paths
from packaged_listen_restart_test import FINISHED, MAPS, SHORT_MATCH, map_after_each_restart

SCRIPT_ERRORS = re.compile(r"Blueprint Runtime Error|Accessed None|Fatal error|Ensure condition failed")
NET_ERRORS = re.compile(r"NetworkFailure|TravelFailure|Connection TIMED OUT")
# Longest wait, after client B has played, for the round in progress to give its first report.
SETTLE = 45
WINDOW = ["-ExecCmds=rixe.test.report 3", "-windowed", "-ResX=640", "-ResY=360"]


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""


def count(path: Path, pattern: str) -> int:
    return len(re.findall(pattern, text(path)))


def lines(path: Path, regex: re.Pattern[str]) -> list[str]:
    return [line for line in text(path).splitlines() if regex.search(line)]


STAMP = re.compile(r"^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]")


def stamp(line: str) -> float | None:
    """Seconds since midnight of a log line's UTC time stamp (None if absent)."""
    m = STAMP.match(line)
    if not m:
        return None
    hh, mm, ss, ms = (int(g) for g in m.groups()[3:])
    return hh * 3600 + mm * 60 + ss + ms / 1000


def joins_into_match(host_log: Path) -> list[float]:
    """For each accepted join, seconds since the current match started (its "Match rules:" line)."""
    out, start = [], None
    for ln in text(host_log).splitlines():
        t = stamp(ln)
        if t is None:
            continue
        if "Match rules: first team to" in ln:
            start = t
        elif "Join succeeded" in ln and start is not None:
            out.append(round((t - start) % 86400, 1))
    return out


def stop(proc: subprocess.Popen, role: str, steps: list[str]) -> bool:
    # We launch the game directly. Wait on its handle, without targeting other processes.
    code = proc.poll()
    if code is not None:
        steps.append(f"{role} exited before forced stop (code {code})")
        return False
    started = time.monotonic()
    try:
        proc.kill()
        # Match the packaged restart test. Windows can take >15 s to release a game process.
        final = proc.wait(timeout=30)
    except subprocess.TimeoutExpired:
        steps.append(f"{role} forced stop failed: still running after 30 s")
        return False
    except OSError as exc:
        steps.append(f"{role} forced stop failed: {exc}")
        return False
    print(f"{role} forced stop: exit={final} elapsed={time.monotonic() - started:.2f}s", flush=True)
    return True


def wait_for(cond, seconds: float, *alive: subprocess.Popen) -> bool:
    """Poll cond() every 2 s; False on time-out or if a watched process exits."""
    deadline = time.monotonic() + seconds
    while not cond():
        if time.monotonic() > deadline or any(p.poll() is not None for p in alive):
            return False
        time.sleep(2)
    return True


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--warmup", type=int, default=30, help="Seconds of bots-only play before client A joins")
    ap.add_argument("--play", type=int, default=30, help="Seconds client A plays before it is killed")
    ap.add_argument("--gap", type=int, default=5, help="Seconds between killing A and starting B")
    ap.add_argument("--play-after", type=int, default=90,
                    help="Seconds client B plays (long enough to cross a match restart)")
    ap.add_argument("--timeout", type=int, default=240, help="Seconds allowed for each start/join step")
    ap.add_argument("--map", choices=MAPS, default="arena")
    ap.add_argument("--tag", help="Fresh log file prefix (generated when omitted)")
    args = ap.parse_args()
    if min(args.warmup, args.gap) < 0 or min(args.play, args.play_after, args.timeout) <= 0:
        ap.error("play durations and timeout must be positive, warmup and gap non-negative")

    # Launch the real game binary: the root fps.exe is a bootstrap that spawns it and
    # exits, so killing the bootstrap would leave the game running on port 7777.
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    logs = (args.build / "fps" / "Saved" / "Logs").resolve()
    try:
        host_log, a_log, b_log, _ = plan_log_paths(logs, args.tag)
    except ValueError as exc:
        ap.error(str(exc))

    def profile(log: Path) -> list[str]:
        user = logs.parent / "LateJoin" / log.stem
        user.mkdir(parents=True, exist_ok=False)
        return [f"-UserDir={user.as_posix()}", f"-abslog={log.as_posix()}"]

    # Localized tasklist output can use an OEM code page even in Python UTF-8 mode.
    tasks = subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True)
    if tasks.returncode:
        print("FAILED: tasklist could not check for a running game", file=sys.stderr)
        return 2
    if b"fps.exe" in tasks.stdout.lower():
        print("FAILED: another fps.exe is already running (it may hold port 7777); close it first", file=sys.stderr)
        return 2

    def client(log: Path) -> subprocess.Popen:
        return subprocess.Popen([str(exe), "fps", "127.0.0.1", *WINDOW, "-WinX=660", "-WinY=0", *profile(log)])

    expected = Path(MAPS[args.map]).name
    seen: dict[str, str] = {}

    def every_round_reported() -> bool:
        # Keep the logs that were checked: a restart that starts while the games are being stopped is cut short,
        # and its round never has the time to give a report.
        seen.update(host=text(host_log), client=text(b_log))
        return all(map_after_each_restart(log, role, expected) for role, log in seen.items())

    steps: list[str] = []
    host = subprocess.Popen([str(exe), "fps", f"{MAPS[args.map]}?listen", *WINDOW, "-WinX=0", "-WinY=0", SHORT_MATCH,
                             *profile(host_log)])
    a = b = None
    a_lines_at_kill = 0
    try:
        if not wait_for(lambda: count(host_log, r"listening on port 7777") >= 1, args.timeout, host):
            steps.append("host never listened")
            raise RuntimeError
        time.sleep(args.warmup)
        if host.poll() is not None:
            steps.append("host exited during warm-up")
            raise RuntimeError

        a = client(a_log)
        if not wait_for(lambda: count(a_log, r"Welcomed by server") >= 1, args.timeout, host, a):
            steps.append("client A was not welcomed")
            raise RuntimeError
        time.sleep(args.play)
        a_lines_at_kill = len(text(a_log).splitlines())
        dropped = stop(a, "client A", steps)
        if a.poll() is not None:
            a = None
        if not dropped:
            raise RuntimeError
        time.sleep(args.gap)

        b = client(b_log)
        if not wait_for(lambda: count(b_log, r"Welcomed by server") >= 1, args.timeout, host, b):
            steps.append("client B was not welcomed")
            raise RuntimeError
        followed_b = count(b_log, FINISHED)
        time.sleep(args.play_after)
        if not wait_for(every_round_reported, SETTLE, host, b):
            print(f"no report for every round {SETTLE} s after client B played, or a game exited", flush=True)
        if count(b_log, FINISHED) <= followed_b:
            steps.append("client B did not follow a match restart")
        if host.poll() is not None:
            steps.append("host exited while client B played")
    except RuntimeError:
        pass
    finally:
        host_alive = host.poll() is None
        for role, proc in (("client B", b), ("client A", a), ("host", host)):
            if proc is not None:
                stop(proc, role, steps)
        time.sleep(2)

    a_before_kill = "\n".join(text(a_log).splitlines()[:a_lines_at_kill])
    for role, log in (("host", host_log), ("client", b_log)):
        if log.exists() and not map_after_each_restart(seen.get(role) or text(log), role, expected):
            steps.append(f"{role} missing playable {args.map} report in one or more rounds")
    if not any(map_after_each_restart(part, "client", expected) for part in a_before_kill.split(FINISHED)):
        steps.append(f"client A missing playable {args.map} report")
    joins = count(host_log, r"Join succeeded")
    travels = count(host_log, r"ProcessServerTravel")
    listens = count(host_log, r"listening on port 7777")
    welcomes_a, welcomes_b = count(a_log, r"Welcomed by server"), count(b_log, r"Welcomed by server")
    script_bad = [ln for p in (host_log, a_log, b_log) for ln in lines(p, SCRIPT_ERRORS)]
    client_net_bad = lines(b_log, NET_ERRORS) + [ln for ln in a_before_kill.splitlines() if NET_ERRORS.search(ln)]
    host_net = lines(host_log, NET_ERRORS)
    # The only host-side network error expected is the time-out of client A's dropped connection.
    host_timeouts = [ln for ln in host_net if "TIMED OUT" in ln or "ConnectionTimeout" in ln]
    host_net_bad = [ln for ln in host_net if ln not in host_timeouts]

    print(f"host_alive={host_alive} host_listens={listens} host_travels={travels} host_joins={joins} "
          f"welcomes_A={welcomes_a} welcomes_B={welcomes_b}")
    print(f"script_errors={len(script_bad)} client_net_errors={len(client_net_bad)} "
          f"host_net_errors={len(host_net_bad)} host_timeouts_of_A={len(host_timeouts)}")
    print("join_seconds_into_match=" + ",".join(str(x) for x in joins_into_match(host_log)))
    for ln in (script_bad + client_net_bad + host_net_bad)[:10]:
        print("  " + ln[:200])
    for ln in host_timeouts[:2]:
        print("  (expected) " + ln[:200])
    for s in steps:
        print("STEP FAILED: " + s)
    short_match = "Match rules: first team to 20," in text(host_log)
    print(f"short_match_override={short_match}")
    ok = (not steps and host_alive and listens >= 1 and joins >= 2 and welcomes_a >= 1 and welcomes_b == 1
          and short_match and travels >= 1
          and not script_bad and not client_net_bad and not host_net_bad)
    print("PASSED" if ok else "FAILED", f"(logs: {host_log}, {a_log}, {b_log})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

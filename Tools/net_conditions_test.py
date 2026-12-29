#!/usr/bin/env python3
"""Network conditions test: latency/loss emulation, hard drop, reconnect, host leaving
(phase 2 item 5, Windows, packaged Development build).

The listen host runs either on this PC (default) or on another machine / VM
(--host-addr, host started there by Tools/net_vm_host.ps1 writing its log into a
folder this PC can read, --host-log). Clients always run on this PC.

Scenario:
  1. client A joins with emulated bad network (--profile, engine packet simulation,
     both directions) and client B joins without emulation; both log the engine's
     own measurements every 2 s (rixe.net.LogStats: RTT, jitter, loss);
  2. client A is frozen (process suspended, no packet at all, like a cable pulled
     without the OS closing the socket) for --freeze seconds, longer than the
     configured connection time-out: the host must time A out and keep running;
     A is then resumed and must notice it lost the server without crashing;
  3. reconnect: a fresh client A2 joins from this PC and must be welcomed;
  4. host leaving: the host is stopped without warning; clients B and A2 must
     notice and stay alive (no crash) instead of hanging in the match.
  In the player's own warning (spec 35.3, "Connection warning:" in the log), the clean
  client B must see nothing while it plays and that the host is silent once it left;
  client A must be warned with the "bad" profile.

Checks are log based. Engine packet simulation adds lag/loss inside the game,
it does not reproduce a real Internet path, NAT or a firewall.
Each run uses fresh log names by default; an explicit --tag must not reuse logs.
Run only one network test at a time against a private, disposable test build.

Example (one PC):
  python Tools/net_conditions_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
  python Tools/net_conditions_test.py --build D:/RIXE_Builds/dev-<sha>/Windows --map depot
Example (host in a VM at 172.20.1.2 writing into the build's Saved/Logs; start that host with
-ini:Engine:[ConsoleVariables]:rixe.match.ScoreLimit=20 in its arguments so matches restart about
every 60 s, as the local host does):
  python Tools/net_conditions_test.py --build ... --host-addr 172.20.1.2 --host-log <path>
"""
from __future__ import annotations

import argparse
import ctypes
import re
import statistics
import subprocess
import sys
import time
from pathlib import Path

from match_rules_test import CAP_FPS, NULL_RHI
from net_test_log_paths import plan_log_paths

MAPS = {"arena": "/Game/Variant_Shooter/Lvl_ArenaShooter", "depot": "/Game/Rixe/Maps/Lvl_RixeDepot"}
PLAY_WORLD = re.compile(r"LogWorld: Bringing World (/Game/[^.\s]+)\.\S+ up for play\b")
# Raw command-line text: Unreal reads -ExecCmds="..." only when the quotes surround the value.
COMMON = f'{NULL_RHI} {CAP_FPS} -nosound -unattended -ExecCmds="rixe.net.LogStats 2"'
SCRIPT_ERRORS = re.compile(r"Blueprint Runtime Error|Accessed None|Fatal error|Unhandled Exception|"
                           r"Attempted to access .* is not valid \(pending kill or garbage\)")
LOST = re.compile(r"NetworkFailure|ConnectionLost|ConnectionTimeout|Connection TIMED OUT|TravelFailure")
STATS = re.compile(r"NetStats role=(\w+) conn=(\d+) rtt_ms=([\d.]+) jitter_ms=([\d.]+) "
                   r"in_loss_pct=([\d.]+) out_loss_pct=([\d.]+) in_lost=(\d+) out_lost=(\d+) "
                   r"in_pkts=(\d+) out_pkts=(\d+)")
WARNING = re.compile(r"Connection warning: (?!none)(.+)")
SILENT_HOST = {"L'HÔTE NE RÉPOND PLUS", "HOST NOT RESPONDING", "房主无响应"}
TIMED_OUT = re.compile(r"Connection TIMED OUT")
PROFILES = {
    # Engine presets (BaseEngine.ini [PacketSimulationProfile.*]), applied in and out.
    "average": "-PktEmulationProfile=Average",   # +30..60 ms each way, 1 % loss each way
    "bad": "-PktEmulationProfile=Bad",           # +100..200 ms each way, 5 % loss each way
    "none": "",
}
PROCESS_SUSPEND_RESUME = 0x0800
# The test host plays short matches (SHORT_MATCH, to 20: about 60 s against bots) so a
# match restart comes soon after --play; the freeze starts right after one, so that the
# next restart does not come before the time-out. The engine's 60 s time-out is as long as
# a match against bots, so the test host also uses a shorter one (command-line ini
# override, Development builds only).
TIMEOUT_INI = "-ini:Engine:[/Script/OnlineSubsystemUtils.IpNetDriver]:ConnectionTimeout={}"
# Standard matches go to 100 eliminations or 10 minutes (owner decision of 3 Dec 2026). This test needs
# match restarts, so its host plays to 20 instead (test-only override, Development builds only).
SHORT_MATCH = "-ini:Engine:[ConsoleVariables]:rixe.match.ScoreLimit=20"


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""


def count(path: Path, pattern: str) -> int:
    return len(re.findall(pattern, text(path)))


def lines(path: Path, regex: re.Pattern[str], start: int = 0) -> list[str]:
    return [ln for ln in text(path).splitlines()[start:] if regex.search(ln)]


def suspend(pid: int, resume: bool = False) -> bool:
    ntdll, k32 = ctypes.WinDLL("ntdll"), ctypes.WinDLL("kernel32")
    handle = k32.OpenProcess(PROCESS_SUSPEND_RESUME, False, pid)
    if not handle:
        return False
    status = (ntdll.NtResumeProcess if resume else ntdll.NtSuspendProcess)(handle)
    k32.CloseHandle(handle)
    return status == 0


def kill(proc: subprocess.Popen | None) -> None:
    if proc is not None and proc.poll() is None:
        subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)


def wait_for(cond, seconds: float, *alive: subprocess.Popen) -> bool:
    deadline = time.time() + seconds
    while not cond():
        if time.time() > deadline or any(p.poll() is not None for p in alive):
            return False
        time.sleep(1)
    return True


def stats(path: Path, role: str, start: int = 0, stop: int | None = None) -> dict | None:
    """Summary of the NetStats lines of one log (skips the first 3 samples of each run)."""
    rows = [m.groups() for ln in text(path).splitlines()[start:stop] if (m := STATS.search(ln)) and m.group(1) == role]
    rows = rows[3:]
    if not rows:
        return None
    rtt = [float(r[2]) for r in rows]
    last = rows[-1]
    in_pkts, out_pkts = max(int(last[8]), 1), max(int(last[9]), 1)
    return {
        "samples": len(rows),
        "rtt_med": round(statistics.median(rtt), 1),
        "rtt_min": round(min(rtt), 1),
        "rtt_max": round(max(rtt), 1),
        "jitter_med": round(statistics.median(float(r[3]) for r in rows), 1),
        "in_lost_pct": round(100 * int(last[6]) / in_pkts, 2),
        "out_lost_pct": round(100 * int(last[7]) / out_pkts, 2),
    }


def warnings(log: str, start: int = 0, stop: int | None = None) -> list[str]:
    """Connection warnings shown to the player in this part of the log, without their end ("none")."""
    return [m.group(1).strip() for ln in log.splitlines()[start:stop] if (m := WARNING.search(ln))]


def warning_problems(profile: str, warn_a: list[str], warn_b: list[str], warn_b_after: list[str]) -> list[str]:
    problems = []
    if profile == "bad" and not warn_a:
        problems.append("client A played on a bad network without any warning")
    if warn_b:
        problems.append(f"client B was warned on a clean network: {warn_b}")
    if not any(w in SILENT_HOST for w in warn_b_after):
        problems.append("client B was not told that the host stopped answering")
    return problems


def check_map(log: str, expected: str, restarted: bool, role: str) -> None:
    """Check actual play worlds, excluding the transient /Temp world during seamless travel."""
    worlds = PLAY_WORLD.findall(log)
    if len(worlds) < (2 if restarted else 1) or set(worlds) != {expected}:
        raise RuntimeError(f"{role}: expected {expected} in play, observed {worlds}")
    if role != "host" and re.findall(r"Welcomed by server \(Level: ([^,]+),", log) != [expected]:
        raise RuntimeError(f"{role}: expected one welcome on {expected}")


class LocalHost:
    def __init__(self, exe: Path, log: Path, extra: str, port: int, level: str):
        self.log = log
        self.proc = subprocess.Popen(f'"{exe}" {level}?listen -port={port} {COMMON} {extra} -log={log.name}')

    def alive(self) -> bool:
        return self.proc.poll() is None

    def stop(self) -> None:
        kill(self.proc)


class RemoteHost:
    """Host started on another machine by net_vm_host.ps1, which watches a stop flag."""

    def __init__(self, log: Path):
        self.log = log
        self.flag_dir = log.parent

    def alive(self) -> bool:
        return not (self.flag_dir / "host_exited.flag").exists()

    def stop(self) -> None:
        (self.flag_dir / "stop_host.flag").write_text("stop", encoding="ascii")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--map", choices=MAPS, default="arena", help="Map to host locally or expect on a remote host")
    ap.add_argument("--host-addr", default="127.0.0.1", help="Listen host address (default: local host)")
    ap.add_argument("--host-log", type=Path, help="Remote host log readable from this PC (with --host-addr)")
    ap.add_argument("--port", type=int, help="Host port (default: 7791 here, 7777 with --host-addr)")
    ap.add_argument("--profile", choices=sorted(PROFILES), default="bad", help="Emulation for client A")
    ap.add_argument("--play", type=int, default=45, help="Seconds both clients play before A is frozen")
    ap.add_argument("--freeze", type=int, default=45, help="Seconds client A stays frozen (> --host-timeout)")
    ap.add_argument("--host-timeout", type=int, default=30,
                    help="Connection time-out of a local host in seconds (0 = engine default 60 s)")
    ap.add_argument("--play-after", type=int, default=30, help="Seconds A2 and B play before the host leaves")
    ap.add_argument("--after-host", type=int, default=75, help="Seconds clients are watched after the host left")
    ap.add_argument("--timeout", type=int, default=180, help="Seconds allowed for each start/join step")
    ap.add_argument("--tag", help="Unused log prefix (default: unique prefix per run)")
    args = ap.parse_args()

    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    logs = args.build / "fps" / "Saved" / "Logs"
    remote = args.host_addr != "127.0.0.1"
    port = args.port or (7777 if remote else 7791)
    if remote and not args.host_log:
        print("FAILED: --host-log is required with --host-addr", file=sys.stderr)
        return 2
    try:
        host_log, a_log, b_log, a2_log = plan_log_paths(logs, args.tag, args.host_log if remote else None)
    except ValueError as exc:
        print(f"FAILED: {exc}", file=sys.stderr)
        return 2
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2

    def client(log: Path, emulation: str) -> subprocess.Popen:
        return subprocess.Popen(f'"{exe}" {args.host_addr}:{port} {COMMON} {emulation} -log={log.name}')

    steps: list[str] = []
    marks: dict[str, int] = {}
    host_extra = SHORT_MATCH + (" " + TIMEOUT_INI.format(args.host_timeout) if args.host_timeout else "")
    level = MAPS[args.map]
    host = RemoteHost(host_log) if remote else LocalHost(exe, host_log, host_extra, port, level)
    a = b = a2 = None
    a_alive_after_resume = b_alive_after_host = a2_alive_after_host = False
    try:
        if not wait_for(lambda: count(host_log, f"listening on port {port}") >= 1, args.timeout):
            raise RuntimeError("host never listened")
        a = client(a_log, PROFILES[args.profile])
        b = client(b_log, "")
        if not wait_for(lambda: count(a_log, "Welcomed by server") >= 1, args.timeout, a):
            raise RuntimeError("client A was not welcomed")
        if not wait_for(lambda: count(b_log, "Welcomed by server") >= 1, args.timeout, b):
            raise RuntimeError("client B was not welcomed")
        time.sleep(args.play)
        # Freeze right after a match start, once A has followed it, so the next match restart
        # does not happen before the time-out can fire.
        restarts = count(host_log, r"ProcessServerTravel")
        followed = count(a_log, "----SeamlessTravel finished")
        followed_b = count(b_log, "----SeamlessTravel finished")
        if not wait_for(lambda: count(host_log, r"ProcessServerTravel") > restarts, args.timeout, a):
            raise RuntimeError("no match restart seen before the freeze")
        if not wait_for(lambda: count(a_log, "----SeamlessTravel finished") > followed, 60, a):
            raise RuntimeError("client A did not follow the match restart")
        if not wait_for(lambda: count(b_log, "----SeamlessTravel finished") > followed_b, 60, b):
            raise RuntimeError("client B did not follow the match restart")
        if lines(b_log, LOST) or count(b_log, "Welcomed by server") != 1:
            raise RuntimeError("client B lost its connection across the match restart")
        time.sleep(3)

        # Hard drop without the OS closing anything: freeze A.
        for role, log in (("host", host_log), ("A", a_log), ("B", b_log)):
            check_map(text(log), level, True, role)
        marks["host_before_freeze"] = len(text(host_log).splitlines())
        marks["a_before_freeze"] = len(text(a_log).splitlines())
        if not suspend(a.pid):
            raise RuntimeError("could not suspend client A")
        t0 = time.time()
        timed_out = wait_for(lambda: len(lines(host_log, TIMED_OUT, marks["host_before_freeze"])) > 0, args.freeze)
        marks["host_timeout_s"] = round(time.time() - t0, 1)
        if not timed_out:
            steps.append("host did not time out the frozen client A")
        time.sleep(max(0, args.freeze - (time.time() - t0)))
        suspend(a.pid, resume=True)
        # 90 s: the client's own time-out is the engine default 60 s (only the host gets --host-timeout).
        noticed = wait_for(lambda: len(lines(a_log, LOST, marks["a_before_freeze"])) > 0, 90, a)
        a_alive_after_resume = a.poll() is None
        if not noticed:
            steps.append("resumed client A did not report the lost connection")
        if not host.alive():
            raise RuntimeError("host exited after the hard drop")
        kill(a)

        # Reconnect from the same machine.
        a2 = client(a2_log, PROFILES[args.profile])
        if not wait_for(lambda: count(a2_log, "Welcomed by server") >= 1, args.timeout, a2):
            raise RuntimeError("client A2 (reconnect) was not welcomed")
        time.sleep(args.play_after)

        # Host leaves without warning.
        check_map(text(a2_log), level, False, "A2")
        marks["b_before_host"] = len(text(b_log).splitlines())
        marks["a2_before_host"] = len(text(a2_log).splitlines())
        host.stop()
        t1 = time.time()
        b_noticed = wait_for(lambda: len(lines(b_log, LOST, marks["b_before_host"])) > 0, args.after_host, b)
        marks["b_notice_s"] = round(time.time() - t1, 1)
        a2_noticed = wait_for(lambda: len(lines(a2_log, LOST, marks["a2_before_host"])) > 0, args.after_host, a2)
        time.sleep(5)
        b_alive_after_host, a2_alive_after_host = b.poll() is None, a2.poll() is None
        if not (b_noticed and a2_noticed):
            steps.append("a client did not report the host leaving")
    except RuntimeError as exc:
        steps.append(str(exc))
    finally:
        for proc in (a2, b, a):
            if proc is not None and proc.poll() is None:
                suspend(proc.pid, resume=True)
            kill(proc)
        if host.alive():
            host.stop()
        time.sleep(3)

    script_bad = [ln for p in (host_log, a_log, b_log, a2_log) for ln in lines(p, SCRIPT_ERRORS)]
    warn_a = warnings(text(a_log), 0, marks.get("a_before_freeze"))
    warn_b = warnings(text(b_log), 0, marks.get("b_before_host"))
    warn_b_after = warnings(text(b_log), marks["b_before_host"]) if "b_before_host" in marks else []
    print(f"warnings A={warn_a} B={warn_b} B_after_host_left={warn_b_after}")
    if "b_before_host" in marks:
        steps += warning_problems(args.profile, warn_a, warn_b, warn_b_after)
    st_a = stats(a_log, "client", 0, marks.get("a_before_freeze"))
    st_b = stats(b_log, "client", 0, marks.get("b_before_host"))
    st_a2 = stats(a2_log, "client", 0, marks.get("a2_before_host"))
    emu_a = emu_a2 = 0
    if args.profile != "none":
        # A profile-selection marker is evidence the engine saw the request, not
        # proof of the latency or packet loss actually delivered (see NetStats).
        marker = rf"(?i:\bApplying EmulationProfile\s+{re.escape(args.profile)}\b)"
        emu_a = count(a_log, marker)
        emu_a2 = count(a2_log, marker)
        for role, markers in (("A", emu_a), ("A2", emu_a2)):
            if not markers:
                steps.append(f"client {role} has no log evidence of requested packet emulation ({args.profile})")
    print(f"host={'remote ' + args.host_addr if remote else 'local'} map={args.map} profile_A={args.profile} "
          f"emulation_lines_A={emu_a} emulation_lines_A2={emu_a2}")
    print(f"clientA ({args.profile}) {st_a}")
    print(f"clientB (none)  {st_b}")
    print(f"clientA2 reconnect ({args.profile}) {st_a2}")
    print(f"host_timeout_of_frozen_A_s={marks.get('host_timeout_s')} A_alive_after_resume={a_alive_after_resume} "
          f"B_notice_host_left_s={marks.get('b_notice_s')} B_alive={b_alive_after_host} A2_alive={a2_alive_after_host}")
    print(f"welcomes A={count(a_log, 'Welcomed by server')} B={count(b_log, 'Welcomed by server')} "
          f"A2={count(a2_log, 'Welcomed by server')} host_joins={count(host_log, 'Join succeeded')}")
    for label, path, start in (("host", host_log, marks.get("host_before_freeze", 0)),
                               ("A", a_log, marks.get("a_before_freeze", 0)),
                               ("B", b_log, marks.get("b_before_host", 0))):
        for ln in lines(path, LOST, start)[:2]:
            print(f"  [{label}] {ln[:180]}")
    for ln in script_bad[:10]:
        print("  SCRIPT/CRASH: " + ln[:200])
    for s in steps:
        print("STEP FAILED: " + s)
    short_match = "Match rules: first team to 20," in text(host_log)
    print(f"short_match_override={short_match}")
    ok = (not steps and not script_bad and st_a and st_b and st_a2 and short_match
          and a_alive_after_resume and b_alive_after_host and a2_alive_after_host)
    print("PASSED" if ok else "FAILED", f"(logs: {host_log}, {a_log}, {b_log}, {a2_log})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

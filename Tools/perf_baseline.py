#!/usr/bin/env python3
"""Packaged performance baseline (phase 2 item 6, spec sections 8 and 30, Windows).

Runs a packaged Development build of Arena or Depot as a listen host with the
Unreal CSV profiler, once per requested pawn count, then summarises each capture:
average FPS, 1% low FPS, frame time percentiles, spikes, game/render/GPU thread
times and memory when the CSV contains them.

The pawn count is set through the bot director: `set BP_RixeBotDirector_C TeamSize N`
fills (or trims) each team to N, so N=1 gives 2 pawns, N=5 gives 10 and N=10 gives 20,
the local player included. The player stays idle at spawn; bots fight each other.

The first --warmup seconds of each capture (loading, bot spawning) are discarded.
Live runs measure at most the final --seconds of the remaining capture, so the
launcher start-up allowance does not extend the reported window.
Frame rate is uncapped (t.MaxFPS 0, r.VSync 0).

It only measures one machine, one scene, an idle local player and a listen host with
no remote client (or, with --client, one loopback client on the same PC, which also
uses the same CPU and GPU). It is not a Shipping, dedicated-server or Internet measurement.

Example:
  python Tools/perf_baseline.py --build D:/RIXE_Builds/dev-<sha>/Windows --teams 1 5 10
  python Tools/perf_baseline.py --build D:/RIXE_Builds/dev-<sha>/Windows --map depot --teams 10
  python Tools/perf_baseline.py --summarise path/to/capture.csv
"""
from __future__ import annotations

import argparse
import csv
import json
import math
import statistics
import subprocess
import sys
import time
from pathlib import Path

MAPS = {
    "arena": "/Game/Variant_Shooter/Lvl_ArenaShooter",
    "depot": "/Game/Rixe/Maps/Lvl_RixeDepot",
}
THREADS = ("GameThreadTime", "RenderThreadTime", "RHIThreadTime", "GPUTime")
MEMORY = ("PhysicalUsedMB", "VirtualUsedMB")
# Network rates (bytes/s) are only written when `stat net` runs on the host (--exec "stat net"),
# and only on some frames, so they are averaged over their non-zero samples.
NET = ("Replication/OutRate", "Replication/InRate", "Replication/ServerReplicateActorTimeMS")
LOAD_ALLOWANCE = 40  # seconds of start-up before the capture begins
SPIKE_MS = 50.0  # spike threshold: a frame longer than this is visible as a hitch


def read_csv(path: Path) -> dict[str, list[float]]:
    """Return per-frame columns of an Unreal CSV profiler capture (metadata rows dropped)."""
    csv.field_size_limit(2**31 - 1)  # the trailing metadata row holds very long fields
    with path.open(newline="", encoding="utf-8", errors="replace") as fh:
        rows = list(csv.reader(fh))
    # Stats that appear mid-capture extend later rows, so the complete header is the
    # last header row (written at the end); earlier rows are a prefix of it.
    headers = [i for i, r in enumerate(rows) if "FrameTime" in (c.strip() for c in r)]
    header = [h.strip() for h in rows[headers[-1]]]
    cols: dict[str, list[float]] = {h: [] for h in header}
    for i, row in enumerate(rows):
        if i in headers or not row or row[0].lstrip().startswith("["):
            continue  # header copy or metadata row
        for j, h in enumerate(header):
            try:
                cols[h].append(float(row[j]) if j < len(row) and row[j].strip() else 0.0)
            except ValueError:
                cols[h].append(0.0)  # text columns such as EVENTS
    return cols


def pct(values: list[float], p: float) -> float:
    s = sorted(values)
    return s[min(len(s) - 1, max(0, int(round(p / 100 * (len(s) - 1)))))]


def summarise(path: Path, warmup: float, seconds: int | None = None) -> dict:
    cols = read_csv(path)
    ft = cols.get("FrameTime", [])
    if not ft:
        raise SystemExit(f"{path}: no FrameTime column")
    # Drop frames until `warmup` seconds of game time have passed.
    start, acc = 0, 0.0
    while start < len(ft) and acc < warmup * 1000:
        acc += ft[start]
        start += 1
    if seconds is not None:
        budget_ms = seconds * 1000
        captured_ms = math.fsum(ft[start:])
        if captured_ms < budget_ms:
            raise SystemExit(f"{path}: only {captured_ms / 1000:.2f}s after warmup; need {seconds}s")
        # Work back from the end: keep the launch allowance out of the report.
        # Keep whole frames, and use the same starting row for every CSV column.
        i, remaining = len(ft), budget_ms
        while i > start and ft[i - 1] <= remaining:
            i -= 1
            remaining -= ft[i]
        start = i
    ft = ft[start:]
    if len(ft) < 100:
        raise SystemExit(f"{path}: only {len(ft)} frames after warmup")
    total_s = sum(ft) / 1000
    worst = sorted(ft, reverse=True)
    low1 = worst[: max(1, len(ft) // 100)]
    out = {
        "csv": path.name,
        "frames": len(ft),
        "seconds": round(total_s, 1),
        "avg_fps": round(len(ft) / total_s, 1),
        "low1_fps": round(1000 / statistics.mean(low1), 1),
        "frame_ms_avg": round(statistics.mean(ft), 2),
        "frame_ms_p50": round(pct(ft, 50), 2),
        "frame_ms_p95": round(pct(ft, 95), 2),
        "frame_ms_p99": round(pct(ft, 99), 2),
        "frame_ms_max": round(max(ft), 2),
        f"spikes_over_{int(SPIKE_MS)}ms": sum(1 for v in ft if v > SPIKE_MS),
    }
    for name in THREADS:
        if cols.get(name):
            v = cols[name][start:]
            out[name + "_avg"] = round(statistics.mean(v), 2)
            out[name + "_p95"] = round(pct(v, 95), 2)
    for name in MEMORY:
        if cols.get(name):
            v = cols[name][start:]
            out[name + "_max"] = round(max(v), 1)
    # Observed population: AI controller and character actors alive (dead ones included) and
    # ticking character movement components (live pawns).
    for name, key in (("ActorCount/AIController", "ai_controllers"), ("ActorCount/RixeCharacter", "characters"),
                      ("Ticks/RixeCharacterMovement", "pawns_moving")):
        if cols.get(name):
            v = cols[name][start:]
            out[key + "_median"] = statistics.median(v)
            out[key + "_min"] = min(v)
            out[key + "_max"] = max(v)
    for name in NET:
        if cols.get(name):
            v = [x for x in cols[name][start:] if x]
            if v:
                out[name.split("/")[1] + "_avg"] = round(statistics.mean(v), 2)
                out[name.split("/")[1] + "_max"] = round(max(v), 2)
    return out


def run(exe: Path, team: int, seconds: int, warmup: int, res: str, client: bool, extra: str, port: int,
        user_dir: Path | None, *, map_name: str = "arena") -> Path:
    saved = user_dir / "Saved" if user_dir else exe.parents[2] / "Saved"
    csv_dir = saved / "Profiling" / "CSV"
    before = set(csv_dir.glob("*.csv")) if csv_dir.is_dir() else set()
    w, h = res.split("x")
    cmds = f"t.MaxFPS 0, r.VSync 0, set BP_RixeBotDirector_C TeamSize {team}" + (f", {extra}" if extra else "")
    host_dirs = [f"-UserDir={user_dir.as_posix()}"] if user_dir else []
    client_dirs = [f"-UserDir={user_dir.as_posix()}/client"] if user_dir else []
    # -csvCaptureFrames is a frame budget; give it far more than needed and stop by time.
    log_name = f"perf_{map_name}_team{team}"
    proc = subprocess.Popen([str(exe), "fps", f"{MAPS[map_name]}?listen", f"-port={port}", "-windowed", f"-ResX={w}", f"-ResY={h}",
                             "-WinX=0", "-WinY=0", "-nosound", f"-ExecCmds={cmds}",
                             "-csvCaptureFrames=1000000", f"-log={log_name}{'_net' if client else ''}.log", *host_dirs])
    cli = None
    try:
        if client:
            # Loopback client so the host replicates to one real connection (network load).
            time.sleep(LOAD_ALLOWANCE)
            cli = subprocess.Popen([str(exe), "fps", f"127.0.0.1:{port}", "-windowed", "-ResX=640", "-ResY=360",
                                    "-WinX=0", "-WinY=0", "-nosound",
                                    f"-log={log_name}_client.log", *client_dirs])
            time.sleep(warmup + seconds)
        else:
            time.sleep(warmup + seconds + LOAD_ALLOWANCE)
    finally:
        if cli is not None:
            subprocess.run(["taskkill", "/F", "/PID", str(cli.pid)], capture_output=True)
            cli.wait()
        # Ask the game to exit so the CSV is flushed; kill only if it ignores the request.
        subprocess.run(["taskkill", "/PID", str(proc.pid)], capture_output=True)
        try:
            proc.wait(timeout=60)
        except subprocess.TimeoutExpired:
            subprocess.run(["taskkill", "/F", "/PID", str(proc.pid)], capture_output=True)
            proc.wait()
    new = sorted(set(csv_dir.glob("*.csv")) - before, key=lambda p: p.stat().st_mtime)
    if not new:
        raise SystemExit(f"team {team}: no CSV written in {csv_dir}")
    return new[-1]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", type=Path, help="Packaged Windows folder containing fps/")
    ap.add_argument("--map", choices=MAPS, default="arena", help="Map to profile (default: arena)")
    ap.add_argument("--teams", type=int, nargs="+", default=[1, 5, 10], help="TeamSize values (pawns = 2 x N)")
    ap.add_argument("--seconds", type=int,
                    help="Measurement window in seconds (live default: 90; CSV summary default: unbounded)")
    ap.add_argument("--warmup", type=int, default=45, help="Seconds discarded at start")
    ap.add_argument("--res", default="1920x1080")
    ap.add_argument("--client", action="store_true", help="Also run a loopback client (network load)")
    ap.add_argument("--exec", default="", help="Extra console commands for the host, comma-separated")
    ap.add_argument("--port", type=int, default=7791, help="Host port (default 7791)")
    ap.add_argument("--user-dir", type=Path,
                    help="Folder without spaces for the game's Saved data, so the package is left untouched")
    ap.add_argument("--summarise", type=Path, nargs="*", help="Only summarise existing CSV files")
    args = ap.parse_args()
    if args.seconds is not None and args.seconds <= 0:
        ap.error("--seconds must be positive")
    if args.warmup < 0:
        ap.error("--warmup cannot be negative")

    if args.summarise:
        for p in args.summarise:
            print(json.dumps(summarise(p, args.warmup, args.seconds)))
        return 0
    if not args.build:
        ap.error("--build is required unless --summarise is given")
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if "fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True, text=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    seconds = args.seconds if args.seconds is not None else 90
    for team in args.teams:
        path = run(exe, team, seconds, args.warmup, args.res, args.client, args.exec, args.port,
                   args.user_dir.resolve() if args.user_dir else None, map_name=args.map)
        result = {"map": args.map, "team_size": team, "client": args.client, "res": args.res,
                  **summarise(path, args.warmup, seconds)}
        print(json.dumps(result), flush=True)
        time.sleep(5)
    return 0


if __name__ == "__main__":
    sys.exit(main())

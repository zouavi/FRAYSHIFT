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
Live runs measure the final --seconds of the remaining capture, keeping the
whole frame that crosses the left boundary if the excess is small. A large
boundary stall invalidates the run instead of disappearing from the report.
Frame rate is uncapped (t.MaxFPS 0, r.VSync 0).

It only measures one machine, one scene, an idle local player and a listen host with
no remote client (or, with --client, one loopback client on the same PC, which also
uses the same CPU and GPU). It is not a Shipping, dedicated-server or Internet measurement.

Example:
  python Tools/perf_baseline.py --build D:/RIXE_Builds/dev-<sha>/Windows --teams 1 5 10
  python Tools/perf_baseline.py --build D:/RIXE_Builds/dev-<sha>/Windows --map depot --teams 10
  python Tools/perf_baseline.py --summarise path/to/capture.csv
  python Tools/perf_baseline.py --summarise path/to/capture.csv --warmup 25 --seconds 60 --game-thread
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
POPULATION = {
    "ActorCount/AIController": "ai_controllers",
    "ActorCount/RixeCharacter": "characters",
    "Ticks/RixeCharacterMovement": "pawns_moving",
}
# Network rates (bytes/s) are only written when `stat net` runs on the host (--exec "stat net"),
# and only on some frames, so they are averaged over their non-zero samples.
NET = ("Replication/OutRate", "Replication/InRate", "Replication/ServerReplicateActorTimeMS")
SCOPES = "Exclusive/GameThread/"  # thread time spent in one scope, its child scopes excluded
RENDER_SCOPES = "Exclusive/RenderThread/"
GPU_PASSES = "GPU/"  # profiler pass timings; categories can overlap, do not add them up
LOAD_ALLOWANCE = 40  # seconds of start-up before the capture begins
# Unreal logs this once the CSV file is written and closed. The exit line that follows it
# ("CsvProfiler.ExitAfterCsvProfiling") proves no more, and the forced exit can lose it.
CAPTURE_END = "CSV finalize time"
SPIKE_MS = 50.0  # spike threshold: a frame longer than this is visible as a hitch


def read_csv(path: Path, scopes: bool = False, gpu_passes: bool = False,
             render_scopes: bool = False) -> dict[str, list[float]]:
    """Return per-frame columns of an Unreal CSV profiler capture (metadata rows dropped)."""
    csv.field_size_limit(2**31 - 1)  # the trailing metadata row holds very long fields
    # UE can add counters while capturing. Use the final header, retaining only
    # the columns we need instead of all per-frame strings and profiler fields.
    with path.open(newline="", encoding="utf-8-sig", errors="replace") as fh:
        header = []
        headers = set()
        for i, row in enumerate(csv.reader(fh)):
            if any(cell.strip() == "FrameTime" for cell in row):
                current = [cell.strip() for cell in row]
                if current[:len(header)] != header:
                    raise SystemExit(f"{path}: inconsistent FrameTime headers")
                header = current
                headers.add(i)
        if not header:
            raise SystemExit(f"{path}: no FrameTime column")
        indices = {}
        extra = dict.fromkeys(n for n in header if (scopes and n.startswith(SCOPES))
                              or (gpu_passes and n.startswith(GPU_PASSES))
                              or (render_scopes and n.startswith(RENDER_SCOPES)))
        for name in ("FrameTime", *THREADS, *MEMORY, *POPULATION, *NET, *extra):
            if name in header:
                if header.count(name) != 1:
                    raise SystemExit(f"{path}: ambiguous {name} column")
                indices[name] = header.index(name)

        fh.seek(0)
        cols = {name: [] for name in indices}
        for i, row in enumerate(csv.reader(fh)):
            if i in headers or not row or row[0].strip().lower() == "[metadata]":
                continue
            # A complete capture ends with the header again, then this metadata row.
            if len(headers) > 1 and i == max(headers) + 1 and row[:2] == ["[HasHeaderRowAtEnd]", "1"]:
                continue
            for name, j in indices.items():
                if name.startswith((SCOPES, RENDER_SCOPES)) and (j >= len(row) or not row[j].strip()):
                    cols[name].append(0.0)  # this scope had not run yet
                    continue
                try:
                    value = float(row[j])
                except (IndexError, ValueError):
                    value = math.nan
                if name == "FrameTime" and (not math.isfinite(value) or value <= 0):
                    raise SystemExit(f"{path}: invalid FrameTime at CSV record {i + 1}")
                cols[name].append(value)
    return cols


def pct(values: list[float], p: float) -> float:
    s = sorted(values)
    return s[min(len(s) - 1, max(0, int(round(p / 100 * (len(s) - 1)))))]


def thread_breakdown(cols: dict[str, list[float]], start: int, timing: str, prefix: str,
                     label: str) -> dict:
    """Average exclusive scope cost on all frames and on this thread's slowest 5 %."""
    times = cols.get(timing, [])[start:]
    if not times or any(not math.isfinite(t) or t <= 0 for t in times):
        return {"available": False, "reason": f"missing or invalid {timing}"}
    threshold = pct(times, 95)
    slow = [i for i, ms in enumerate(times) if ms >= threshold]
    scopes, invalid = {}, []
    for name, column in cols.items():
        if not name.startswith(prefix):
            continue
        v = column[start:]
        if len(v) != len(times) or any(not math.isfinite(x) or x < 0 for x in v):
            invalid.append(name.removeprefix(prefix))
        elif any(v):
            scopes[name.removeprefix(prefix)] = {
                "avg_ms": round(statistics.mean(v), 3),
                "slow_avg_ms": round(statistics.mean(v[i] for i in slow), 3),
            }
    if not scopes:
        return {"available": False, "reason": f"no {label} scope in this capture"}
    return {
        "available": True,
        "slow_frames": len(slow),
        "threshold_ms": round(threshold, 3),
        "scopes": dict(sorted(scopes.items(), key=lambda s: -s[1]["slow_avg_ms"])),
        **({"invalid_scopes": invalid} if invalid else {}),
    }


def game_thread_breakdown(cols: dict[str, list[float]], start: int) -> dict:
    return thread_breakdown(cols, start, "GameThreadTime", SCOPES, "game-thread")


def render_thread_breakdown(cols: dict[str, list[float]], start: int) -> dict:
    return thread_breakdown(cols, start, "RenderThreadTime", RENDER_SCOPES, "render-thread")


def gpu_pass_breakdown(cols: dict[str, list[float]], start: int) -> dict:
    """Report each complete GPU pass on the same window; zero is inactive, not missing."""
    passes, invalid = {}, {}
    for name, column in cols.items():
        if not name.startswith(GPU_PASSES):
            continue
        label = name.removeprefix(GPU_PASSES)
        values = column[start:]
        missing = sum(not math.isfinite(v) or v < 0 for v in values)
        if missing or not values:
            invalid[label] = missing or 1
        elif any(values):
            passes[label] = {"avg_ms": round(statistics.mean(values), 3),
                             "p95_ms": round(pct(values, 95), 3),
                             "active_frames": sum(v > 0 for v in values)}
    report = {"available": bool(passes),
              "passes": dict(sorted(passes.items(), key=lambda entry: -entry[1]["avg_ms"]))}
    if not passes:
        report["reason"] = "no complete non-zero GPU pass in this capture"
    if invalid:
        report["invalid_passes"] = invalid
    return report


def summarise(path: Path, warmup: float, seconds: int | None = None, *, precise: bool = False,
              game_thread: bool = False, gpu_passes: bool = False, render_thread: bool = False) -> dict:
    def report(value: float, digits: int) -> float:
        # Keep the original display precision for summaries. Compare raw values
        # against budgets so e.g. 16.704 ms cannot round down to a pass.
        return value if precise else round(value, digits)

    cols = read_csv(path, scopes=game_thread, gpu_passes=gpu_passes, render_scopes=render_thread)
    ft = cols.get("FrameTime", [])
    if not ft:
        raise SystemExit(f"{path}: no FrameTime samples")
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
        # Work back from the end. Every counter uses the same whole frames.
        # A slow machine can have a normal frame longer than the hitch threshold.
        # Include the crossing frame rather than silently dropping a hitch or
        # rejecting an otherwise valid Ultra capture due to boundary alignment.
        i, remaining = len(ft), budget_ms
        epsilon_ms = 1e-6
        while i > start and ft[i - 1] <= remaining + epsilon_ms:
            i -= 1
            remaining -= ft[i]
        if remaining > epsilon_ms:
            if i == start:
                raise SystemExit(f"{path}: measurement window cut short")
            # A large stall spanning the boundary cannot be compared fairly.
            # Allow the larger of the existing spike threshold and ordinary
            # measured frame duration, not a hardware-specific FPS threshold.
            tolerance_ms = max(SPIKE_MS, statistics.median(ft[i:]) if i < len(ft) else 0)
            if ft[i - 1] - remaining > tolerance_ms:
                raise SystemExit(f"{path}: measurement window cut short by a boundary stall")
            i -= 1
        start = i
    ft = ft[start:]
    if len(ft) < 100:
        raise SystemExit(f"{path}: only {len(ft)} frames after warmup")
    total_s = math.fsum(ft) / 1000
    worst = sorted(ft, reverse=True)
    low1 = worst[: max(1, len(ft) // 100)]
    out = {
        "csv": path.name,
        "frames": len(ft),
        "seconds": report(total_s, 1),
        "avg_fps": report(len(ft) / total_s, 1),
        "low1_fps": report(1000 / statistics.mean(low1), 1),
        "frame_ms_avg": report(statistics.mean(ft), 2),
        "frame_ms_p50": report(pct(ft, 50), 2),
        "frame_ms_p95": report(pct(ft, 95), 2),
        "frame_ms_p99": report(pct(ft, 99), 2),
        "frame_ms_max": report(max(ft), 2),
        f"spikes_over_{int(SPIKE_MS)}ms": sum(1 for v in ft if v > SPIKE_MS),
    }
    # Missing counters must not lower a measured cost. Only check the selected
    # window, as counters added during warm-up need not exist in earlier rows.
    for name in (*THREADS, *MEMORY, *POPULATION):
        if name not in cols:
            continue
        v = cols[name][start:]
        missing = sum(not math.isfinite(x) or x < 0 or (x == 0 and name not in POPULATION) for x in v)
        if missing:
            out.setdefault("missing_samples", {})[name] = missing
            continue
        if name in THREADS:
            out[name + "_avg"] = report(statistics.mean(v), 2)
            out[name + "_p95"] = report(pct(v, 95), 2)
        elif name in MEMORY:
            out[name + "_max"] = report(max(v), 1)
        else:
            key = POPULATION[name]
            out[key + "_median"] = statistics.median(v)
            out[key + "_min"] = min(v)
            out[key + "_max"] = max(v)
    for name in NET:
        if cols.get(name):
            v = [x for x in cols[name][start:] if math.isfinite(x) and x > 0]
            if v:
                out[name.split("/")[1] + "_avg"] = report(statistics.mean(v), 2)
                out[name.split("/")[1] + "_max"] = report(max(v), 2)
    if game_thread:
        out["game_thread"] = game_thread_breakdown(cols, start)
    if render_thread:
        out["render_thread"] = render_thread_breakdown(cols, start)
    if gpu_passes:
        out["gpu_passes"] = gpu_pass_breakdown(cols, start)
    return out


def check_idle() -> None:
    tasks = subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True)
    if tasks.returncode:
        raise SystemExit("FAILED: could not check for a running fps.exe")
    if b"fps.exe" in tasks.stdout.lower():
        raise SystemExit("FAILED: another fps.exe is already running; close it first")


def run(exe: Path, team: int, seconds: int, warmup: int, res: str, client: bool, extra: str, port: int,
        user_dir: Path | None, *, map_name: str = "arena", single_match: bool = False) -> Path:
    saved = user_dir / "Saved" if user_dir else exe.parents[2] / "Saved"
    csv_dir = saved / "Profiling" / "CSV"
    before = set(csv_dir.glob("*.csv")) if csv_dir.is_dir() else set()
    w, h = res.split("x")
    cmds = f"t.MaxFPS 0, r.VSync 0, set BP_RixeBotDirector_C TeamSize {team}"
    if extra:
        # Applying a preset can change the frame cap. In controlled runs,
        # always uncap last. Leave ordinary --exec overrides in control.
        cmds = f"{extra}, {cmds}" if single_match else f"{cmds}, {extra}"
    host_options = [f"-UserDir={user_dir.as_posix()}"] if user_dir else []
    client_dirs = [f"-UserDir={user_dir.as_posix()}/client"] if user_dir else []
    if single_match:
        # Same non-Shipping override as match_rules_test.py. The log must still
        # confirm that the limit took effect and the match never restarted.
        host_options.append("-ini:Engine:[ConsoleVariables]:rixe.match.ScoreLimit=1000")
    # The game ends the capture itself, completes the CSV, then exits. Closing its window during a
    # capture instead can cut the last lines. ForceExit ends the process as soon as the CSV is
    # complete: in a normal exit after a capture, the engine's CSV thread crashes (code 777003).
    duration = warmup + seconds + (LOAD_ALLOWANCE if client else 0)
    cmds += f", csv.ForceExit 1, rixe.test.after {duration} csvprofile stop"
    log_name = f"perf_{map_name}_team{team}"
    host_log = f"{log_name}{'_net' if client else ''}.log"
    proc = subprocess.Popen([str(exe), "fps", f"{MAPS[map_name]}?listen", f"-port={port}", "-windowed", f"-ResX={w}", f"-ResY={h}",
                             "-WinX=0", "-WinY=0", "-nosound", f"-ExecCmds={cmds}",
                             "-csvCaptureFrames=1000000", "-ExitAfterCsvProfiling",
                             f"-log={host_log}", *host_options])
    cli = None
    try:
        if client:
            # Loopback client so the host replicates to one real connection (network load).
            time.sleep(LOAD_ALLOWANCE)
            cli = subprocess.Popen([str(exe), "fps", f"127.0.0.1:{port}", "-windowed", "-ResX=640", "-ResY=360",
                                    "-WinX=0", "-WinY=0", "-nosound",
                                    f"-log={log_name}_client.log", *client_dirs])
            time.sleep(warmup + seconds)
            # The client must be there for the whole window, so the host cannot end before it.
            if (code := proc.poll()) is not None:
                raise SystemExit(f"team {team}: early host exit ({code})")
        try:
            # The duration starts at the first pawn: leave time to load and to exit. Never score a forced exit.
            code = proc.wait(timeout=duration + 3 * LOAD_ALLOWANCE)
        except subprocess.TimeoutExpired:
            raise SystemExit(f"team {team}: forced host exit; CSV may be incomplete") from None
        if code:
            raise SystemExit(f"team {team}: host exited with code {code}")
        if cli is not None and (code := cli.poll()) is not None:
            raise SystemExit(f"team {team}: early client exit ({code})")
    finally:
        for child in (cli, proc):
            if child is not None and child.poll() is None:
                child.kill()
                child.wait(timeout=10)
    log = saved / "Logs" / host_log
    if not log.is_file() or CAPTURE_END not in log.read_text(encoding="utf-8", errors="replace"):
        raise SystemExit(f"team {team}: {log} does not show the end of the capture")
    new = set(csv_dir.glob("*.csv")) - before
    if len(new) != 1:
        raise SystemExit(f"team {team}: expected one new CSV in {csv_dir}, found {len(new)}")
    return new.pop()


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
    ap.add_argument("--summarise", type=Path, nargs="+", help="Only summarise existing CSV files")
    ap.add_argument("--game-thread", action="store_true",
                    help="Add the cost of every game-thread scope, on all frames and on the slowest 5 %%")
    ap.add_argument("--render-thread", action="store_true",
                    help="Report exclusive render-thread scopes on all frames and the slowest 5 %% of render-thread frames")
    ap.add_argument("--gpu-passes", action="store_true",
                    help="Report available GPU pass timings (requires r.GPUCsvStatsEnabled 1 during capture)")
    args = ap.parse_args()
    if args.seconds is not None and args.seconds <= 0:
        ap.error("--seconds must be positive")
    if args.warmup < 0:
        ap.error("--warmup cannot be negative")

    if args.summarise:
        for p in args.summarise:
            print(json.dumps(summarise(p, args.warmup, args.seconds, game_thread=args.game_thread, gpu_passes=args.gpu_passes, render_thread=args.render_thread)))
        return 0
    if not args.build:
        ap.error("--build is required unless --summarise is given")
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    seconds = args.seconds if args.seconds is not None else 90
    for team in args.teams:
        check_idle()
        path = run(exe, team, seconds, args.warmup, args.res, args.client, args.exec, args.port,
                   args.user_dir.resolve() if args.user_dir else None, map_name=args.map)
        result = {"map": args.map, "team_size": team, "client": args.client, "res": args.res,
                  **summarise(path, args.warmup, seconds, game_thread=args.game_thread, gpu_passes=args.gpu_passes, render_thread=args.render_thread)}
        print(json.dumps(result), flush=True)
        time.sleep(5)
    return 0


if __name__ == "__main__":
    sys.exit(main())

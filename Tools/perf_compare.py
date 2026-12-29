#!/usr/bin/env python3
"""Compare two Win64 Development packages on one Phase 2 map and preset.

Launches three runs per package with fresh profiles. Keep the output private:
it includes the original logs and CSVs. See docs/PHASE2_BENCHMARK.md.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import statistics
import time
from pathlib import Path

import perf_baseline as baseline

# Fixed presets and labels from RixeGraphicsPresets.cpp and the cooked
# FRAYSHIFT French, English and Simplified Chinese localization catalogs.
PRESETS = {"ultraperf": "Ultra performance", "performance": "Performance",
           "balanced": "Équilibré", "high": "Qualité élevée",
           "veryhigh": "Très haute qualité", "ultra": "Ultra"}
PRESET_LABELS = {
    "ultraperf": ("Ultra performance", "超高性能"),
    "performance": ("Performance", "性能"),
    "balanced": ("Équilibré", "Balanced", "均衡"),
    "high": ("Qualité élevée", "High", "高画质"),
    "veryhigh": ("Très haute qualité", "Very high", "超高画质"),
    "ultra": ("Ultra", "极致"),
}
WARMUP, SECONDS, TEAM = 25, 60, 10
RESOLUTION = "1920x1080"
# Provisional Balanced targets, SUIVI section 53. One measured minute per run.
# The game thread at 10 v 10 depends on the map: owner decisions, SUIVI sections 237 and 238.
MAP_LIMITS = {"arena": {"GameThreadTime_avg": 13, "GameThreadTime_p95": 17},
              "depot": {"GameThreadTime_avg": 12, "GameThreadTime_p95": 15}}
LIMITS = {"frame_ms_p95": 16.7, "low1_fps": 45, "GPUTime_avg": 14, "spikes_over_50ms": 1}


def check_log(path: Path, map_name: str, preset: str) -> dict[str, str]:
    if not path.is_file():
        raise SystemExit(f"{path}: missing host log")
    log = path.read_text(encoding="utf-8-sig", errors="replace")
    if re.search(r"Fatal error|Ensure condition failed|Blueprint Runtime Error|TravelFailure|NetworkFailure", log):
        raise SystemExit(f"{path}: host logged a runtime error")
    rules = re.findall(r"Match rules: first team to (\d+), time limit (\d+) s\.", log)
    if rules != [("1000", "600")] or re.search(r"ProcessServerTravel|SeamlessTravel finished|Match time up:", log):
        raise SystemExit(f"{path}: expected one uninterrupted 1000-point, 600-second match")
    maps = re.findall(r"Report: world=\d+ mode=host map=(\S+) time=\d+ pawn=(?!none\b)\S+", log)
    if set(maps) != {Path(baseline.MAPS[map_name]).name}:
        raise SystemExit(f"{path}: missing or incorrect listen-host map report")
    active = re.findall(r"LogRixeGraphics: Display: Active: (.+)", log)
    diagnostics = {
        "engine": r"ViewDistance=.+",
        "cvars": r"r\.Lumen\.DiffuseIndirect\.Allow=-?\d+ r\.Lumen\.Reflections\.Allow=-?\d+",
        "weapon models": r"level -?\d+ of \d+",
        "ray tracing": r"r\.RayTracing\.Enable=-?\d+ r\.Lumen\.HardwareRayTracing=-?\d+ IsRayTracingEnabled=[01]",
    }
    if "(first start, default preset)" not in log or len(active) != 1 or active[0] not in PRESET_LABELS[preset]:
        raise SystemExit(f"{path}: could not confirm {preset}")
    settings = {"active": active[0]}
    for label, pattern in diagnostics.items():
        lines = re.findall(rf"LogRixeGraphics: Display:[ \t]+{re.escape(label)}:[ \t]+(.+)", log)
        if len(lines) != 1 or re.fullmatch(pattern, lines[0]) is None:
            raise SystemExit(f"{path}: missing, ambiguous or invalid {label} diagnostics")
        settings[label] = lines[0]
    return settings


def capture(exe: Path, folder: Path, map_name: str, preset: str) -> dict:
    baseline.check_idle()
    folder.mkdir()
    # Check Balanced on first launch without forcing it. Select other fixed
    # presets only in this run's private profile. Both commands log engine values.
    command = "perf" if preset == "performance" else preset
    graphics = "rixe.gfx.Show" if preset == "balanced" else f"rixe.gfx.Preset {command}"
    extra = f"{graphics}, r.GPUCsvStatsEnabled 1, rixe.test.report 30"
    path = baseline.run(exe, TEAM, SECONDS, WARMUP, RESOLUTION, False, extra, 7791, folder,
                        map_name=map_name, single_match=True)
    log = folder / "Saved" / "Logs" / f"perf_{map_name}_team{TEAM}.log"
    settings = check_log(log, map_name, preset)
    result = baseline.summarise(path, WARMUP, SECONDS, precise=True, gpu_passes=True)
    if result.get("pawns_moving_median") != TEAM * 2:
        raise SystemExit(f"{path}: expected a median of {TEAM * 2} moving pawns")
    return {"run": folder.name, "engine": settings["engine"], "runtime_graphics": settings, **result}


def compare(runs: dict[str, list[dict]], preset: str, map_name: str) -> dict:
    """Compare equal-weight run medians. Never average away an absent metric."""
    limits = LIMITS | MAP_LIMITS[map_name]
    metrics = {}
    for key in ("avg_fps", *limits, "frame_ms_avg", "frame_ms_p50", "frame_ms_p99",
                "frame_ms_max", "RenderThreadTime_avg", "RHIThreadTime_avg", "GPUTime_p95",
                "PhysicalUsedMB_max", "VirtualUsedMB_max"):
        row = {}
        for role, samples in runs.items():
            values = [sample.get(key) for sample in samples]
            row[role] = statistics.median(values) if None not in values else None
        if None not in row.values():
            row["delta"] = round(row["candidate"] - row["reference"], 6)
        if preset == "balanced" and key in limits and row["candidate"] is not None:
            limit = limits[key]
            row["target"] = limit
            row["median_within_target"] = (row["candidate"] >= limit if key == "low1_fps"
                                           else row["candidate"] <= limit)
        metrics[key] = row
    return metrics


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--reference", type=Path, required=True, help="Reference Windows package folder")
    ap.add_argument("--candidate", type=Path, required=True, help="Candidate Windows package folder")
    ap.add_argument("--map", choices=baseline.MAPS, required=True)
    ap.add_argument("--preset", choices=PRESETS, required=True)
    ap.add_argument("--out", type=Path, required=True, help="New folder without spaces, outside the packages")
    args = ap.parse_args()
    packages = {"reference": args.reference.resolve(), "candidate": args.candidate.resolve()}
    out = args.out.resolve()
    exes = {role: path / "fps/Binaries/Win64/fps.exe" for role, path in packages.items()}
    for exe in exes.values():
        if not exe.is_file():
            ap.error(f"{exe} not found")
    if exes["reference"].samefile(exes["candidate"]):
        ap.error("select two different packages")
    if out.exists() or " " in str(out) or any(root in out.parents for root in packages.values()):
        ap.error("--out must be a new folder without spaces outside both packages")

    exe_hashes = {}
    for role, exe in exes.items():
        with exe.open("rb") as fh:
            exe_hashes[role] = hashlib.file_digest(fh, "sha256").hexdigest()
    out.mkdir(parents=True)
    runs = {role: [] for role in packages}
    settings = None
    for index in range(3):
        # Alternate order so that the candidate does not always run second.
        for role in (packages if index % 2 == 0 else reversed(packages)):
            folder = out / f"{role}-{index + 1}"
            print(f"Capturing {folder}", flush=True)
            sample = capture(exes[role], folder, args.map, args.preset)
            (folder / "summary.json").write_text(json.dumps(sample, indent=2) + "\n", encoding="utf-8")
            if settings is not None and sample["runtime_graphics"] != settings:
                raise SystemExit(f"{folder}: engine settings differ between runs")
            settings = sample["runtime_graphics"]
            runs[role].append(sample)
            time.sleep(5)

    report = {"map": args.map, "preset": args.preset, "requested_resolution": RESOLUTION,
              "warmup": WARMUP, "seconds": SECONDS, "team_size": TEAM,
              "exe_sha256": exe_hashes, "runs": runs, "medians": compare(runs, args.preset, args.map)}
    (out / "comparison.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report["medians"], indent=2))


if __name__ == "__main__":
    main()

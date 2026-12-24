# Phase 2 — Windows performance validation

This is the measurement procedure for [issue #251](https://github.com/zouavi/FRAYSHIFT/issues/251). It does not change the specification or mark Phase 2 as validated. The limits below are the provisional targets recorded in [the verified development log](../SUIVI_PHASES_RIXE.md).

## Compare like for like

1. On the same Windows PC, build two private Win64 Development packages using the same UE version: the reference commit and the candidate. Record both SHAs, UE version, hardware, driver and output resolution. Do not compare a packaged build to editor play or to an older run under different settings.
2. Compare the same map, preset and output resolution (1920×1080 on the reference PC) at a median of 20 moving pawns. Keep other settings constant. Repeat each case at least three times per package. Reject runs containing map loads or restarts in the measured window.
3. Save the JSON, Unreal CSV, host log and a screenshot from the same view in both packages for each case. Keep logs and profiles private. These are local listen-host measurements with an idle player, bots and no remote client.

## Run a paired comparison

Close any running `fps.exe`. From the repository root in PowerShell, use Python 3.12 and a new output directory outside both packages, with no spaces in its path.

```powershell
$reference = "D:/FRAYSHIFT/Builds/Reference/Windows"
$candidate = "D:/FRAYSHIFT/Builds/Candidate/Windows"
foreach ($map in "arena", "depot") {
    foreach ($preset in "balanced", "performance") {
        python Tools/perf_compare.py --reference $reference --candidate $candidate --map $map --preset $preset --out "D:/FRAYSHIFT/QA/series01/$map-$preset"
        if ($LASTEXITCODE -ne 0) { throw "Inspect $map-$preset before continuing" }
    }
}
```

Each command runs six hosts sequentially, alternating package order between pairs (about 13 minutes per case). Each run uses a fresh user directory, requests 1920×1080 with sound off and uses the existing Development-only score limit override of 1000 to avoid restarts. Balanced uses the first-start default. Performance uses `rixe.gfx.Preset perf` in the isolated profile. No player profile needs to be copied. Capture settings differ from historical runs with normal match limits, so remeasure the reference with the same tool.

The game ends the capture itself 85 seconds after the first pawn, completes the CSV and exits; the runner rejects a run that ends otherwise. It sets `csv.ForceExit 1`, because a normal exit after a capture crashes in the engine's CSV thread (exit code 777003, after every file is written). It discards 25 seconds of warm-up and uses the last 60 seconds of whole frames. It checks match rules, travel markers, host map reports, the reported preset, engine quality levels, active Lumen and ray-tracing switches, weapon model level and median movement ticks. The compared builds must both emit these graphics diagnostics; missing or changed diagnostics block the comparison even if the preset name is identical. A rejected run leaves the earlier evidence in place. Investigate before repeating with a new output directory. Still check resolution, actual scene, timestamps, graphics overrides, pawn counts and visual quality manually. The log checks cannot detect every transition or rendering difference.

Each run has a `summary.json` alongside its `Saved` directory. The final `comparison.json` includes the executable SHA-256 values, individual measurements and medians. Record source commits separately as executable hashes do not identify packaged content. A delta is candidate minus reference. A positive millisecond delta is slower. Only Balanced receives provisional target comparisons. Inspect individual runs even when the median meets a target.

## Inspect a single run

For exploratory measurements with the standard match rules, configure a separate test profile and run

```powershell
python Tools/perf_baseline.py --build "D:/FRAYSHIFT/Builds/Candidate/Windows" --map depot --teams 10 --warmup 25 --seconds 60 --user-dir "D:/FRAYSHIFT/QA/candidate-depot-balanced-01" --exec "r.GPUCsvStatsEnabled 1"
```

Use `--map arena` for Arena. The tool discards warm-up, then reports up to the requested duration from the end of the remaining capture; it rejects a capture with too little time left. Still inspect the raw timeline for match transitions and keep the raw sample: the script cannot identify a restart for you.

Reanalyse the same window offline with `python Tools/perf_baseline.py --summarise capture.csv --warmup 25 --seconds 60`. Invalid frame times stop the analysis. Missing, invalid or zero timing or memory samples in the window suppress that counter and appear in `missing_samples`. A column absent from the capture has no summary field. A missing metric in any repeat leaves its package median unavailable (`null`). Do not substitute zero or infer a cause from the remaining counters.

Add `--game-thread` to see where the game thread spends its time: for every scope of the profiler, its average over the window and its average on the slowest 5 % of the frames, the most expensive first. A scope does not include the ones inside it. `EventWait` scopes are waiting time, not work.

## Report and decide

| Build SHA | Map | Preset | Run | Moving pawns | Frame p95 (ms) | 1% low (FPS) | Game thread avg / p95 (ms) | GPU avg (ms) | Frames > 50 ms | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| | | | | | | | | | | |

For the default Balanced preset, the current targets are frame p95 ≤ 16.7 ms, 1% low ≥ 45 FPS, game thread average ≤ 13 ms on Arena and ≤ 12 ms on Depot with 20 pawns (≤ 8 ms with 10 pawns) and p95 ≤ 10 ms, GPU average ≤ 14 ms, and no more than one frame above 50 ms per minute outside loading and match restarts. The averages with 20 pawns are an owner decision of 24 December 2026: bullet hits stay as they are, so the target was raised from 8 ms (SUIVI §237). The p95 limit was not part of that decision. Report individual runs and their median per case. Document any residual misses; a higher average FPS is not a pass by itself. Check for lighting and visibility regressions in both maps separately from the performance results. Do not close #251 on a static check or treat this test alone as Phase 2 sign-off.

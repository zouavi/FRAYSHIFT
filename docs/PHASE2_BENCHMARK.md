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

Each command runs six hosts sequentially, alternating package order between pairs (about 13 minutes per case). Each run uses a fresh user directory, requests 1920×1080 with sound off and uses the existing Development-only score limit override of 1000 to avoid restarts. Balanced uses the first-start default. Performance uses `rixe.gfx.Preset perf` in the isolated profile. The other fixed preset choices are `ultraperf`, `high`, `veryhigh` and `ultra`; the corresponding preset command is issued only in that isolated profile. Each is verified against the exact active preset label (French, English or Simplified Chinese) and the existing runtime diagnostics. Custom is not a fixed comparison preset. No player profile needs to be copied. Capture settings differ from historical runs with normal match limits, so remeasure the reference with the same tool.

The game ends the capture itself 85 seconds after the first pawn, completes the CSV and exits; the runner rejects a run that ends otherwise. It sets `csv.ForceExit 1`, because a normal exit after a capture crashes in the engine's CSV thread (exit code 777003, after every file is written). It discards 25 seconds of warm-up and measures the last 60 seconds with whole frames, including a frame crossing the left boundary when the excess is no greater than the larger of 50 ms and the median measured frame duration. A disproportionately large boundary stall invalidates the run instead of being silently dropped; the actual duration, spike count and all timing rows remain aligned. It checks match rules, travel markers, host map reports, the reported preset, engine quality levels, active Lumen and ray-tracing switches, weapon model level and median movement ticks. The compared builds must both emit these graphics diagnostics; missing or changed diagnostics block the comparison even if the preset name is identical. A rejected run leaves the earlier evidence in place. Investigate before repeating with a new output directory. Still check resolution, actual scene, timestamps, graphics overrides, pawn counts and visual quality manually. The log checks cannot detect every transition or rendering difference.

Each run has a `summary.json` alongside its `Saved` directory. The final `comparison.json` includes the executable SHA-256 values, individual measurements and medians. Record source commits separately as executable hashes do not identify packaged content. A delta is candidate minus reference. A positive millisecond delta is slower. Only Balanced receives provisional target comparisons. Inspect individual runs even when the median meets a target.

## Inspect a single run

For exploratory measurements with the standard match rules, configure a separate test profile and run

```powershell
python Tools/perf_baseline.py --build "D:/FRAYSHIFT/Builds/Candidate/Windows" --map depot --teams 10 --warmup 25 --seconds 60 --user-dir "D:/FRAYSHIFT/QA/candidate-depot-balanced-01" --exec "r.GPUCsvStatsEnabled 1"
```

Use `--map arena` for Arena. The tool discards warm-up, then measures the requested duration from the end of the remaining capture, using whole frames with the boundary rule described above; it rejects a capture with too little time left or an unrepresentative boundary stall. Still inspect the raw timeline for match transitions and keep the raw sample: the script cannot identify a restart for you.

Reanalyse the same window offline with `python Tools/perf_baseline.py --summarise capture.csv --warmup 25 --seconds 60`. Invalid frame times stop the analysis. Missing, invalid or zero timing or memory samples in the window suppress that counter and appear in `missing_samples`. A column absent from the capture has no summary field. A missing metric in any repeat leaves its package median unavailable (`null`). Do not substitute zero or infer a cause from the remaining counters.

For GPU profiling, add `--gpu-passes` to the CLI summary (capture with `--exec "r.GPUCsvStatsEnabled 1"`); the paired comparator includes this report automatically. Each complete non-zero `GPU/` pass has its average, p95 and active-frame count over the same whole-frame window. Missing/non-finite/negative pass samples mark that pass unavailable; an all-zero pass is omitted as inactive. Pass scopes can overlap; do not sum them or infer missing timings as zero.

Add `--game-thread` to see where the game thread spends its time: for every scope of the profiler, its average over the window and its average on the slowest 5 % of the frames, the most expensive first. A scope does not include the ones inside it. `EventWait` scopes are waiting time, not work.

## Report and decide

| Build SHA | Map | Preset | Run | Moving pawns | Frame p95 (ms) | 1% low (FPS) | Game thread avg / p95 (ms) | GPU avg (ms) | Frames > 50 ms | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| | | | | | | | | | | |

For the default Balanced preset, the current targets are frame p95 ≤ 16.7 ms, 1% low ≥ 45 FPS, game thread average / p95 ≤ 13 / 17 ms on Arena and ≤ 12 / 15 ms on Depot with 20 pawns (≤ 8 / 10 ms with 10 pawns), GPU average ≤ 14 ms, and no more than one frame above 50 ms per minute outside loading and match restarts. The game-thread targets with 20 pawns are owner decisions of 24 December 2026: bullet hits stay as they are, so they were raised from 8 / 10 ms (SUIVI §237 and §238). Report individual runs and their median per case. Document any residual misses; a higher average FPS is not a pass by itself. Check for lighting and visibility regressions in both maps separately from the performance results. Do not close #251 on a static check or treat this test alone as Phase 2 sign-off.


## Extend validation to different PC classes (29 December 2026)

The development PC (i5-4670K / GTX 1070 / 16 GB) is one measured reference, **not** a universal performance target or a declared minimum specification. The owner wants improvements accessible to modest, mid-range and high-end PCs. Keep the existing preset definitions, gameplay, visibility and phase acceptance criteria unchanged.

### Work that can proceed on the existing PC

- Profile before changing code. SUIVI §269 records the latest private Development evidence: the Ultra sweep on Arena and Depot is GPU-limited (about 73 ms GPU time); the Arena Ultra Performance listen-host profile rises from 3.41 ms to 6.99 ms game-thread average when moving pawns rise from 2 to 8–10. Animation and movement are measured slow-frame contributors. The long capture does not establish an actor leak; counts fell at garbage collection. Do not patch a hypothetical leak.
- Start with a single measured bottleneck, e.g. redundant work, animation evaluation for irrelevant non-visible actors (without changing simulation, visibility, hit validation or network behavior), or rendering work that does not alter image quality. Treat each proposed change as a hypothesis. Confirm frame time improvement with paired captures and verify behavior and visual parity separately. Do not reduce bot or player counts, resolution, shadows, lighting, reflections, effects or detail behind an unchanged preset label to improve a result.
- Keep the current Balanced targets and owner-approved counts above. For other presets report the measurements, not an invented threshold. Use both maps, and repeat the same route/camera/scene in the same resolution and rendering mode. Estuaire is outside the Windows 1.0 rotation and was not cooked in the §269 package; its missing measurement is not a zero or pass. Test it separately only in a package that actually includes it.

### Later hardware validation (not yet run)

Use the same reference/candidate pair and matched settings within each machine; absolute FPS across different systems is descriptive, not a causal comparison of source changes. The rows below are coverage categories, not promised minimum specifications or purchased equipment.

| Coverage category | Representative capabilities to record | Main checks |
| --- | --- | --- |
| Modest PC | Older CPU, limited VRAM, GPU without hardware ray tracing; existing GTX 1070 reference | CPU-limited and GPU-limited cases, low presets, correct software fallback |
| Mid-range PC | More recent multi-core CPU, mainstream GPU, hardware capabilities recorded | Balanced/High, memory usage, sustained frame pacing |
| High-end PC | Modern CPU/GPU, hardware ray tracing where supported | Ultra visual parity, higher resolution/refresh, GPU headroom |
| Vendor and capability coverage | NVIDIA / AMD / Intel, supported drivers and actual enabled techniques; include unsupported-path tests | Reflex/Boost, DLSS, FSR, XeSS and frame generation only when genuinely integrated, supported and licensed; safe fallback, no fake toggles |

For each available device record CPU, GPU and VRAM, RAM, Windows/driver/UE versions, output resolution, rendering backend, exact preset and actual runtime graphics values, renderer/upscaler mode, hardware ray tracing and frame-generation state. Use a fresh synthetic profile. Report average FPS, frame-time p95/p99, 1% lows, game/render/GPU timings, peak memory and slow-frame counts; record unavailable counters as unknown. Compare generated-frame output separately from native application frames and report input latency only if measured. Test the same content and modes with comparable settings. Preserve raw results and same-view captures; no real user profile or private logs in public evidence.

A change may be accepted as an improvement **on the hardware actually tested** only after like-for-like checks show a gain without gameplay or visual regression. Across other GPU/CPU classes it remains a candidate until measured. No new hardware, cloud GPU rental, second PC, or VM is required for the initial source-level optimization pass; physical multi-hardware validation remains deferred until the owner has access to suitable devices.

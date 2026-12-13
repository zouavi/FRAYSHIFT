# Phase 2 — Windows performance validation

This is the measurement procedure for [issue #251](https://github.com/zouavi/FRAYSHIFT/issues/251). It does not change the specification or mark Phase 2 as validated. The limits below are the provisional targets recorded in [the verified development log](../SUIVI_PHASES_RIXE.md).

## Compare like for like

1. On the same Windows PC, build two private Win64 Development packages using the same UE version: the reference commit and the candidate. Record both SHAs, UE version, hardware, driver and output resolution. Do not compare a packaged build to editor play or to an older run under different settings.
2. On each package, prepare isolated local profiles for Balanced and Performance. Select the preset in the game and confirm it is actually applied. Use a separate test folder for each run, seeded from the appropriate profile. Keep the output resolution (1920×1080 on the reference PC) and all non-preset settings identical.
3. For each package and preset, capture Arena and Depot at the same observed population of 20 moving pawns. Repeat each case at least three times. Reject runs that include a map load, match restart, or a different observed population. This is a local listen host without a remote client, not an Internet or dedicated-server result.
4. Save the JSON, Unreal CSV, host log and a screenshot from the same view in both packages for each map and preset. Compare frame p95, 1% low, GPU time and game-thread time. Record an unavailable metric as unavailable; do not score it as zero.

Example for one run after configuring its test profile:

```powershell
python Tools/perf_baseline.py --build "D:/FRAYSHIFT/Builds/Candidate/Windows" --map depot --teams 10 --warmup 25 --seconds 60 --user-dir "D:/FRAYSHIFT/QA/candidate-depot-balanced-01" --exec "r.GPUCsvStatsEnabled 1"
```

Use `--map arena` for Arena. The tool discards warm-up, then reports up to the requested duration from the end of the remaining capture; it rejects a capture with too little time left. Still inspect the raw timeline for match transitions and keep the raw sample: the script cannot identify a restart for you.

## Report and decide

| Build SHA | Map | Preset | Run | Moving pawns | Frame p95 (ms) | 1% low (FPS) | Game thread avg / p95 (ms) | GPU avg (ms) | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| | | | | | | | | | |

For the default Balanced preset, the current targets are frame p95 ≤ 16.7 ms, 1% low ≥ 45 FPS, game thread average ≤ 8 ms and p95 ≤ 10 ms, GPU average ≤ 14 ms, and no more than one frame above 50 ms per minute outside loading and match restarts. Report individual runs and their median per case. Document any residual misses; a higher average FPS is not a pass by itself. Check for lighting and visibility regressions in both maps separately from the performance results. Do not close #251 on a static check or treat this test alone as Phase 2 sign-off.

# Estuaire performance diagnostics

## Packaged build, 25 December 2026 (code 1370368)

**In Balanced, 10 v 10, the package is inside the limits agreed for issue 251** (game thread 12 ms average and
15 ms p95, frame p95 16.7 ms, 1% low 45 FPS, GPU 14 ms, one frame over 50 ms per minute). No limit was agreed for High.

Private Win64 Development package, Core i5-4670K, GTX 1070 (driver 582.78), 16 GB, 1920 x 1080, listen host with bots,
90 s per run. "Original" is the same package started with `-dpcvars=rixe.art.Detail=0`. Order for each preset:
finished, original, original, finished. Times in ms, one value per run.

| Preset | Estuaire | FPS | 1% low | Frame p95 | Game thread avg / p95 | GPU avg | Frames over 50 ms |
|---|---|---|---|---|---|---|---|
| Balanced | finished | 93.0 / 91.3 | 57.4 / 47.9 | 13.32 / 13.74 | 10.67 / 13.43 and 10.83 / 13.73 | 6.28 / 6.30 | 0 / 0 |
| Balanced | original | 94.0 / 93.7 | 59.3 / 57.1 | 13.20 / 13.25 | 10.59 / 13.34 and 10.61 / 13.45 | 6.26 / 6.24 | 0 / 0 |
| High | finished | 59.0 / 58.9 | 50.6 / 50.8 | 17.88 / 17.80 | 10.11 / 12.36 and 10.21 / 12.44 | 16.26 / 16.30 | 0 / 0 |
| High | original | 60.8 / 60.8 | 50.6 / 51.0 | 17.29 / 17.26 | 10.23 / 12.46 and 10.25 / 12.60 | 15.79 / 15.79 | 0 / 0 |

The finished look costs about 0.5 ms of GPU time in High (59 FPS instead of 61) and less than 0.1 ms in Balanced.
The second finished Balanced run was the slowest of the four (1% low 47.9): two runs are too few to say whether this is
the map or the match. An earlier package of the same work (c1e59b7) gave 93.8 and 93.1 FPS in Balanced, 1% low 56.5 and
58.8, with one frame of 50.64 ms in one of the two runs. Other presets, a joining client and long sessions were not measured.

## Editor samples of 17 and 18 December 2026 (history)

**In these samples the Balanced CPU and low 1% targets were not met.** Code and map at 86ac16c on
Windows using UE 5.8 Development Editor in standalone game mode, Core i5-4670K,
GTX 1070 (driver 32.0.15.8278) and 16 GB of RAM. These are offscreen samples.
The hardware did not support hardware ray tracing.

## Procedure

Each run started a fresh 1920 x 1080 Estuaire listen host with a private user directory,
10 per team, no remote client and sound off. The score limit was 1000 with a 600 s clock.
Like Tools/perf_baseline.py the tests uncapped FPS and switched off VSync for measurement.
Each log passed Tools/check_estuaire_launch.py with the selected profile, without selecting
a preset via console. Custom used the Estuaire87 profile. The logged 3D scale was 75% for
UltraPerformance, Performance and Balanced, 100% for High, VeryHigh and Ultra, 87% for Custom.

Run with r.GPUCsvStatsEnabled 1 and use rixe.test.after to start csvprofile 2 seconds after
possession, stop at 90 and quit at 96. Check rixe.gfx.Show after 3 seconds, rixe.test.report
every 15 seconds and getall CapsuleComponent RelativeLocation at 15, 23, 36, 49, 62, 75 and
85 seconds. Keep raw logs and CSVs private. For this UE version, remove only the trailing
[HasHeaderRowAtEnd],1 metadata record from a working copy, retaining the final header.
Use Tools/perf_baseline.py summarise with a 25 s warmup, last 60 seconds of whole frames
and precise=True. All standard runs had one uninterrupted match, median 20 character movement ticks,
position changes by multiple NPCs and observed exits from both teams. The short position
samples did not establish gallery use. See the separate PIE navigation checks in ESTUAIRE.md.

## Results

All times in ms. Low 1% uses mean duration of the slowest 1% of frames. Spikes count frames
over 50 ms, not necessarily distinct stalls. Memory is the peak PhysicalUsedMB counter.
Only Balanced has three comparable trials. Its median is computed separately per column.
The host stayed at its assigned start for the standard trials. Spawn views and fights can vary.

| Profile | FPS | Low 1% | Frame p95 | Max frame | Spikes | Game avg | Game p95 | GPU avg | MB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Balanced | 72.2 | 22.4 | 19.43 | 244.5 | 6 | 13.55 | 18.11 | 6.08 | 3086 |
| Balanced-2 | 78.6 | 47.9 | 14.77 | 44.7 | 0 | 12.72 | 14.82 | 6.13 | 3072 |
| Balanced-3 | 78.5 | 41.0 | 14.87 | 49.4 | 0 | 12.70 | 14.89 | 6.05 | 3078 |
| Balanced median | 78.5 | 41.0 | 14.87 | 49.4 | 0 | 12.72 | 14.89 | 6.08 | 3078 |
| UltraPerformance | 86.6 | 49.1 | 13.39 | 41.9 | 0 | 11.55 | 13.40 | 3.44 | 3094 |
| Performance | 78.6 | 41.7 | 14.94 | 46.1 | 0 | 12.70 | 14.92 | 5.33 | 3083 |
| High | 51.8 | 32.5 | 20.58 | 50.5 | 1 | 12.51 | 15.35 | 18.63 | 3167 |
| VeryHigh | 39.1 | 29.5 | 26.73 | 55.7 | 1 | 12.85 | 15.32 | 24.95 | 3188 |
| Ultra | 18.6 | 16.7 | 55.31 | 73.6 | 1106 | 14.02 | 17.64 | 53.25 | 3167 |
| Custom | 78.3 | 40.6 | 14.90 | 48.5 | 0 | 12.75 | 14.95 | 6.71 | 3090 |
| Balanced motion | 72.0 | 38.2 | 16.43 | 46.6 | 0 | 13.86 | 16.43 | 5.83 | 3091 |

The 18 December Balanced motion run is separate from the 17 December standard trials.
Alternate W and S every three seconds after 22 seconds and log positions every three seconds.
The player moved back and forth in the red spawn area (X near -2800, Y from 621 to 1769 cm).
All 22 position samples were distinct. Both teams left spawn. This covered local player movement,
not a full traversal. Two incomplete attempts were excluded, one interrupted and one timed out
during a cold start. The successful run extended the launcher timeout only.

## Interpretation

The Balanced median misses the [phase 2 targets](PHASE2_BENCHMARK.md) for game-thread
average and p95 (8 and 10 ms) and low 1% (45 FPS). Frame p95 and average GPU cost are
within budget. One run had six spikes with a worst frame of 244.5 ms. Other inspection
commands ran on the PC during that first trial so its outliers cannot be attributed to
the game alone. The following two had no frames over 50 ms. On the second Balanced run,
exclusive game-thread counters averaged 3.14 ms for animation, 2.05 ms for TickActors
and 2.04 ms for character movement. Profile these on a packaged build before changing code.

Ultra was consistently GPU limited. Of 1,113 measured frames, 1,106 exceeded 50 ms.
GPU/LumenScreenProbeGather averaged 31.21 ms, GPU/TemporalSuperResolution 7.01 ms and
GPU/LumenReflections 3.08 ms. These are profiler observations, not proof of a map-specific
defect. No settings were downgraded. No before/after speedup is claimed. Repeat with matched
packaged builds, controlled views and a representative moving route before release.

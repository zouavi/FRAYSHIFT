# Map quality finish and frame pacing

## Eye-level finish, 26 December 2026

Code `e017a9b`, compared with the screenshots from `5031813` (game code `e17215d`). Development on one GTX 1070 and i5-4670K. The host menu, rotation, collision meshes, lighting scalability groups and navigation data are unchanged. Estuaire remains a development map on this PR.

### What changed and what the cameras show

- **Estuaire.** Stone grain now reaches the turbine piers. Teal inspection panels, grille blades, pump identifiers, floor drains and braced sluice gates give the quay and hall distinct landmarks. The motors and gates reuse the original painted-metal material. The existing cloud dome and sunset remain. The low post-process grade raises exposure and shadow gain. On the fixed hall patch (x 170–489 and y 410–479, stride 4, sRGB luma 0.2126 R + 0.7152 G + 0.0722 B), Balanced changed from 67.73 to 79.89, High from 63.21 to 66.41 and Ultra from 63.22 to 65.11. This measures a patch of the screenshot, not human target detection. The blue camp still has a large plain gate.
- **Arena.** The deck edges now carry inset grilles, painted rails and a modular fascia. Banked louvres break up the skyline by the sector numbers. The ground plate uses the wall slot in the level, so the floor selection now checks dimensions and height as well as that slot. PBR variants only apply to compatible non-Nanite meshes. The centre view still shows smooth repeated panels on curved cover. No claim that every panel received a new material.
- **Depot.** Two clock faces on opposite sides of the gantry use metal bezels, radial ticks and hands. The existing shelter hides the clock from the matched hall view. The supplementary view from the central track confirms the visible clock, frame and hands. The brickwork, canopy, track and sun pattern are preserved. No new shadow-casting lights.
- **Provenance.** All additional parts are runtime geometry authored in `RixeSceneDetail.cpp` from existing Engine primitives. Surface instances reuse existing project assets, including `MI_Hall_Metal`, `MI_Hall_Stone` and `MI_Hall_Slabs`. No new package, external asset, licence or provenance classification. Extra batches appear at applied shading 3 and 4. The exposure adjustment follows post-processing 0–2 independently. No change to Custom, frame cap, resolution or fallback policy.

### Verification

Both Win64 Development targets succeeded. RIXE automation passed 129/129, including passive components, surveyed bounds, live quality changes and material selection. CompileAllBlueprints returned zero errors, warnings and load failures. Specification consistency and 272 portable tests passed. Generator smoke tests were skipped locally because NumPy and Pillow were unavailable. These results cover the source in the commit above. The editor build still warns about the deprecated Virtual_Accept key in the unrelated audio code.

Matched 1600 × 900 PIE screenshots are in `Saved/MapFinishShots` and `Saved/SurfaceShots` (24 each, SHA256SUMS.txt). These use six cameras and four image presets. Additional views and repeat sweeps are in `Saved/SurfaceRepeat`. The two editor sessions ran sequentially under the shared lock. GPU samples reached 65 °C. Local evidence only.

### Frame pacing

Each map uses the first selected camera (Estuaire hall, Depot hall, Arena top). The prior reference has a single sweep. New results use three sweeps per map across two editor sessions with moving bots, each preset lasting eight seconds including one discarded second. FPS is uncapped with VSync off. Screenshot resolution is independent of the PIE performance viewport. The 11 applied groups and resolution matched the baseline in every sweep. Ultra used 4 throughout at 100%, with unsupported hardware ray tracing off. The final column counts sweeps with at least one frame over 50 ms.

| Map | Preset | Previous FPS | Median FPS | Median 1% low | Worst ms | Over 50 ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| estuaire | Ultra performance | 39.6 | 55.8 | 35.6 | 43.35 | 0/3 |
| estuaire | Performance | 34.6 | 50.2 | 35.9 | 44.81 | 0/3 |
| estuaire | Équilibré | 34.8 | 50.1 | 36.0 | 30.60 | 0/3 |
| estuaire | Qualité élevée | 29.6 | 45.7 | 32.0 | 40.13 | 0/3 |
| estuaire | Très haute qualité | 36.1 | 44.0 | 30.4 | 44.70 | 0/3 |
| estuaire | Ultra | 33.9 | 29.8 | 21.2 | 97.48 | 1/3 |
| depot | Ultra performance | 39.2 | 53.5 | 37.0 | 61.51 | 1/3 |
| depot | Performance | 40.4 | 46.7 | 30.1 | 48.47 | 0/3 |
| depot | Équilibré | 41.5 | 46.2 | 32.7 | 36.72 | 0/3 |
| depot | Qualité élevée | 35.5 | 43.8 | 30.7 | 40.99 | 0/3 |
| depot | Très haute qualité | 35.1 | 43.1 | 30.4 | 60.55 | 1/3 |
| depot | Ultra | 25.6 | 25.0 | 16.1 | 105.72 | 3/3 |
| arena | Ultra performance | 34.8 | 45.5 | 23.3 | 67.90 | 2/3 |
| arena | Performance | 27.5 | 44.8 | 29.6 | 98.59 | 1/3 |
| arena | Équilibré | 29.4 | 41.5 | 23.2 | 63.53 | 1/3 |
| arena | Qualité élevée | 32.8 | 41.5 | 27.8 | 68.13 | 1/3 |
| arena | Très haute qualité | 29.7 | 42.5 | 29.2 | 54.87 | 1/3 |
| arena | Ultra | 19.7 | 24.0 | 15.3 | 115.77 | 3/3 |

Ultra had frames over 50 ms in every run on Arena and Depot. Estuaire peaked at 97.48 ms in the first run, then 48.72 and 47.78 ms. Arena had one 63.53 ms Balanced peak. The short editor samples do not demonstrate sustained 60 FPS.

The changing bot positions, caches and hardware load make these short runs unsuitable for attributing a speedup or slowdown to the artwork. See `Saved/SurfaceShots/Mesures.csv` for raw values (run 0 is the earlier reference). No crash was observed during capture. The launcher closes each offscreen editor after the final shot, so clean shutdown and long-match stability remain untested. All three capture logs including the reference show the same 20 generic AutomationTest condition errors before PIE. The separate RIXE suite passed. The next check is matched packaged frame-time testing on Arena and Depot, with a separate private Estuaire run, plus owner review of player visibility and art. No phase, release or AAA sign-off.

## Previous pass at e17215d

26 December 2026 — Windows source, code e17215dc8bf8a24c2240a6fd4d6340ce6764822d (UE 5.8.4), based on c913e74.
This is a new presentation / settings pass, not a phase sign-off and not a new Windows release.
The approved 1.0 map rotation is unchanged (Arena and Depot); Estuaire remains available for development validation only.

## Actual quality selection

The existing six presets, Custom, capability checks, resolution limits and hardware-fallback reporting remain authoritative.
Additional map shading details are driven by the **applied** shading group, including when the player switches presets or changes Custom.
Post-process bloom follows the independently applied post-process group. No dynamic resolution, hardware cap, hidden quality reduction or automatic frame limit is added.

| Applied shading | Map presentation |
| --- | --- |
| 0 (Ultra performance) | No optional High/Ultra workmanship. Eligible Estuaire non-Nanite standard shapes use the lightweight existing lit material, with the same palette and team markings preserved. |
| 1 (Performance) and 2 (Balanced) | Earlier panels, materials and landmarks, without optional workmanship. Balanced remains the first-install default. |
| 3 (High / Very High) | The two existing engine presets retain their distinct AA / GI / reflection values. Added passive upper architectural detail, compatible original PBR slab/stone finishes, original hall cloud-sky material on Estuaire. |
| 4 (Ultra) | Additional fine connections, enhanced normal detail and existing highest supported engine settings. |
| Custom | The actual shading group determines these variants, not post-processing or the name of the configuration. |

Arena keeps its original cover and training-complex palette; upper perimeter service structures use original PBR metal.
Depot keeps its original railway hall, brick, glazing, track, lights and layout; new passive trays follow the roof.
Estuaire keeps its seawall, teal turbine, salt concrete and tidal character. Additional service mains sit beneath the hall roof.
A small shadow-gamma adjustment was attempted on the darker Balanced shade in Estuaire; the capture below does not establish that it improved the sampled region. The issue stays open.

All optional geometry is transient, local and batched, with no collision, overlap, navigation, shadow casting or ray-traced occlusion.
It sits above playable headroom or outside the perimeter. Existing cover, spawn positions, routes, player models, team information and collision assets are unchanged.
All material and sky resources were already present in the repository; no external source or asset was imported, and no provenance or licence file was changed.

The new FPS limit and synchronisation controls are explicit player choices, preserved across presets. Legacy profiles without these choices preserve their engine settings.
The configuration is saved and restored independently of art quality. The existing benchmark uncaps its own run.

## Verified technical evidence

One Windows 10 PC (i5-4670K / GTX 1070), UE 5.8.4. Final code e17215d; both Win64 Development targets succeeded.
The complete RIXE.* suite passed **129/129**, including:
- RIXE.SceneDetail.Passive
- RIXE.SceneDetail.QualityLayers (all shading groups, return to 0, passivity and headroom)
- RIXE.SceneDetail.MaterialQuality (lightweight / base / detailed switching, Custom independence, Ultra-only enhancement)
- RIXE.GraphicsPresets.FramePacing (old profiles, persistence and explicit choice)

CompileAllBlueprints: 0 errors, 0 warnings, 0 failed-to-load Blueprints. 272 portable tests and split_spec.py check passed.
The local generator smoke tests were skipped (numpy/PIL absent); GitHub CI passed.
An intermediate game-only compilation found the editor-only IsNaniteEnabled call. Final code checks runtime render data and was rebuilt and retested on both targets.

## Visual review and performance

A single Play-In-Editor session used the same map/camera locations from `Tools/rixe_map_shots.py` (temporary extension in `Saved/rixe_map_finish_shots.py`), with an isolated user profile. None of the maps were saved. All 24 requested 1600x900 screenshots completed, including fixed hall/quay/lock views on Estuaire, the hall on Depot, and centre/top on Arena, at Ultra performance, Balanced, High and Ultra. The screenshots and `shots.log` are local evidence under `Saved/MapFinishShots/`; `SHA256SUMS.txt` records the captures. The camera positions are matched, but bots move and temporal effects differ, so these are visual review shots, not pixel-exact performance comparisons.

- Estuaire Ultra hall and lock: existing teal turbine, railings and waterfront preserved; clouds, surface patina, PBR slab grooves, and sun/shade are visible. Ultra fine normal detail is clearer, but the jump from High to Ultra is subtle in some views; large wall panels remain simple. Ultra performance keeps the map readable but intentionally flatter and softer.
- Depot Ultra hall: pronounced roof shadows, wet floor reflections, warm lit brick and fine metal surfaces; Ultra performance keeps brick, the railway layout, cover and architectural silhouette without the high-end shading.
- Arena Ultra top: new upper service spine, brackets and fastener plates clearly appear above the existing route; the same sky, numbered walls, pickups and cover remain in Ultra performance. Better shadows and sharper detail distinguish the tiers, although several large panels are still clean and repetitive.
- Estuaire Balanced shadow visibility is **not improved in the sampled image**: fixed hall region x170--490/y410--480 (4-pixel stride, mean sRGB luminance on 0--255) was 122.5 in the earlier before image, 68.8 in the prior after image, and 67.7 now. This single region is not the earlier report's ROI. Do not mark the Balanced shadow readability issue resolved; a further targeted lighting pass is needed.

Runtime logs confirm the selected groups and engine-applied values. In Ultra all 11 scalability groups were 4 and screen percentage 100%; the GTX 1070 explicitly reports no supported hardware ray tracing and uses the existing software Lumen fallback. Ultra performance requests/applies shadows/GI/reflections/post-processing/shading 0 and screen percentage 75%. These are capability-aware settings, not hidden preset downgrades.

A short exploratory sweep at the first fixed camera of each map used `rixe.gfx.Sweep 8` (8 seconds per preset, first second discarded) in the editor, with FPS limit/VSync disabled for that isolated run. Average FPS / 1% low FPS:

| Map | Ultra performance | Performance | Balanced | High | Very High | Ultra |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Estuaire | 39.6 / 27.2 | 34.6 / 19.2 | 34.8 / 23.1 | 29.6 / 17.4 | 36.1 / 20.8 | 33.9 / 20.9 |
| Depot | 39.2 / 27.9 | 40.4 / 24.2 | 41.5 / 27.5 | 35.5 / 20.3 | 35.1 / 24.2 | 25.6 / 15.3 |
| Arena | 34.8 / 20.7 | 27.5 / 13.0 | 29.4 / 16.4 | 32.8 / 20.3 | 29.7 / 20.4 | 19.7 / 10.5 |

The sweep includes the editor overhead, changing bots and streaming; the ordinary viewport was not a controlled 1080p packaged run. The brief samples are not monotone and cannot establish a frame-time budget or an improvement versus prior packaged reference runs. Largest observed frame time across the sweeps was 866.03 ms. Do not compare these numbers directly to earlier packaged benchmark averages; the next step is a matching packaged A/B run with the actual player menu on each supported hardware tier.

The screenshots demonstrate working tier differences, not certified AAA quality. Owner visual acceptance, a further art pass for wall/prop detail and the Balanced shadows, full-match/performance regression in an exact package, and other hardware validation remain open.

The exact public/previous private ZIPs do not include this change; no new ZIP has been published.
No other GPU, clean Windows, physical controller or human acceptance test has been performed.

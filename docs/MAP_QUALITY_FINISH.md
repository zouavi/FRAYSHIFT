# Map quality finish and frame pacing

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

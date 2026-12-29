# Estuaire | isolated prototype

Branch codex/estuaire, base 3a2eeb6. No menu, map rotation, cook list, or graphics subsystem changes.
Run the editor console command `py D:/RixeEstuaire/Tools/rixe_estuaire.py` in a fresh copy with no existing
Estuaire map. Wait for "Estuaire saved". The full editor must remain open for the Recast actor.
Use the existing game mode via `UnrealEditor fps.uproject /Game/Rixe/Maps/Lvl_RixeEstuaire?listen -game`
with a fresh private -UserDir, never a player's real profile. PIE retains editor scalability.

## Finished look (25 December 2026, code 1370368)

The level file is unchanged. The game dresses and lights Estuaire when the map starts, on a host and
on a client that joins (`RixeSceneDetail.cpp`, `RixeArtDirection.cpp`): panelled concrete and plates,
a sea and a horizon without the gap line, lamps, pipes, gate and machinery detail, a low warm sun with
finer shadows, more sky light in the shade. The parts have no collision, no effect on navigation and
cast no shadow, so walls, cover, routes and starts are those of the approved level.

- `rixe.art.Detail 0` hides the added parts. Started with `-dpcvars=rixe.art.Detail=0` the map stays
  exactly as its file: use that as the reference for pictures and frame times.
- `Tools/rixe_map_shots.py` has eight fixed Estuaire cameras; the before and after pictures come from it.
- `RIXE.SceneDetail.Passive` checks that no added part enters the nine play spaces of the map.
- Estuaire is still outside the menu and the rotation: version 1.0 is approved with Arena and Depot only
  (`DECISIONS_PC_SCOPE_2026-12-12.md`).

Current frame times: [ESTUAIRE_PERFORMANCE.md](ESTUAIRE_PERFORMANCE.md). Matches and balance:
`Estuaire-Bilan-Equilibre.md`. The sections below describe earlier states.

## Hall revision (01ba5eb)

The original solid guard is now an open rail with the same 95 cm height. Physical
bars, posts and kick plate replace the solid collision. Pump motors, turbine
collar, wall trim and a louvre use existing primitives and materials. The new
level hash received owner approval on 20 December 2026. The previous eight-file clearance below is historical.

The first live edit without a navigation rebuild stalled all probes. After
replacing the temporary invisible guard with physical bars and rebuilding paths,
36/36 reached their goals but the short combat sample missed the gallery.
For the saved revision we ran the generator's PREVIEW_HALL upgrade on the original
level, issued BUILD PATHS, waited for the editor and saved only the current level.
A fresh editor reload (Saved/HallReload/game.log) reached 36/36 again. All 38
observed game bots left spawn and the three central crossings were observed.
The PIE test now allows up to 150 s to see all routes, retaining the 17 s limit per
probe. The final run finished in about 55 s. Editor startup still printed the
same 20 generic AutomationTest condition errors as Play3, before PIE.

Seven fixed-view PIE shots in Saved/HallReload/Saved/Screenshots/WindowsEditor
cover Custom, Balanced, UltraPerformance, Performance, High, VeryHigh and Ultra
in that order. The lower hall is visible between rails. Glazing remains bright.
These explicit selections do not revalidate every profile at cold start.

The separate Balanced-HallUpdate standalone 1080p host verified Balanced at
startup, scale 75%, and crossed the gallery. The full 60 s sample includes
stationary time. Mean 68.5 FPS, low 1% 30.9 FPS, two frames over 50 ms
(62.1 and 211.7 ms), game thread mean/p95 14.56/17.54 ms, GPU mean 6.17 ms.
Both teams left spawn but only hall crossings were detected for combat bots
in this standalone log. A separate 150 s standalone check on 01ba5eb
(Saved/Review01ba5eb/Balanced/game.log) loaded saved Balanced at 1080p.
Tools/check_estuaire_bots.py confirmed both teams exited and distinct bot
IDs reached the hall (89), quay (3) and gallery (5) over successive lives.
This was a coverage check only. Profile the stalls before release. Earlier traversal numbers apply to the previous level only.

## Origin and scope

Codex working for the project owner. Original 64 by 44 m layout, shapes, colours and tests.
Python editor helpers adapted from Tools/rixe_mapgen.py at the base revision.
Generated outputs in Content/Rixe/Maps are Lvl_RixeEstuaire.umap and Estuaire/MI_Estuaire_{Salt,Wet,
Iron,Teal,Brass,Red,Blue}.uasset. Instances inherit M_RixeSurface. Level references engine Cube and
Cylinder, project BP_RixeMatchRules and BP_RixeBotDirector, and engine classes. No imported assets
or new recordings. The owner confirmed rights for the eight original packages on 17 December 2026.
Credit FRAYSHIFT by zouavi under [CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/).
Epic references keep their own terms. See ASSET_PROVENANCE_AUDIT.md and the file-level manifest.

## Startup fix and retest

UGameEngine::Init initializes the standalone game instance before setting bIsInitialized.
UGameUserSettings::ApplyNonResolutionSettings checks this flag before applying scalability.
The subsystem now loads the choice immediately and defers ApplyAndSave to GetOnPostEngineInit
when the engine is still starting. This runs before GEngine->Start. An already initialized engine
keeps the immediate path. PIE, preset values, hardware checks and the map are unchanged.

Windows UE 5.8 fpsEditor Development rebuilt. Seven separate Estuaire -game launches on the GTX 1070,
1920 x 1080 with 19 NPCs, passed Tools/check_estuaire_launch.py. Each log under Saved/StartupFix/KEY
contained one application, with no preset console command. The engine's 11 groups and resolution
scale matched the resolved settings three seconds after possession. The two saved custom configurations
and the selected name survived unchanged.

| Profile | Engine scale | Startup |
| --- | ---: | --- |
| Balanced, first launch | 75% | Pass |
| UltraPerformance | 75% | Pass |
| Performance | 75% | Pass |
| High | 100% | Pass |
| VeryHigh | 100% | Pass |
| Ultra | 100% | Pass |
| Custom, Estuaire87 | 87% | Pass, textures 3 and shadows 1 |

All seven processes exited normally. Existing GameFeatureData and experimental Python toolset
errors also occur in the pre-fix logs. These launches check startup, not performance or packaged
distribution. The original measurements below are retained for comparison.

A separate 64-second launch with a saved Balanced profile also passed. All eight standalone
runs saw exits on both sides, but the bot log checker lacked a gallery crossing even in the
extended run. The separate PIE test (Saved/StartupNav.log) recorded 36/36 controlled arrivals,
33/33 observed NPC exits and all three crossings. This confirms reachability. Frequency of
natural gallery use in standalone play still needs review. No benchmark was accepted.

RIXE automation passed 62/62 after the fix, plus four offline Estuaire tests and 22 repository
tests. Optional generator smoke tests still skipped for missing NumPy and Pillow.

See the [Windows performance diagnostics](ESTUAIRE_PERFORMANCE.md) for all seven profiles and a separate movement test.

## Required checks

- Run python Tools/test_estuaire.py and python Tools/validate_project.py. The path envelopes sample
  nominal walk surfaces, with 55 cm lateral allowance and 235 cm spawn buffers. They do not simulate AI.
- Inspect Recast after cold load. Require complete paths from all twelve starts to the gallery bridge
  (0,-1240,300), hall (0,-700,0) and quay (0,1200,0). Track individual bot positions from each start
  through both gallery turns, the hall bypasses and quay. Reject partial paths, stalls and invalid spawns.
  Test sightlines from both ramp lips and bridge edges, including crouch and jump.
- Start on Balanced. For each saved choice log rixe.gfx.Show and rixe.test.report 2 on launch.
  Run python Tools/check_estuaire_launch.py LOG KEY. For Custom pass --custom with all expected
  Key=Number pairs in the requested log format. Review every requested-to-applied hardware fallback.
  Repeat with two named profiles and check persistence. No map-specific quality controls.
- Use the same gallery threshold camera (-430,-1650,465), yaw 75, pitch -7, then descend into
  the hall and follow both doors to the lock. Compare screenshots and motion at 1920x1080.
  UltraPerformance and Performance must retain route colour and silhouette without reflections.
  Balanced is the baseline. High and VeryHigh need stable penumbrae and wet concrete.
  Ultra needs coherent glazing shadows, readable transitions and stable reflections within hardware limits.
  Custom must preserve each requested option, including disabled effects.
- Follow docs/PHASE2_BENCHMARK.md for matched before/after runs with active bots. Report frame and
  game thread p95, CPU and GPU means, 1% low, spikes above 50 ms, memory and movement. The packaged
  runner only knows Arena and Depot. Do not infer a gain from a smoke test or an idle average (#251).
- Once cleared for menu integration test cold Windows home, match, return and relaunch. Preserve exit logs
  (#296) and test two physical PCs separately. Remaining art and audio work includes lock detail, restrained
  surf, low turbine rumble and metallic gallery footsteps using project-owned synthesis and mix controls.

## Local launch procedure and interpretation

Use one empty user directory per run with the Windows editor executable and the map URL above.
Pass `-windowed -ForceRes -ResX=1920 -ResY=1080 -RenderOffscreen -nosound -unattended`.
Use `-ExecCmds="rixe.test.after 3 rixe.gfx.Show, rixe.test.report 2, set BP_RixeBotDirector_C TeamSize 10, rixe.test.after 1 getall CapsuleComponent RelativeLocation, rixe.test.after 3 getall CapsuleComponent RelativeLocation, rixe.test.after 6 getall CapsuleComponent RelativeLocation, rixe.test.after 9 getall CapsuleComponent RelativeLocation, rixe.test.after 12 getall CapsuleComponent RelativeLocation, rixe.test.after 14 quit"`.
The first launch creates the default graphics.json in the test profile. For subsequent cold launches
copy that file to the next private profile and change only Preset to a key from ERixeGraphicsPreset.
For Custom, also change Values. Never overwrite a real profile or select a preset via console
to make a cold-start test pass. Check the logged resolution independently.

Run `python Tools/check_estuaire_bots.py LOG1 LOG2 ...` with one complete match excerpt per file.
This requires observed exits on both sides on every run and combined evidence of all three crossings.
Only tracked NPCs first seen in spawn count. The samples cannot establish the exact PlayerStart.
For that separate check run `py D:/RixeEstuaire/Tools/estuaire_pie.py` with the map open in the editor
outside PIE. The script starts PIE, samples actual match NPCs and also sends unarmed AI-controlled
test characters from every start to each crossing. Record both results separately. The probes
interfere with normal play, so never use this session for a benchmark.

## Before the startup fix, 17 December 2026

Map and checks at 040e5f5 on UE 5.8, GTX 1070. fpsEditor Development built successfully
(existing C4996 in RixeAudio.cpp). The initial editor query immediately after generation returned
0/36. The game recreated the dynamic mesh with 105 rather than 3 max tiles. Treat the saved
editor mesh and runtime navigation separately.

Seven independent -game listen hosts reported 1920 x 1080. Logs under Saved/Launch/KEY/game.log
are local only. All seven exited normally. The map and profile names were correct. Each engine
report showed all eleven groups at 3 and ResolutionScale=0% (a reported setting, not measured
pixel coverage). No launch satisfied the strict comparison. Gameplay NPCs exited both sides in
each run. Counts below are distinct tracked NPCs seen in the central band of each lane after
a spawn observation. Zero means no crossing observed in these short samples.

| Key | Resolved scale | Startup comparison | Hall | Quay | Gallery |
| --- | --- | --- | ---: | ---: | ---: |
| Balanced | 75 | Failed | 4 | 6 | 0 |
| UltraPerformance | 75 | Failed | 13 | 0 | 0 |
| Performance | 75 | Failed | 8 | 4 | 0 |
| High | 100 | Failed | 7 | 0 | 1 |
| VeryHigh | 100 | Scale unconfirmed, groups matched | 2 | 6 | 0 |
| Ultra | 100 | Failed | 5 | 2 | 0 |
| Custom | 87 | Failed | 0 | 0 | 0 |

Custom used a disposable profile with Balanced values except Textures 3 and scale 87. The
requested log retained those options. The engine still reported Shadows 3 instead of 1.
Investigate startup order separately. URixeGraphicsSubsystem::Initialize calls ApplyAndSave
before play. UGameUserSettings::ApplyNonResolutionSettings checks GEngine->IsInitialized()
before applying scalability. This is a lead, not an established cause. Do not reapply settings
from a level script. Retest in a packaged Development build. The game also logged a GameFeatureData
asset-manager rule error. No benchmark, motion comparison or visual sign-off follows from these runs.

### Separate PIE movement and explicit selection checks

The first synchronous navigation query during PIE returned 36 complete paths but also triggered
a NavigationSystem class-default-object ensure in the Python test. An initial helper name and a
camera helper were also corrected. Final probe code avoids the static query entirely by sending
AI characters with partial paths disallowed. Saved/Play3.log shows 36/36 arrivals, 12 starts
and 3 goals, with no repeated ensure. Of 38 distinct game NPCs observed near spawn, 34 were
observed leaving and all three crossings were seen. The other four are unresolved, including
possible deaths and late spawns. These counts are separate from the 36 controlled arrivals.

In a private PIE profile, select Custom first with the saved values above, then Balanced,
UltraPerformance, Performance, High, VeryHigh and Ultra via the existing rixe.gfx.Preset command.
All seven engine reports matched the 11 resolved groups and scale after explicit selection.
Hardware ray tracing was unavailable. Captures are local under Saved/EstuaireCaptures/KEY.png
(1014 x 550 PIE viewport, 4 s after selection, camera approximately -299,-1115,466,
pitch -14, yaw 75). These are not the 1080p launch runs. The turquoise casing and brass ring
remain readable. The bright clerestory clips, concrete is still plain, and the solid railing
hides the lower hall from further back. Review the gallery approach in motion before final art.
The registry reported no direct package dependency on Arena, Depot or the lobby.

### Repository checks

Windows editor automation RIXE passed 62/62. CompileAllBlueprints reported 0 errors,
0 warnings and 0 load failures. Static validation passed with 22 tests. Its optional
generator smoke tests skipped because the bundled Python lacks numpy and Pillow.
The four Estuaire offline tests passed. The original launch check failed for all seven profiles.
No packaged game build, two-PC test, home loop, release, push or pull request.

# Estuaire | isolated prototype

Branch codex/estuaire, base 3a2eeb6. No menu, map rotation, cook list, or graphics subsystem changes.
Run the editor console command `py D:/RixeEstuaire/Tools/rixe_estuaire.py` in a fresh copy with no existing
Estuaire map. Wait for "Estuaire saved". The full editor must remain open for the Recast actor.
Use the existing game mode via `UnrealEditor fps.uproject /Game/Rixe/Maps/Lvl_RixeEstuaire?listen -game`
with a fresh private -UserDir, never a player's real profile. PIE retains editor scalability.

## Origin and scope

Codex working for the project owner. Original 64 by 44 m layout, shapes, colours and tests.
Python editor helpers adapted from Tools/rixe_mapgen.py at the base revision.
Generated outputs in Content/Rixe/Maps are Lvl_RixeEstuaire.umap and Estuaire/MI_Estuaire_{Salt,Wet,
Iron,Teal,Brass,Red,Blue}.uasset. Instances inherit M_RixeSurface. Level references engine Cube and
Cylinder, project BP_RixeMatchRules and BP_RixeBotDirector, and engine classes. No imported assets
or new recordings. Hashes recorded in the manifest under BLOCKED_PENDING_VERIFICATION. The map also serializes
the default Arena URL like Depot. Verify asset dependencies and rights before redistribution.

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

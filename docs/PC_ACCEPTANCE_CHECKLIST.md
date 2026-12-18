# Windows acceptance checklist

Review baseline: `main` / `jeu-unreal` at `be09d93`, 18 December 2026. See the [approved PC scope](../DECISIONS_PC_SCOPE_2026-12-12.md), [phase criteria](../spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md) and [evidence log](../SUIVI_PHASES_RIXE.md). This is a working checklist, not a phase sign-off.

## Do not repeat or count twice

- Public test.9 (`c01a10d`) is a **Development** build. The owner reported a successful direct-IP connection and reconnection after a match restart on two physical PCs on the same LAN. This is partial #250 evidence, not a pass by private code, between networks, or a full combat pass. No raw owner logs are included here.
- The home menu is on `main` and was checked on one PC. The newer Gun Game rules are also on `main`; the HUD/hosting controls are in [PR #346](https://github.com/zouavi/FRAYSHIFT/pull/346), not in test.9 or the reviewed `main`.
- Gun Game editor and loopback results are not packaged-game evidence. The packaged kill XP/level checks on one PC landed in [PR #342](https://github.com/zouavi/FRAYSHIFT/pull/342), not a pass on two PCs.
- The 578 source packages in this baseline match the source inventory checks. This is not clearance for an open branch, local-only revisions or the cooked contents of a future ZIP.

## Remaining work in order

| Gate | Next verifiable action | Close only when |
|---|---|---|
| Distribution and provenance | Check source and final contents of the exact next candidate with the [package provenance diagnostic](PACKAGE_PROVENANCE_CHECK.md) and [ZIP preflight](WINDOWS_ZIP_PREFLIGHT.md). | The complete cooked inventory, including IoStore where present, notices and rights for the exact distributed files are verified. No release on a partial or inconclusive result. |
| [#296](https://github.com/zouavi/FRAYSHIFT/issues/296) stability and [#250](https://github.com/zouavi/FRAYSHIFT/issues/250) networking | [Run the private-code test](TWO_PC_TEST.md) on Depot first on the same box, then over two networks. Play through combat, finish the match, confirm restart, disconnect and rejoin. | Both PCs agree on the result; log the exact build, topology and evidence. If either game closes early, stop, preserve both logs and note the exit times, status and Windows events or dumps if present. A non-reproduction is not a fix. |
| [#251](https://github.com/zouavi/FRAYSHIFT/issues/251) CPU and frame pacing | Compare equivalent Balanced runs on Arena and Depot using the [benchmark protocol](PHASE2_BENCHMARK.md). | Average game-thread time is at most 8 ms and p95 at most 10 ms with the same scenario. [PR #333](https://github.com/zouavi/FRAYSHIFT/pull/333) is partial and needs hit-registration verification before merge. |
| [#254](https://github.com/zouavi/FRAYSHIFT/issues/254) restore and [#255](https://github.com/zouavi/FRAYSHIFT/issues/255) XP | With disposable profiles, verify export/import on PC B and compare XP and level after real matches on both machines. | Restore survives restart, rejects a bad password or damaged copy without replacing valid data, and XP/level match server-credited results. |
| [#257](https://github.com/zouavi/FRAYSHIFT/issues/257) clean Windows candidate | Use a real Shipping package identified by SHA. Start it on clean Windows and check menu, match, return and relaunch before any rollout. | Record the clean machine, compatibility results, permissions, final approved archive checksum and rollback notes. Test.9 and Development console commands do not count. |
| [#262](https://github.com/zouavi/FRAYSHIFT/issues/262) Gun Game | Try the mode from the real hosting menu in a packaged build. Check the sequence, a final-weapon win, timer result, restart and eight-player cap in a separate run. | Results, HUD and board agree across clients; remaining rules in the [approved mode decision](../DECISIONS_GUN_GAME_2026-12-15.md), including fall/suicide and rejoin, are checked. Loopback alone is insufficient. |
| [#258](https://github.com/zouavi/FRAYSHIFT/issues/258), [#263](https://github.com/zouavi/FRAYSHIFT/issues/263), [#293](https://github.com/zouavi/FRAYSHIFT/issues/293) feel, readability and finish | Play and judge audio/input; check selected ally/enemy colours in light and shadow; capture matched eye-level before/after views on Arena, Depot and the range as applicable. | Owner accepts game feel/readability; changes preserve visibility and pass the performance comparison. |
| [#253](https://github.com/zouavi/FRAYSHIFT/issues/253) dedicated server | Owner decides whether the community executable is in the initial release; only then obtain the authorized engine source if needed. | If in scope: build and verify the dedicated target from separate networks. If deferred: record the decision; do not mark phase 4 complete on listen-host evidence. |

PC 1.0 also requires final integration, installation/recovery checks, and owner acceptance. Estuary, Steam Deck, consoles and the browser port are not current Windows 1.0 blockers.

## Minimal evidence to keep

For each run, keep a local record: date, build SHA and configuration, map and preset, host/client roles, network topology, steps with pass/fail/not run, and the next action. Use distinct test directories. Share only redacted excerpts: no IPs, codes, passwords, backup files, raw logs or user paths in GitHub.

# Windows acceptance checklist

Review baseline: `main` / `jeu-unreal` at `be09d93`, 18 December 2026. See the [approved PC scope](../DECISIONS_PC_SCOPE_2026-12-12.md), [phase criteria](../spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md) and [evidence log](../SUIVI_PHASES_RIXE.md). This is a working checklist, not a phase sign-off.

## Do not repeat or count twice

- Public test.9 (`c01a10d`) is a **Development** build. The owner reported a successful direct-IP connection and reconnection after a match restart on two physical PCs on the same LAN. This is partial #250 evidence, not a pass by private code, between networks, or a full combat pass. No raw owner logs are included here.
- The home menu is on `main` and was checked on one PC. The newer Gun Game rules are also on `main`; the HUD/hosting controls are in [PR #346](https://github.com/zouavi/FRAYSHIFT/pull/346), not in test.9 or the reviewed `main`.
- Gun Game editor and loopback results are not packaged-game evidence. The packaged kill XP/level checks on one PC landed in [PR #342](https://github.com/zouavi/FRAYSHIFT/pull/342), not a pass on two PCs.
- The 578 source packages in this baseline match the source inventory checks. This is not clearance for an open branch, local-only revisions or the cooked contents of a future ZIP.

## Phase exit criteria: what can be verified without the development PC?

This table maps the [acceptance criteria in section 12.2](../spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md#122-chronologie-générale-par-phases-et-critères-de-passage) to the next evidence. It does not change the specification, approved scope or sign-off. “Off-PC” can include automated checks and, if provisioned and authorized, other Windows test machines. GitHub's static checks are not Unreal runtime evidence.

| Phase | Can advance off-PC now | Remaining evidence for sign-off |
|---|---|---|
| 0 — Repository and baseline | Continue Git, secrets, licence inventory and reproducibility checks. | Already validated for the baseline. Each new release still needs its own review. |
| 1 — First playable Windows build | Maintain the repeatable verification procedure and test-build links. | Already validated as the first playable loop. That is not Shipping or PC 1.0 validation. |
| 2 — Combat and network | Review combat and replication changes; run portable harness tests; prepare log comparison and matched performance captures. | Packaged combat on the pilot map, actual clients on distinct machines and networks, and repeatable CPU/frame pacing evidence. Direct-IP LAN already passed; keep #296 open unless resolved with evidence. |
| 3 — Local identity and private join | Review the local-only data paths, both code formats and the privacy/no-account requirements. | Restart persistence for profile/friends, real friend-code and private-session-code flows, and client privacy checks on the target topology. |
| 4 — Hosting | Check dedicated target configuration, operator documentation, favourites flow and packaging prerequisites. | For phase completion: authorized Unreal source as required, a real dedicated build and operator/multi-network test. A listen host is not that evidence. The 12 Dec owner decision permits deferring the dedicated executable from initial PC scope if engine source is unavailable. |
| 5 — Progression and recovery | Review save format and tests; prepare transfer cases with disposable profiles and expected XP. | Complete encrypted restore on another Windows PC; survival of valid state through restart/update, bad input, interrupted writes, conflicts and reset; match-credited progression across real clients. |
| 6 — Quality and alpha | Run portable checks, prepare notices, review exact assets and rehearse ZIP verification; audit a supplied candidate without needing the owner's PC. | Measured performance on real configurations, reviewed exact cooked inventory, clean Windows Shipping smoke and release evidence. |
| 7 — Windows PC 1.0 | Trace each in-scope feature, anomalous result and required check to evidence. Keep unfinished expansion work separate. | Reproducible, installable final candidate; real functional, network, compatibility, installation and recovery tests; rights cleared and formal owner validation. |
| 8 — Steam Deck | Keep the approved dependencies and criteria visible. | Do not start platform-specific implementation before formal PC validation. |
| 9 — Consoles | Keep the approved dependencies and criteria visible. | Starts after the PC and Steam Deck milestones in the order defined by the specification. |

## Remaining work in order

| Gate | Next verifiable action | Close only when |
|---|---|---|
| Distribution and provenance | Check source and final contents of the exact next candidate with the [package provenance diagnostic](PACKAGE_PROVENANCE_CHECK.md) and [ZIP preflight](WINDOWS_ZIP_PREFLIGHT.md). | The complete cooked inventory, including IoStore where present, notices and rights for the exact distributed files are verified. No release on a partial or inconclusive result. |
| [#250](https://github.com/zouavi/FRAYSHIFT/issues/250) networking | [Run the private-code test](TWO_PC_TEST.md) on Depot first on the same box, then over two networks. Play through combat, finish the match, confirm restart, disconnect and rejoin. | Both PCs agree on the result; log the exact build, topology and evidence. If either game closes early, keep the case open and collect the evidence below. |
| [#296](https://github.com/zouavi/FRAYSHIFT/issues/296) intermittent client exit | Preserve both logs, identify the process that actually stopped, and note the exit times, status and Windows events or dumps if present. | The failure is explained and a fix passes the relevant regression tests. A successful network run or failure to reproduce is not a fix. |
| [#251](https://github.com/zouavi/FRAYSHIFT/issues/251) CPU and frame pacing | Compare equivalent Balanced runs on Arena and Depot using the [benchmark protocol](PHASE2_BENCHMARK.md). | Average game-thread time is at most 8 ms and p95 at most 10 ms with the same scenario. [PR #333](https://github.com/zouavi/FRAYSHIFT/pull/333) is partial and needs hit-registration verification before merge. |
| [#254](https://github.com/zouavi/FRAYSHIFT/issues/254) restore and [#255](https://github.com/zouavi/FRAYSHIFT/issues/255) XP | With disposable profiles, verify export/import on PC B and compare XP and level after real matches on both machines. | Restore survives restart, rejects a bad password or damaged copy without replacing valid data, and XP/level match server-credited results. |
| [#257](https://github.com/zouavi/FRAYSHIFT/issues/257) clean Windows candidate | Use a real Shipping package identified by SHA. Start it on clean Windows and check menu, match, return and relaunch before any rollout. | Record the clean machine, compatibility results, permissions, final approved archive checksum and rollback notes. Test.9 and Development console commands do not count. |
| [#262](https://github.com/zouavi/FRAYSHIFT/issues/262) Gun Game | Try the mode from the real hosting menu in a packaged build. Check the sequence, a final-weapon win, timer result, restart and eight-player cap in a separate run. | Results, HUD and board agree across clients; remaining rules in the [approved mode decision](../DECISIONS_GUN_GAME_2026-12-15.md), including fall/suicide and rejoin, are checked. Loopback alone is insufficient. |
| [#258](https://github.com/zouavi/FRAYSHIFT/issues/258), [#263](https://github.com/zouavi/FRAYSHIFT/issues/263), [#293](https://github.com/zouavi/FRAYSHIFT/issues/293) feel, readability and finish | Play and judge audio/input; check selected ally/enemy colours in light and shadow; capture matched eye-level before/after views on Arena, Depot and the range as applicable. | Owner accepts game feel/readability; changes preserve visibility and pass the performance comparison. |
| [#253](https://github.com/zouavi/FRAYSHIFT/issues/253) dedicated server | Owner decides whether the community executable is in the initial release; only then obtain the authorized engine source if needed. | If in scope: build and verify the dedicated target from separate networks. If deferred: record the decision; do not mark phase 4 complete on listen-host evidence. |

PC 1.0 also requires final integration, installation/recovery checks, and owner acceptance. Estuary, Steam Deck, consoles and the browser port are not current Windows 1.0 blockers.

## Public alpha: evidence required by spec §15

Source: [the eight public-alpha requirements](../spec/015-conditions-minimales-d-une-alpha-publique.md).

Use one release-candidate record (source commit, configuration and ZIP SHA-256). Earlier runs can guide testing, but do not validate a different build. Record each row as pass, fail or not run, with an evidence link. This is the alpha gate, not Windows 1.0 acceptance.

| §15 requirement | What to keep for the release decision |
|---|---|
| Hosting and joining documented and tested on multiple networks | Link the [player hosting guide](PLAYER_HOSTING.md) and record results from the [two-PC procedure](TWO_PC_TEST.md) on the same LAN and on distinct networks. The reported direct-IP test.9 run covers only Arena on the same LAN. |
| Leaving and reconnecting tested | Record deliberate disconnect/rejoin and recovery after match restart as separate outcomes. Distinguish an intentional exit from the intermittent client closure in [#296](https://github.com/zouavi/FRAYSHIFT/issues/296). |
| Server-validated combat and scoring | In a packaged match, compare host and guest observations of damage, eliminations, respawns and final scores. A connection-only run or a solo performance capture does not qualify. |
| No secrets in the repository | Record the Gitleaks result for the exact source commit. Review the staged archive separately for private data; do not attach raw player logs as evidence. |
| Shipping starts on clean Windows | Record the result for [#257](https://github.com/zouavi/FRAYSHIFT/issues/257) on the exact Shipping candidate. A ZIP-structure pass and a launch on the development PC are not substitutes. |
| Initial maps balanced | Keep playtest notes for Arena and Depot covering both sides or spawn groups, including any repeated spawn pressure or one-sided routes. Performance captures alone do not demonstrate balance. |
| Redistribution rights verified | Tie provenance, notices and any owner approvals to the complete cooked contents of the exact candidate. Stop on unknown or unapproved files. |
| Player-hosting limits clearly stated | Check the player-facing notes explain that the host's PC runs the match, there is no central matchmaking or relay, and some networks cannot accept direct incoming connections. |

## Minimal evidence to keep

For each run, keep a local record: date, build SHA and configuration, map and preset, host/client roles, network topology, steps with pass/fail/not run, and the next action. Use distinct test directories. Share only redacted excerpts: no IPs, codes, passwords, backup files, raw logs or user paths in GitHub.

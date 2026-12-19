# PC completion plan — working directive

**Evidence updated 18 December 2026.** The 12 December work order and approved scope are unchanged:
[spec/012](../spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md) and the owner decision records stay authoritative.
Evidence lives in [the phase table and evidence by criterion](../SUIVI_PHASES_RIXE.md#3-état-des-phases). Open work is tracked in the
[GitHub milestones](https://github.com/zouavi/FRAYSHIFT/milestones).

**Goal:** the validated, complete Windows PC version (phase 7). Steam Deck and consoles start only after that.

For the Phase 2 graphics measurements, use the [Windows performance validation procedure](PHASE2_BENCHMARK.md).

## 1. Where each phase stands

| Phase | Evidence so far | Missing before it can be validated |
|---|---|---|
| 2 Combat and network | Server-side combat fixes, bots, movement, doors; packaged listen/restart checked on both maps over one-PC loopback ([#280](https://github.com/zouavi/FRAYSHIFT/pull/280)); the owner reports test.9 direct-IP join and reconnect after restart on the same LAN | Private-code, combat and cross-network coverage remain. Reduce game-thread average and p95 on both maps ([#251](https://github.com/zouavi/FRAYSHIFT/issues/251)) |
| 3 Local identity and connection | Local profile, friends, connection code, pseudonym; legacy EOS integration removed ([#271](https://github.com/zouavi/FRAYSHIFT/pull/271)) | Validate direct code-based connections on two physical PCs, using separate networks for test B ([#250](https://github.com/zouavi/FRAYSHIFT/issues/250)) |
| 4 Community hosting | Listen host, favourite servers, kick and ban, server target and guide | [Test a dedicated executable](https://github.com/zouavi/FRAYSHIFT/issues/253) with clients from several networks. See the conditional PC scope below. |
| 5 Local progression | Versioned saves, encrypted export, reset and career stats; kill, match and win XP, level crossing and the level screen checked in a packaged build on one PC (SUIVI 171, 177) | Restore on a second PC ([#254](https://github.com/zouavi/FRAYSHIFT/issues/254)) and verify XP in real matches across two machines ([#255](https://github.com/zouavi/FRAYSHIFT/issues/255)) |
| 6 Quality and alpha | Graphics presets, benchmark, packaged Development build; Shipping package of `2fab8a8` built and started on the development PC (SUIVI 173); read-only security review (SUIVI 172) | [Shipping build on a clean machine](https://github.com/zouavi/FRAYSHIFT/issues/257) (Windows Sandbox is no longer installed on the development PC, SUIVI 173) and measurements on other hardware |
| 7 Complete PC version | Scope approved on 12 December | Finish and test every retained feature, then obtain formal acceptance |

Only phases 0 and 1 are formally validated. The [acceptance checklist](PC_ACCEPTANCE_CHECKLIST.md) distinguishes the tests already reported from each remaining ticket.

## 2. Work order

One main item at a time (spec 12.1). Each item ends in a merged PR with evidence.

1. **Work in flight has landed in source:** XP and levels, server moderation, chosen sounds and sound indicator, and the performance baseline tool. This is not a sign-off on real-match, two-PC or listening tests.
2. **Legacy EOS removal landed** ([#271](https://github.com/zouavi/FRAYSHIFT/pull/271), rollback tag `eos-last`). The legacy EOS SDK DLL is absent from the test.3 ZIP. One-PC loopback cannot validate direct hosting across networks.
3. **Performance and stability.** [#251](https://github.com/zouavi/FRAYSHIFT/issues/251) is open. With 20 pawns, the medians of three runs (game-thread average / p95) were 11.58 / 14.06 ms on Arena and 11.13 / 13.32 ms on Depot against 8 / 10 ms targets (SUIVI §170). Median frame p95 (14.81 and 13.52 ms) and GPU time were within budget on both maps. Compare like-for-like captures before accepting a CPU change. Recheck [bot movement](https://github.com/zouavi/FRAYSHIFT/issues/292) (issue closed on 15 December after #308; SUIVI 157 still says open) and the [early client exit](https://github.com/zouavi/FRAYSHIFT/issues/296) (Arena and Depot, SUIVI 165 and 169) separately.
4. **Two-PC evidence:** resume with Dépôt by private code on the same box, then repeat across networks. Do not repeat the successful test.9 Arena direct-IP case as the next task. Check encrypted restore on the second PC separately. A VM can be useful for troubleshooting but does not replace two physical machines.
5. **Arena / Depot map choice has landed** ([#274](https://github.com/zouavi/FRAYSHIFT/pull/274)). Both remain in the approved PC scope. Menu hosting was checked over loopback on one PC, not between two separate PCs.
6. **Shipping validation remains open.** Use a real Shipping candidate on a clean Windows system, verify the exact final archive and rights, then consider a new pre-release (see [#257](https://github.com/zouavi/FRAYSHIFT/issues/257)).
7. **PC 1.0 features.** [Gun Game](https://github.com/zouavi/FRAYSHIFT/issues/262) has core rules merged and one-PC editor tests; HUD/hosting controls are separate in [#346](https://github.com/zouavi/FRAYSHIFT/pull/346), and packaged end-to-end testing is pending. Crosshair settings and team colours are already in source (SUIVI §§153–154). The [home menu](https://github.com/zouavi/FRAYSHIFT/pull/335) was checked locally on one PC. Verify menu navigation in a package, [colour readability](https://github.com/zouavi/FRAYSHIFT/issues/263) under different lighting and [map finishes](https://github.com/zouavi/FRAYSHIFT/issues/293).

May run beside the main item because they are independent and reversible: documentation, GitHub upkeep,
updates to the free showcase website (spec 83, owner review before publishing).

## 3. Needed from the owner

- [x] Direct-IP join and reconnect after restart on Arena, test.9, same LAN (owner report).
- [ ] Run [the remaining two-PC tests](TWO_PC_TEST.md), starting with private code on Dépôt, then box + 5G or another separate network.
- [ ] Judge the sounds and the mouse and keyboard feel in the latest build.
- [x] Approve the PC 1.0 scope below (12 December 2026).
- [ ] Dedicated server: link an Epic account to GitHub for the free engine source, or move the executable after 1.0.
- [ ] Review future website changes before publication.

## 4. PC 1.0 scope — approved by the owner on 12 December 2026

The specification holds 89 sections, including a co-op campaign, tournaments and more than a dozen modes.
Spec 12.2 (phase 7) allows features to be marked as post-release updates. Nothing below is removed.
Record: [DECISIONS_PC_SCOPE_2026-12-12.md](../DECISIONS_PC_SCOPE_2026-12-12.md).

| In 1.0 | After 1.0 |
|---|---|
| Team deathmatch and Gun Game (spec 52) | Other modes (spec 48, 49, 51, 53, 54, 57–59, 78, 82, 84) |
| Two maps: Arena and Depot | Third map and further maps |
| Local profile, friends, connection code, listen host, moderation | Tournaments, clan wars, spectating, replays |
| Local saves, export, XP and levels | Co-op campaign (spec 50), referral (spec 74) |
| Settings: keys, FOV, graphics, sound, crosshair, team colours (spec 88) | Text translation (spec 62), stream mode (spec 60) |
| Local bug report, showcase website | Community dedicated-server executable, if the engine source is not available |

## 5. How sessions work

- At most two working sessions: each extra one costs plan quota and queues for the single Unreal install.
- One Unreal process at a time on the development PC (lock in `.claude/skills/rixe-director/PARALLEL.md`).
- Match the model to the task: a small model for searches and mechanical edits, the strongest one only for
  architecture and hard debugging. Check the weekly limit before starting a new item.
- Merge only as `CLAUDE.md` section 4 allows.

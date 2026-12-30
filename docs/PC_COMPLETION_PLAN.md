# PC completion plan — working directive

**Private Windows validation, 30 December 2026 (SUIVI §292).** 3ca16b1 (#494) passed three push workflows. Four Shipping matches ended and returned to the lobby on one PC with synthetic profiles. Both Gun Games timed out in a draw. Four languages observed at 960×600 and 1920×1080. The private candidate supersedes fc2b3e7 for this test only. #296 remains unexplained. Human acceptance and clean-system testing remain open. Only phases 0 and 1 have formal acceptance. Earlier evidence below is historical.

**One-PC evidence, 29 December 2026.** [SUIVI §261](../SUIVI_PHASES_RIXE.md#261-windows-p6) records Development `a2a8f7d`, including 143 Unreal tests and 29 stable scenarios out of 30. The intermittent case was `views`. The earlier Gun Game instability and Shipping ZIP in §260 refer to `8987d09`. The newer private Shipping ZIP `f10f6a4` was verified on one PC (§262). The test-harness finding and subsequent two distinct unsuccessful `views` runs are recorded in §263. Owner acceptance, clean Windows and physical network tests remain open.

**Evidence reconciled 26 December 2026 (`main` at `721ac62`).** The state of each requirement is in the
[Windows 1.0 requirements table](WINDOWS_1_0_REQUIREMENTS.md). The 12 December work order and approved scope are unchanged:
[spec/012](../spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md) and the owner decision records stay authoritative.
Evidence lives in [the phase table and evidence by criterion](../SUIVI_PHASES_RIXE.md#3-état-des-phases). Open work is tracked in the
[GitHub milestones](https://github.com/zouavi/FRAYSHIFT/milestones).

**Goal:** the validated, complete Windows PC version (phase 7). Steam Deck and consoles start only after that.

For the Phase 2 graphics measurements, use the [Windows performance validation procedure](PHASE2_BENCHMARK.md).

## 1. Where each phase stands

| Phase | Evidence so far | Missing before it can be validated |
|---|---|---|
| 2 Combat and network | Arena/test.9: direct-IP join and reconnect after match restart reported on two physical PCs on the same LAN. Arena and Depot: reconnect and restart passed under simulated packet loss on one PC with a Development package and rendering disabled ([#364](https://github.com/zouavi/FRAYSHIFT/pull/364)). With rendering enabled, six seamless restarts and both late-join scenarios passed on one PC ([#368](https://github.com/zouavi/FRAYSHIFT/pull/368), SUIVI §181). The places, doors, teams and scores seen by the host and by clients agree on one PC with delay and loss, before and after a restart (SUIVI §223). | Physical private-code and distinct-network results, and the intermittent client exit ([#296](https://github.com/zouavi/FRAYSHIFT/issues/296), not reproduced since; joins during a restart corrected, SUIVI §§235 and 252). The game-thread limits with 20 pawns are reached (SUIVI §238). |
| 3 Local identity and connection | Local profile, friends, connection code, pseudonym; legacy EOS integration removed ([#271](https://github.com/zouavi/FRAYSHIFT/pull/271)). Private invitations and revocation passed on Arena and Depot in `d137333` on one PC ([#365](https://github.com/zouavi/FRAYSHIFT/pull/365)). A player who loses the connection to a private game comes back alone, with the team and the score kept ([#380](https://github.com/zouavi/FRAYSHIFT/pull/380), SUIVI §191), also after the host itself froze ([#391](https://github.com/zouavi/FRAYSHIFT/pull/391), SUIVI §211); look-alike letters no longer hide a double name ([#378](https://github.com/zouavi/FRAYSHIFT/pull/378), SUIVI §190). No client receives the address of another client, on one PC (SUIVI §223). | Validate direct code-based connections on two physical PCs, using separate networks for test B ([#250](https://github.com/zouavi/FRAYSHIFT/issues/250)) |
| 4 Community hosting | Listen host, favourite servers, server target and guide. Depot moderation passed eight checks on one PC in `d137333`, including ban persistence after restart ([#369](https://github.com/zouavi/FRAYSHIFT/pull/369), SUIVI §182). | [Test a dedicated executable](https://github.com/zouavi/FRAYSHIFT/issues/253) with clients from several networks. See the conditional PC scope below. |
| 5 Local progression | Versioned saves, encrypted export and full reset. Kill, match and win XP, level crossing and level display checked in a Development package on one PC (SUIVI §177). Gun Game has its own career counters and gives no XP (SUIVI §189). A second, readable export of the statistics exists; its button was clicked in a packaged game on one PC (SUIVI §202, §224). An encrypted backup was restored in a second profile of a packaged game on one PC, keys, crosshair and sound included, through the menus (SUIVI §225). Local match history (SUIVI §244). | Restore on a second PC ([#254](https://github.com/zouavi/FRAYSHIFT/issues/254)) and two-machine XP validation ([#255](https://github.com/zouavi/FRAYSHIFT/issues/255)). |
| 6 Quality and alpha | Graphics presets, benchmark, packaged Development build; Shipping package of `b42195e` built, audited and played by a host and a client with a match restart on the development PC (SUIVI 220); read-only security review (SUIVI 172); display confirmation, interface size, field of view, volumes, sprint, keys and weapon movement settings, checked by packaged tests on one PC (SUIVI 193, 198, 203, 204, 206–208); public Shipping test.10 (SUIVI 233); private Shipping ZIP of `f10f6a4`, provenance checked, two bot matches completed on one PC (SUIVI 262) | [Shipping build on a clean machine](https://github.com/zouavi/FRAYSHIFT/issues/257) (Windows Sandbox is off on the development PC; the package now holds the Visual C++ runtime installer, not tested on a PC without the runtime, SUIVI 221) and measurements on other hardware |
| 7 Complete PC version | Scope approved on 12 December. Both modes and both maps run in packaged matches on one PC (SUIVI §§251 and 252) | Finish and test every retained feature, then obtain formal acceptance |

Only phases 0 and 1 are formally validated.

## 2. Work order

One main item at a time (spec 12.1). Each item ends in a merged PR with evidence.

1. **Work in flight has landed in source:** XP and levels, server moderation, chosen sounds and sound indicator, and the performance baseline tool. This is not a sign-off on real-match, two-PC or listening tests.
2. **Legacy EOS removal landed** ([#271](https://github.com/zouavi/FRAYSHIFT/pull/271), rollback tag `eos-last`). The legacy EOS SDK DLL is absent from the test.3 ZIP. One-PC loopback cannot validate direct hosting across networks.
3. **Performance and stability.** [#251](https://github.com/zouavi/FRAYSHIFT/issues/251) meets its targets since the owner decisions of 24 December 2026 (SUIVI §238). With 20 pawns, the medians of three runs (game-thread average / p95) were 11.58 / 14.06 ms on Arena and 11.13 / 13.32 ms on Depot against 8 / 10 ms targets (SUIVI §170). Median frame p95 (14.81 and 13.52 ms) and GPU time were within budget on both maps. Compare like-for-like captures before accepting a CPU change. With 10 pawns on Arena, four captures were inside the targets (6.83 to 7.37 ms / 8.74 to 9.83 ms); a frame with a respawn still takes 8.9 ms more of game thread on average, and the choice of the start was only 0.3 ms of it ([#393](https://github.com/zouavi/FRAYSHIFT/pull/393), SUIVI §218). Bots now come back one at a time ([#402](https://github.com/zouavi/FRAYSHIFT/pull/402), SUIVI §219), which removes the long frames where several of them did. SUIVI §222 names where the rest of the time goes with 20 pawns. On 24 December the owner kept bullet hits as they are and raised the targets with 20 pawns (average / p95) to 13 / 17 ms on Arena and 12 / 15 ms on Depot: both maps reach them (11.99 / 16.65 and 11.05 / 14.18 ms, the worse of two runs, SUIVI §237 and §238). Recheck [bot movement](https://github.com/zouavi/FRAYSHIFT/issues/292) (issue closed on 15 December after #308, whose change was lost at each load; corrected in [#399](https://github.com/zouavi/FRAYSHIFT/pull/399), merged on 23 December, SUIVI §217) and the [early client exit](https://github.com/zouavi/FRAYSHIFT/issues/296) (Arena and Depot, SUIVI 165 and 169) separately.
4. **Second-machine evidence** with Windows Sandbox (not installed on the development PC since 17 December, SUIVI 173): join by code, match restart, disconnect and reconnect,
   encrypted restore on a clean system. This is partial evidence, not a substitute for two physical PCs.
5. **Arena / Depot map choice has landed** ([#274](https://github.com/zouavi/FRAYSHIFT/pull/274)). Both remain in the approved PC scope. Menu hosting was checked over loopback on one PC, not between two separate PCs.
6. **Shipping build.** The historical private ZIP matched its 30 hashes and 13 installed DLLs (SUIVI §184). The IoStore audit matched 266 project package paths in each of two private builds (SUIVI §186). The private candidate of `b42195e` (23 December) passed the ZIP, content and private-file checks, then a host and client match with a restart on one PC; its speed was measured with the benchmark of the game (SUIVI §220). The candidate of `a82fb4c` has the same game files plus the Visual C++ runtime installer (SUIVI §221). The earlier private ZIP `721ac62` (SUIVI §254) replaced `9bd404c` (§251). The earlier private ZIP `f10f6a4` passed provenance and private-file checks and two bot matches completed on Arena and Depot (§262). Human acceptance and clean-Windows testing are still open. The rights questions were answered by the owner (SUIVI §230). Still to do ([#257](https://github.com/zouavi/FRAYSHIFT/issues/257)): play a host and client match by hand in that exact ZIP, on both maps; start it on clean Windows without the Visual C++ runtime. Keep it private until these checks pass and the owner approves publication. The public test.10 is an older Shipping build (`b21a603`, SUIVI §233). A green documentation or test-tool PR is not a Windows release or a phase sign-off.
7. **PC 1.0 features.** [Lobby V4 #367](https://github.com/zouavi/FRAYSHIFT/pull/367) passed two Depot matches from one invitation on one PC (Development Editor, SUIVI §183). The team results cleared the banner at 960 × 600 and in a maximized window on the host (SUIVI §185). On one PC, the Windows Development package at `3627354` passed three Depot matches from Home with one guest invitation. The guest saw the final table below the banner at 960 × 600 in match three (SUIVI §186). Two-PC testing remains open. Gun Game final-step victory, live rename and client restart were verified in the editor on one PC ([#363](https://github.com/zouavi/FRAYSHIFT/pull/363)). In a Windows package that includes the feature, start from Home, reach a victory, check the standings, return to Home and launch another match without restarting the game ([#262](https://github.com/zouavi/FRAYSHIFT/issues/262)). A packaged Gun Game was won on a ladder of three weapons, with the next match starting again from the first one (SUIVI §194); a late death of a player who already left can no longer count ([#349](https://github.com/zouavi/FRAYSHIFT/pull/349)). The full ladder of eight weapons was then won in a package, and the host went back Home and started a team match without restarting the game (SUIVI §§187, 216 and 223, driven by test commands). The melee elimination and a run on two machines remain. Check [colour readability](https://github.com/zouavi/FRAYSHIFT/issues/263) under different lighting and [map finishes](https://github.com/zouavi/FRAYSHIFT/issues/293). Estuaire is in source but outside rotation ([#362](https://github.com/zouavi/FRAYSHIFT/pull/362)); it does not change the approved two-map scope.
8. **Added on 22 December, each with builds, automation and tests on one PC only:** safer spawns and trapped starts (SUIVI §188 and 201), kill given by a player who leaves (§195), step column (§196), bad connection warning (§197), death recap (§199), assists and contribution points (§200), bug report from the lobby (§205), weapon always in hand after a respawn ([#389](https://github.com/zouavi/FRAYSHIFT/pull/389), §209), end-of-match distinctions ([#390](https://github.com/zouavi/FRAYSHIFT/pull/390), §210), connection messages on the start page (§215), a Shotgun whose pellets reach their target (§216). Not done: a test with three real players for the assists, any run on two machines, and listening or feel tests.
9. **Added from 23 to 25 December, with the same limits:** radar, team pings and death summary (SUIVI §227), joins during a restart (§§235 and 252), HUD sizes and gamepad menus (§239, no real gamepad), Gun Game HUD (§240), colours, ammunition, health and mini-map (§241), movement, keys, doors and sounds (§242), interface (§243), match history (§244), visual pass of Arena and of the range (§245), Depot hall (§246), weapon view (§247), private Shipping ZIP (§251). Repair and connection tools exist outside the game package (§250). The previous weapon-model PR [#432](https://github.com/zouavi/FRAYSHIFT/pull/432) was superseded by #454; the owner still needs to judge the models and inspection in the current package.

May run beside the main item because they are independent and reversible: documentation, GitHub upkeep,
updates to the free showcase website (spec 83, owner review before publishing).

## 3. Needed from the owner

- [ ] Run [the two-PC test](TWO_PC_TEST.md) on two computers, ideally on two networks.
- [x] Accept or refuse [#404](https://github.com/zouavi/FRAYSHIFT/pull/404) (merged): the Shipping ZIP then holds the Visual C++ runtime installer of Microsoft and the third-party licence texts.
- [x] Read the current [Unreal EULA](https://www.unrealengine.com/eula/unreal) and decide on the rights questions of SUIVI §226 (answered, SUIVI §230).
- [ ] Turn on Windows Sandbox on the development PC, or start the Shipping ZIP on a clean Windows ([#257](https://github.com/zouavi/FRAYSHIFT/issues/257)).
- [x] Choose for the game thread with 20 pawns: combat unchanged, higher average target (24 December 2026, SUIVI §237).
- [x] Choose the p95 limit of the game thread with 20 pawns: 17 ms on Arena, 15 ms on Depot (24 December 2026, SUIVI §238).
- [ ] Owner playthrough as host and client on Arena and Depot. See §292 for one-PC Shipping automation and remaining limits.
- [ ] Decide on the open pull requests listed in the [requirements table](WINDOWS_1_0_REQUIREMENTS.md#7-what-stays-open).
- [ ] Accept or refuse the visual finish of both maps ([#293](https://github.com/zouavi/FRAYSHIFT/issues/293)).
- [ ] Decide whether the melee attack of Gun Game rule 7 is made before or after 1.0 ([#262](https://github.com/zouavi/FRAYSHIFT/issues/262)).
- [ ] Judge the sounds and the mouse and keyboard feel in the latest build.
- [ ] Confirm or change the provisional numbers of the distinctions (SUIVI §210) and choose the health given at a respawn: 500 HP is recorded as a bug ([section 4](../DECISIONS_SETTINGS_LICENSE_2026-11-28.md)).
- [ ] Decide whether a ban may keep a hash of the address (SUIVI §172, finding 3).
- [x] Approve the PC 1.0 scope below (12 December 2026).
- [ ] Dedicated server: the owner has deferred the executable and physical network tests for now; retain #253 and the original requirement.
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

- One working session at a time for the current Windows priorities, as requested by the owner; finish and verify a task before starting the next.
- One Unreal process at a time on the development PC (lock in `.claude/skills/rixe-director/PARALLEL.md`).
- Current owner preference for Codex priority sessions: GPT-6.3 Astra, very high effort, Fast speed (if available without acquiring paid credits). Confirm that the quota and PC are available; checkpoint work if the quota is reached.
- Merge only as `CLAUDE.md` section 4 allows.

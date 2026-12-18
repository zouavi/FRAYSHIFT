# FRAYSHIFT — development roadmap

**Last checked on 18 December 2026 at `be09d93`.** This is a phase summary, not the functional specification. Approved requirements are in [spec/](spec/); verified implementation evidence is in [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md).

FRAYSHIFT is a free team-based arena FPS. All official content and updates are free. The approved online direction is local-first and service-free: no publisher-operated player accounts, game servers, matchmaking, relays, cloud saves, player databases or telemetry. Players and communities operate any servers they choose to use. See [DECISIONS_ZERO_DATA_2026-12-06.md](DECISIONS_ZERO_DATA_2026-12-06.md).

See the [README](README.md#télécharger-et-essayer-le-jeu) for the public Windows test build and its source commit. The performance measurements in the development log use separate local packages.

**Engine decision (owner clarification, 6 Dec 2026):** retain Unreal Engine 5.8 as FRAYSHIFT's game engine; its high-end visual capabilities are the reason for this choice. Keep the engine/runtime systems needed by the game. Remove dependencies on Epic online products (EOS/Epic Account Services and their identity, social, matchmaking, relay and voice features) under the decision of 6 December. Unreal Engine's EULA and third-party asset/plugin licences remain applicable.

## Mandatory development sequence

| Phase | Deliverable | Evidence as of 18 Dec 2026 |
|---|---|---|
| 0 | Repository safeguards and verified baseline | Accepted by the owner |
| 1 | First playable Windows loop: one pilot map, one simple mode, bots | Accepted by the owner |
| 2 | Pilot map, combat authority, bots and direct networking | **Active.** See the [seven criteria and their evidence](SUIVI_PHASES_RIXE.md#3-état-des-phases). Game-thread target not met yet after the 16 December changes (SUIVI 170, #251); bot movement from both viewpoints and the intermittent early client exit (#296) still need coverage. The owner reported direct-IP join and reconnection after restart on the same LAN; private-code and different-network tests remain. |
| 3 | Local identity, friends and manual connection codes | One-PC checks and EOS removal recorded. Privacy and cross-network checks remain open. |
| 4 | Player and community hosting | Listen host, moderation, [server target and guide](docs/DEDICATED_SERVER.md). No tested dedicated executable. |
| 5 | Local progression, backup and recovery | Versioned saves, encrypted export and XP in source. Finished-match, win and kill XP, level crossing and the level screen checked in packaged matches on one PC (SUIVI 171, 177); second-PC restore remains open. |
| 6 | Quality, performance and alpha preparation | Development measurements available. Shipping started on the development PC (SUIVI 173). Shipping on a clean system and hardware coverage remain open. |
| 7 | Complete Windows version | [Scope approved](DECISIONS_PC_SCOPE_2026-12-12.md). The [home menu](https://github.com/zouavi/FRAYSHIFT/pull/335) is in main and was checked on one PC. Gun Game core rules landed through [#345](https://github.com/zouavi/FRAYSHIFT/pull/345), with one-PC evidence; [HUD and hosting controls](https://github.com/zouavi/FRAYSHIFT/pull/346), packaged verification and final acceptance remain open. |
| 8 | Steam Deck compatibility | After formal Windows acceptance. |
| 9 | Console ports | After phases 7 and 8, subject to separate approvals. |

**Only phases 0 and 1 are formally validated.** The [PC plan](docs/PC_COMPLETION_PLAN.md) links the remaining work to GitHub issues. The [specification](spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md) defines the exit criteria. A check on one machine, including a virtual machine, cannot establish cross-network play or restoration on another physical PC.

## Current priority

Before a new distribution, verify the rights and actual contents of the final candidate. The [Windows acceptance checklist](docs/PC_ACCEPTANCE_CHECKLIST.md) separates past evidence from remaining tests.

1. Resume [#250](https://github.com/zouavi/FRAYSHIFT/issues/250) with the [Dépôt private-code test](docs/TWO_PC_TEST.md#3-test-a-same-local-network) on two physical PCs on the same box. Repeat on separate networks for test B. Check combat, match finish, restart and reconnection. No need to redo the successful Arena test.9 direct-IP case first.
2. Compare game-thread cost and frame pacing against the [provisional budgets](docs/PHASE2_BENCHMARK.md) on Arena. Check Depot for regressions before carrying a change into a release.
3. Check bot movement from the host and client viewpoints and investigate the intermittent early client exit (seen on Arena and Depot, already in test.8; SUIVI 165 and 169). Preserve the logs for each run.
4. Validate a real Shipping candidate on clean Windows ([#257](https://github.com/zouavi/FRAYSHIFT/issues/257)); test.9 is a Development build.

Community protection is local (mute/block) and server-specific. There is no publisher-wide report feed or global ban service in the approved model. Community server operators control their own moderation.

Everything else in `spec/` remains subject to the 6 December 2026 decision wherever an older requirement conflicts with the service-free architecture. An approved feature is not considered implemented until its acceptance criteria are demonstrated.

## Standalone tools in Rust

The [rixe-integrity diagnostic](Tools/RixeIntegrity/README.md) already builds and verifies manifests in read-only mode (#332). Repair, updates and the other proposals of 16 December still require owner approval and have no scheduled date.

Rust is used here only for standalone programs next to the game. Gameplay, bots, match networking and replays stay in Unreal C++. Proposals for later, in suggested order:

1. Repair and update the game: check the files, replace only the damaged ones, download only what changed (spec 44.1 and 66).
2. Help a community install, configure and restart its own server (spec 12, phase 4), once the dedicated server is ready.
3. Test the connection to a player host before joining (spec 61).
4. Prepare a local bug report without personal data, sent only by the player (spec 69).

The service-free decision of 6 December 2026 applies to these tools too: no central server, matchmaking, global leaderboard, account or telemetry. The budget stays EUR 0, and the licence of every Rust library is checked before use.

For evidence, blockers and next verifiable actions, see [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md). The current work order and what the owner must do are in [docs/PC_COMPLETION_PLAN.md](docs/PC_COMPLETION_PLAN.md).

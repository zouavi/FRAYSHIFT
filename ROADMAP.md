# FRAYSHIFT — development roadmap

**Latest evidence, 28 December 2026:** [SUIVI §260](SUIVI_PHASES_RIXE.md#260-windows--intégration-github-et-stabilité-sur-un-pc-28-décembre-2026). Source integration is merged through #455; the private Development and Shipping evidence is from runtime-equivalent `8987d09`, not a fresh build of the merge. The initial packaged regression is 29/30 with the unstable Gun Game case successfully retested separately. The public release and formal phase status are unchanged.

**Private integration review, 28 December 2026.** Candidate `335ba73` includes `d9d1692`, the map passes, radar optimization, optional GPU support and weapon inspection. See [section 258](SUIVI_PHASES_RIXE.md) for the one-PC results. Phases 0 and 1 retain owner acceptance. Phase 2 remains in progress, 3–7 await verification and 8–9 are deferred. The public release is unchanged.

**Baseline before the private integration review, 26 December 2026 at `721ac62`.** This is a phase summary, not the functional specification. Approved requirements are in [spec/](spec/); verified implementation evidence is in [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md). The state of each Windows 1.0 requirement is in [docs/WINDOWS_1_0_REQUIREMENTS.md](docs/WINDOWS_1_0_REQUIREMENTS.md).

FRAYSHIFT is a free team-based arena FPS. All official content and updates are free. The approved online direction is local-first and service-free: no publisher-operated player accounts, game servers, matchmaking, relays, cloud saves, player databases or telemetry. Players and communities operate any servers they choose to use. See [DECISIONS_ZERO_DATA_2026-12-06.md](DECISIONS_ZERO_DATA_2026-12-06.md).

See the [README](README.md#télécharger-et-essayer-le-jeu) for the public Windows test build and its source commit. The performance measurements in the development log use separate local packages.

**Engine decision (owner clarification, 6 Dec 2026):** retain Unreal Engine 5.8 as FRAYSHIFT's game engine; its high-end visual capabilities are the reason for this choice. Keep the engine/runtime systems needed by the game. Remove dependencies on Epic online products (EOS/Epic Account Services and their identity, social, matchmaking, relay and voice features) under the decision of 6 December. Unreal Engine's EULA and third-party asset/plugin licences remain applicable.

## Mandatory development sequence

| Phase | Deliverable | Latest verified evidence and remaining limits |
|---|---|---|
| 0 | Repository safeguards and verified baseline | Accepted by the owner |
| 1 | First playable Windows loop: one pilot map, one simple mode, bots | Accepted by the owner |
| 2 | Pilot map, combat authority, bots and direct networking | **Active.** See the [seven criteria and their evidence](SUIVI_PHASES_RIXE.md#3-état-des-phases). Six relaunches and late joins passed on one PC ([#368](https://github.com/zouavi/FRAYSHIFT/pull/368), SUIVI §181); the intermittent exit [#296](https://github.com/zouavi/FRAYSHIFT/issues/296) remains open and not reproduced; joins during a restart are corrected in two steps: the refused player (SUIVI §235) and the HUD drawn twice (SUIVI §252). Bots now come back one at a time ([#402](https://github.com/zouavi/FRAYSHIFT/pull/402), SUIVI §219). The CPU limits decided by the owner for 10 v 10 are reached on both maps on the development PC (SUIVI §§237 and 238). The host and two clients, one on a slow network, see the same match before and after a restart, and a player who walks and shoots is no longer stopped by the bullets just fired (SUIVI §223). Direct LAN on Arena was reported on two PCs; private-code and distinct-network tests are still pending. |
| 3 | Local identity, friends and manual connection codes | Private invitations and revocation passed in the Development package on Arena and Depot on one PC ([#365](https://github.com/zouavi/FRAYSHIFT/pull/365)). A player who loses the connection comes back alone with team and score kept ([#380](https://github.com/zouavi/FRAYSHIFT/pull/380), [#391](https://github.com/zouavi/FRAYSHIFT/pull/391), SUIVI §§191 and 211), and look-alike letters no longer hide a double name ([#378](https://github.com/zouavi/FRAYSHIFT/pull/378)). On one PC no client receives the address of another client (SUIVI §223). Checks between separate machines and networks remain open. |
| 4 | Player and community hosting | Listen host and Depot moderation passed eight checks on one PC, including a ban surviving host restart ([#369](https://github.com/zouavi/FRAYSHIFT/pull/369), SUIVI §182). No tested dedicated executable. |
| 5 | Local progression, backup and recovery | Versioned saves, encrypted export and XP in source. Finished-match, win and kill XP, level crossing and the level screen checked in packaged matches on one PC (SUIVI 171, 177). Gun Game has its own career counters (SUIVI §189) and a readable export of the statistics exists, clicked in a packaged game (SUIVI §202, §224). An encrypted backup was restored in a second profile of a packaged game on one PC, keys, crosshair and sound included, through the menus (SUIVI §225). Each player keeps a local match history (SUIVI §244). Second-PC restore ([#254](https://github.com/zouavi/FRAYSHIFT/issues/254)) and XP on two machines ([#255](https://github.com/zouavi/FRAYSHIFT/issues/255)) remain open. |
| 6 | Quality, performance and alpha preparation | The public test.10 is the first Shipping pre-release (`b21a603`, SUIVI §233); the nine Development ones were withdrawn. A Shipping package of `b42195e` was played by a host and a client with a match restart on the development PC ([#403](https://github.com/zouavi/FRAYSHIFT/pull/403), SUIVI §220). The earlier private ZIP, `721ac62`, held the runtime installer and licence texts (SUIVI §254). The latest private candidate `f10f6a4` passed the revised provenance audit and completed two bot matches on Arena and Depot on one PC (SUIVI §262); human and clean-Windows validation remain open. The rights questions were answered (SUIVI §230). A clean-Windows run is still required ([#257](https://github.com/zouavi/FRAYSHIFT/issues/257)). |
| 7 | Complete Windows version | [Scope approved](DECISIONS_PC_SCOPE_2026-12-12.md). The [home menu](https://github.com/zouavi/FRAYSHIFT/pull/335) is in main and was checked on one PC. [Lobby V4](https://github.com/zouavi/FRAYSHIFT/pull/367) passed two private Depot matches on one PC in Development Editor (SUIVI §183) and three more from one invitation in a Windows Development package (SUIVI §186). A packaged Gun Game was won on the full ladder of eight weapons, and the host then went back Home and started a team match without restarting the game (SUIVI §§187, 216 and 223); the melee elimination and a run on two machines remain ([#262](https://github.com/zouavi/FRAYSHIFT/issues/262)). The features added from 22 to 25 December are listed in the [PC plan](docs/PC_COMPLETION_PLAN.md#2-work-order). Estuaire is in main but outside the rotation ([#362](https://github.com/zouavi/FRAYSHIFT/pull/362)). Integration, testing and formal acceptance remain open. |
| 8 | Steam Deck compatibility | After formal Windows acceptance. |
| 9 | Console ports | After phases 7 and 8, subject to separate approvals. |

**Only phases 0 and 1 are formally validated.** The [PC plan](docs/PC_COMPLETION_PLAN.md) links the remaining work to GitHub issues. The [specification](spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md) defines the exit criteria. A check on one machine, including a virtual machine, cannot establish cross-network play or restoration on another physical PC.

## Current priority

The [29 December Development tests](SUIVI_PHASES_RIXE.md#261-windows-p6) on `a2a8f7d` passed menu language persistence and history. Investigate the intermittent gaps in client samples in `views` separately from #296 and the earlier blocked spawn. Keep Estuaire out of rotation.

1. Close what needs the owner: the decisions and open pull requests listed in the [requirements table](docs/WINDOWS_1_0_REQUIREMENTS.md#7-what-stays-open), and a match played by hand in the private Shipping ZIP ([#257](https://github.com/zouavi/FRAYSHIFT/issues/257)).
2. Investigate the intermittent early client exit if it comes back ([#296](https://github.com/zouavi/FRAYSHIFT/issues/296); seen on Arena and Depot, already in test.8; SUIVI 165 and 169; not reproduced since). Preserve the logs for each run.
3. Run [#250](https://github.com/zouavi/FRAYSHIFT/issues/250) on [two physical PCs](docs/TWO_PC_TEST.md), using separate networks for test B. Join by code, finish a match, restart, disconnect, reconnect and record the results in SUIVI. Keep the limitations of each hosting path visible.

Community protection is local (mute/block) and server-specific. There is no publisher-wide report feed or global ban service in the approved model. Community server operators control their own moderation.

Everything else in `spec/` remains subject to the 6 December 2026 decision wherever an older requirement conflicts with the service-free architecture. An approved feature is not considered implemented until its acceptance criteria are demonstrated.

## Standalone tools in Rust

The [rixe-integrity diagnostic](Tools/RixeIntegrity/README.md) builds and verifies manifests in read-only mode (#332). Two more tools are written and tested on one Windows PC: a [targeted repair from a local copy](Tools/RixeIntegrity/README.md#repair) and a [connection check](Tools/RixeNetCheck/README.md). [Update patches](Tools/RixeIntegrity/README.md#update-patches) between two local versions are written and measured too; nothing downloads them. The owner approved merging them on 25 December 2026 as separate programs: they are not in the game package and nothing in the game uses them. What is missing, and why, is in [the design note](docs/REPAIR_AND_CONNECTION_TOOLS.md). Shipping them, downloads, updates and the other proposals of 16 December still require owner approval and have no scheduled date.

Rust is used here only for standalone programs next to the game. Gameplay, bots, match networking and replays stay in Unreal C++. Proposals for later, in suggested order:

1. Repair and update the game: check the files, replace only the damaged ones, download only what changed (spec 44.1 and 66).
2. Help a community install, configure and restart its own server (spec 12, phase 4), once the dedicated server is ready.
3. Test the connection to a player host before joining (spec 61).
4. Prepare a local bug report without personal data, sent only by the player (spec 69).

The service-free decision of 6 December 2026 applies to these tools too: no central server, matchmaking, global leaderboard, account or telemetry. The budget stays EUR 0, and the licence of every Rust library is checked before use.

For evidence, blockers and next verifiable actions, see [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md). The current work order and what the owner must do are in [docs/PC_COMPLETION_PLAN.md](docs/PC_COMPLETION_PLAN.md).

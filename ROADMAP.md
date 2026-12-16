# FRAYSHIFT — development roadmap

**Last checked: 12 December 2026.** This is a phase summary, not the functional specification. Approved requirements are in [spec/](spec/); verified implementation evidence is in [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md).

FRAYSHIFT is a free team-based arena FPS. All official content and updates are free. The approved online direction is local-first and service-free: no publisher-operated player accounts, game servers, matchmaking, relays, cloud saves, player databases or telemetry. Players and communities operate any servers they choose to use. See [DECISIONS_ZERO_DATA_2026-12-06.md](DECISIONS_ZERO_DATA_2026-12-06.md).

The current free, non-commercial Windows test build is [v0.1.0-test.3](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.3), published on 13 December 2026 from commit `5471f1d`. It is a playable prototype, not a finished game or alpha.


**Engine decision (owner clarification, 6 Dec 2026):** retain Unreal Engine 5.8 as FRAYSHIFT's game engine; its high-end visual capabilities are the reason for this choice. Keep the engine/runtime systems needed by the game. Remove dependencies on Epic online products (EOS/Epic Account Services and their identity, social, matchmaking, relay and voice features) through the tested migration sequence below. Unreal Engine's EULA and third-party asset/plugin licences remain applicable.

## Mandatory development sequence

| Phase | Deliverable | Status as of 12 Dec 2026 |
|---|---|---|
| 0 | Repository safeguards and verified baseline | Accepted by the owner |
| 1 | First playable Windows loop: one pilot map, one simple mode, bots | Accepted by the owner |
| 2 | Combat authority and network foundations; test direct connectivity across separate PCs/networks | In progress; not formally validated: combat fixes (PRs #229, #238); the [two-PC test](docs/TWO_PC_TEST.md) has never been run |
| 3 | Local pseudonymous profile, local friends/friend codes, manual connection invitations; remove legacy EOS services | Profile, friends screen, temporary connection code and pause-menu buttons added (PRs #182, #187, #195-#198), chosen pseudonym (PR #223), all checked on one PC only; not validated; EOS code removed |
| 4 | Player-hosted listen servers and community-hosted dedicated servers; manual server/connection codes; no central matchmaking | Not validated: server target and [operator guide](docs/DEDICATED_SERVER.md) added (PR #208), [player hosting guide](docs/PLAYER_HOSTING.md), dedicated mode tried in the editor on one PC; favourite servers added by hand (PR #223), checked over loopback; no server executable (needs a source-built engine) |
| 5 | Local persistent progression, complete export/import, encrypted player-controlled backup and restore | Infrastructure only, not validated: encrypted export/import, backup folder, versioned career save, full local reset (PRs #190-#194), atomic versioned saves (PR #233), full reset coverage and « Mes données » screen (PRs #236, #239); matches, wins, kills and deaths now feed the career save (PRs #203, #207), not checked in a real match; encrypted export and backups also carry pseudonym, servers, block list and settings (PR #223); no restore tested on a second PC |
| 6 | Quality, privacy/security checks, performance and alpha preparation | Not started |
| 7 | Complete PC Windows version, formally validated | Not started |
| 8 | Steam Deck compatibility after phase 7 | Not started |
| 9 | Console ports, long term and subject to separate approvals | Not started |

**Only phases 0 and 1 are formally validated.** Since 6 December 2026 the local profile, friends screen, temporary connection code, encrypted export/import, backup folder, career save and full local reset were added and checked by automated tests and local runs on one PC (evidence and limits: SUIVI entries 80-92 and 95). Also on `main`, checked on one PC only: scoreboard, a second original map (not the default), the bot-attack fix and graphics presets with their menu screen and a built-in benchmark (SUIVI entries 93-104). Procedure for the missing two-PC checks: [docs/TWO_PC_TEST.md](docs/TWO_PC_TEST.md). Connections between two machines, cross-device restore, and progression rules in real matches have not been verified. The legacy EOS code has been removed from the source tree.

## Required order and gates

1. Complete and validate combat authority and direct networking before social or community-server expansion.
2. Test direct connections on separate physical PCs and networks, including NAT, firewall, disconnect and reconnection scenarios.
3. Complete the local profile and friend-code UI, then test export/import and reset. Do not claim that a profile reset deletes all game data until every save location is covered.
4. Implement progression as local, versioned, recoverable saves. Verify corruption recovery, interrupted writes, migration and restoration on a second PC.
5. Add encrypted export/import and user-selected backup folders without any cloud-provider API, sign-in or credentials.
6. Produce and test the community dedicated-server target and its operator documentation. The publisher does not host or operate servers.
7. Remove EOS identity, Epic sign-in, EOS P2P, friends, presence, reports and EOS public-lobby/matchmaking code/configuration after replacement paths and regressions are tested.
8. Keep any central matchmaking, presence, player database, telemetry, or cloud-save proposal out of scope unless the owner explicitly changes this decision.

Community protection is local (mute/block) and server-specific. There is no publisher-wide report feed or global ban service in the approved model. Community server operators control their own moderation.

Everything else in `spec/` remains subject to the 6 December 2026 decision wherever an older requirement conflicts with the service-free architecture. An approved feature is not considered implemented until its acceptance criteria are demonstrated.

## Idea for later: side tools in Rust

Owner idea of 16 December 2026, to look at only after the first playable version. It is not an approved feature, has no date and changes no priority above. The owner picks the first tool before any work starts.

Rust would be used only for standalone programs next to the game. Gameplay, bots, match networking and replays stay in Unreal C++. Candidates, in suggested order:

1. Repair and update the game: check the files, replace only the damaged ones, download only what changed (spec 44.1 and 66).
2. Help a community install, configure and restart its own server (spec 12, phase 4), once the dedicated server is ready.
3. Test the connection to a player host before joining (spec 61).
4. Prepare a local bug report without personal data, sent only by the player (spec 69).

The service-free decision of 6 December 2026 applies to these tools too: no central server, matchmaking, global leaderboard, account or telemetry. The budget stays EUR 0, and the licence of every Rust library is checked before use.

For evidence, blockers and next verifiable actions, see [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md). The current work order and what the owner must do are in [docs/PC_COMPLETION_PLAN.md](docs/PC_COMPLETION_PLAN.md).

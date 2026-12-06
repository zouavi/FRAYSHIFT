# FRAYSHIFT — development roadmap

**Last checked: 6 December 2026.** This is a phase summary, not the functional specification. Approved requirements are in [spec/](spec/); verified implementation evidence is in [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md).

FRAYSHIFT is a free team-based arena FPS. All official content and updates are free. The approved online direction is local-first and service-free: no publisher-operated player accounts, game servers, matchmaking, relays, cloud saves, player databases or telemetry. Players and communities operate any servers they choose to use. See [DECISIONS_ZERO_DATA_2026-12-06.md](DECISIONS_ZERO_DATA_2026-12-06.md).

The free, non-commercial Windows test build was published on 1 December 2026 as [v0.1.0-test.1](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.1). It is an older playable prototype built from commit `27b98e4`, not a finished game or alpha.


**Engine decision (owner clarification, 6 Dec 2026):** retain Unreal Engine 5.8 as FRAYSHIFT's game engine; its high-end visual capabilities are the reason for this choice. Keep the engine/runtime systems needed by the game. Remove dependencies on Epic online products (EOS/Epic Account Services and their identity, social, matchmaking, relay and voice features) through the tested migration sequence below. Unreal Engine's EULA and third-party asset/plugin licences remain applicable.

## Mandatory development sequence

| Phase | Deliverable | Status as of 6 Dec 2026 |
|---|---|---|
| 0 | Repository safeguards and verified baseline | Accepted by the owner |
| 1 | First playable Windows loop: one pilot map, one simple mode, bots | Accepted by the owner |
| 2 | Combat authority and network foundations; test direct connectivity across separate PCs/networks | In progress; not formally validated |
| 3 | Local pseudonymous profile, local friends/friend codes, manual connection invitations; remove legacy EOS services | Local profile foundation added in PR #182; not end-to-end validated; EOS code still present |
| 4 | Player-hosted listen servers and community-hosted dedicated servers; manual server/connection codes; no central matchmaking | Not validated; no dedicated-server package verified |
| 5 | Local persistent progression, complete export/import, encrypted player-controlled backup and restore | Not started; progression persistence not implemented |
| 6 | Quality, privacy/security checks, performance and alpha preparation | Not started |
| 7 | Complete PC Windows version, formally validated | Not started |
| 8 | Steam Deck compatibility after phase 7 | Not started |
| 9 | Console ports, long term and subject to separate approvals | Not started |

**Only phases 0 and 1 are formally validated.** The local profile subsystem was added to the source tree on 6 December 2026, but the complete player-facing workflow, progression, cross-device restore and online friend invitation flow have not been verified. Legacy EOS code is still in `main`; it is not the approved future architecture and must not be enabled in a future public build.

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

For evidence, blockers and next verifiable actions, see [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md).

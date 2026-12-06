# Zero-data, local-first, player-hosted architecture — owner decision of 6 December 2026

Status: **APPROVED by the owner in chat on 6 December 2026.** This decision is the authoritative target for future FRAYSHIFT builds. It replaces the former EOS/Epic-account direction in section 1 of `DECISIONS_ONLINE_MODES_2026-12-03.md`, the online-service assumptions in `spec/004-multijoueur-et-services-en-ligne.md`, and the central-account/synchronisation model in spec section 18. It also takes precedence over older specifications wherever they require a publisher-operated account, presence, matchmaking, relay, report, or cloud-save service.

This is an approved architecture decision, **not proof that the architecture is fully implemented and not legal advice**. Current code status and unverified items are recorded in `SUIVI_PHASES_RIXE.md`.


## 0. Engine choice and Epic online boundary — owner clarification, 6 December 2026

**Unreal Engine 5.8 remains the chosen and retained game engine. Do not replace it or migrate FRAYSHIFT to another engine.** The owner's reason for keeping Unreal is its high-end visual rendering capability and the visual quality it enables.

Unreal Engine is a complete game engine, not a graphics library that can be cleanly separated from the rest of the runtime. FRAYSHIFT may therefore continue to use the engine systems required to build and run the game, including rendering, materials, lighting, shadows, geometry, animation, physics, gameplay framework, asset loading and packaging. This does **not** authorize or require the use of Epic-operated online products.

The boundary is:

- **Keep:** Unreal Engine 5.8 itself and the engine/runtime/editor functionality required to develop, render, package and run FRAYSHIFT.
- **Do not depend on:** Epic Online Services (EOS), Epic Account Services, Epic sign-in, EOS identity, friends, presence, matchmaking, lobbies, P2P relay, voice, reports, or other publisher-facing Epic online services.
- **Do not replace Unreal's core engine systems merely to avoid Epic online services.** These are separate concerns.
- **Keep the Unreal Engine EULA and third-party licence obligations in scope.** Removing EOS does not remove Unreal Engine licensing, notices, asset provenance checks, or any other applicable obligations.

This is an engine-selection and dependency-boundary decision. It does not claim that the current code has already been migrated away from EOS. The actual EOS removal remains gated by the replacement-network implementation and regression tests in section 7.

## 1. Owner's goal

The owner wants to publish a free game and its source without becoming the operator of an online platform. Players should be able to play together, keep a local friends list and local progression, invite friends, and choose whether to back up their own saves.

The publisher must not operate game servers, accounts, player databases, matchmaking, relays, cloud saves, analytics, telemetry, or a player-report service. Players and communities provide any game servers they choose to use.

The goal is to minimise data handled by the publisher. It is **not** a claim that no IP address or technical metadata is ever processed by the networks and servers needed to connect players.

## 2. Non-negotiable architecture

1. **No FRAYSHIFT account.** No account creation, email, phone number, real-name field, Epic account, Steam account, or other platform sign-in is required or integrated for game identity.
2. **No publisher-operated online service.** No central identity, friends, presence, party, lobby, matchmaking, server directory, relay, progression, leaderboard, report, analytics, telemetry, crash-upload, or cloud-save service is operated by the publisher.
3. **No third-party online SDK for game services.** Future distributed builds must not depend on EOS, Epic Account Services, Steamworks online features, Nakama, or another external account/social/cloud provider for the functions above. A player may independently use an external messaging app, VPN, or cloud-folder synchronisation outside the game; FRAYSHIFT must not request those services' credentials or call their APIs.
4. **Local pseudonymous identity.** At first launch the game creates a random identifier stored locally. It must not be derived from hardware, IP address, operating-system account, email, or a real name. The display name is chosen by the player. A pseudonymous identifier is not a promise of legal anonymity.
5. **Local friends list.** Friend names and identifiers are stored on the player's device. A friend can be added from an explicitly shared friend code or from a match only when the relevant identity is deliberately shared. Removing a friend and blocking/muting remain local actions.
6. **Local progression.** Progression, settings, statistics and unlocks are saved on the player's device. There is no publisher-side copy. Saving locally is the default; the player can export, back up, restore, or reset the data.
7. **Player-controlled backup.** A complete export/import must include the local profile, friends and progression. The game may let the player choose a backup file or folder. It must not integrate a cloud provider or receive credentials. Before recommending a third-party synced folder, exports must be encrypted locally and the player must be told that the storage provider can still see file metadata and may retain older versions.
8. **Player/community-hosted matches.** Matches are hosted either by a player using the listen-server mode or by a dedicated server operated by a player/community. The publisher does not host, rent, monitor, or administer these servers.
9. **Manual invitations and joining.** The host creates a temporary connection code containing the endpoint and any required session secret. The player shares it directly with friends using a channel of their own choice; friends paste it into the game. A local friends list cannot show reliable online presence or send push invitations without a rendezvous service. No central presence, one-click friend join, public matchmaking, or global server browser is part of this design.
10. **No central reports or sanctions.** Mute and block are local. Dedicated-server operators may manage their own server and server-specific bans. The publisher receives no in-game report feed and issues no global player bans through a central service.

## 3. Network privacy and anonymity limits

1. Use a star topology: each client connects to the player host or community dedicated server, not directly to other clients. Do not expose one player's IP address to another client.
2. The host necessarily receives the connecting clients' network addresses. A dedicated-server operator and its network provider can also receive or log connecting addresses. A joining player knows the host/server endpoint used to connect. Routers, ISPs and other network intermediaries may process connection metadata.
3. Use a temporary random alias for each match. Do not show a permanent local identifier or the player's friend identity to the whole match. Share a permanent friend identifier only through the player's deliberate friend-code workflow.
4. Do not implement peer-to-peer voice links. Voice may be routed through the player host/community server only if this can be implemented and tested without an external service; otherwise voice is unavailable. Voice and text must not be recorded by the game.
5. Do not store full IP addresses in game logs, UI, profile files or crash reports. This does not prevent routers, hosts, server operators, ISPs or operating systems from processing addresses needed for networking.
6. Before hosting, explain that the host can see the connecting players' IP addresses. Before joining, explain that the host/server operator and network intermediaries may process the player's address. A community dedicated server can hide players' IP addresses from one another, but not from its operator.
7. Tor/I2P are not the standard transport for a latency-sensitive FPS. A VPN or overlay is an optional tool chosen and operated by players; FRAYSHIFT must not require one.

## 4. Progression integrity and trade-offs

Local saves are controlled by the player and can be copied or modified. A player-hosted listen server cannot provide the same independent integrity guarantee as a dedicated server. Without a trusted central authority, FRAYSHIFT cannot promise a globally verified rank, global leaderboard, global ban list, or tamper-proof cross-server statistics.

The game may save local career progression and display it to its owner. Any competitive result that needs independent integrity must be validated by the server that actually ran the match, with its trust boundary clearly disclosed. Community-server statistics are controlled by that server's operator and are not a publisher-wide ranking. Do not silently treat client-submitted local save data as verified competitive results.

## 5. Deletion and backups

- Provide a clear local reset action that deletes the player data managed by FRAYSHIFT on that device: local identity, friends, progression, settings, local blocks and other profile data. The implementation must enumerate every managed file and be tested.
- The player can delete exported copies and copies in their own cloud folders or backups. FRAYSHIFT cannot remotely erase files held by an independent storage provider when it has no account, credentials, API integration, or copy of those files.
- The current `URixeLocalProfileSubsystem::ResetAllData()` only resets the subsystem's `Saved/RixeLocal/` directory. It must not be described as deleting all FRAYSHIFT data until progression, settings, logs and every other game-managed location are covered.
- A local reset is not a guarantee that Windows backups, file-history snapshots, manually copied files, or a provider's retained versions are erased.

## 6. Current implementation snapshot (6 December 2026)

The merge commit `c78a35d0e8f7733fdfaa3c73a75b54872cc06ddf` (PR #182) added `URixeLocalProfileSubsystem`:

- a locally generated GUID stored in `Saved/RixeLocal/Profile.txt`;
- a local friends list in `Saved/RixeLocal/Friends.txt`;
- friend-code parsing and local add/remove operations;
- a text export/import code for the local identifier and friends;
- a local profile reset function; and
- a function that creates a temporary match alias.

These files are currently plain text. The export currently contains only the local identifier and friends; it is not encrypted and does **not** include progression. The subsystem has not yet been verified as a complete player-facing UI workflow. No evidence currently establishes a tested progression save, full-save export/import, or end-to-end internet invitation workflow.

The current `main` source tree still contains the legacy EOS implementation and EOS-backed prototypes. They are not the approved target and must be removed or disabled in controlled, tested steps before a future public build. The already-published `v0.1.0-test.1` is an older direct-IP build and is not changed by this decision.

## 7. Required implementation order

1. Keep the existing playable build and direct-IP path available while testing; do not make a destructive networking switch without a rollback path.
2. Complete and test the local profile/friend-code workflow, including UI, validation, duplicate handling, export/import, and reset.
3. Implement local progression persistence and a complete, versioned save format. Add atomic writes, backup/restore, corruption handling and migration tests.
4. Add optional encrypted export/import and a player-selected backup folder. The game must not integrate or authenticate with a cloud provider.
5. Complete manual invite/connection-code workflows and test host/client connectivity across separate PCs and networks, including NAT and firewall limitations.
6. Build and verify a dedicated-server target and operator instructions so communities can host without the publisher.
7. Remove EOS account, friends, presence, reports, P2P relay, EOS public lobby/matchmaking and their configuration/dependencies only after their replacements and regression tests are ready. They must not be enabled in a future public build.
8. Update the player notice for the exact build being distributed and verify Unreal crash reporting, logs, telemetry and any platform SDK behaviour before release.

## 8. Legal and operational limits

This architecture is intended to keep player profiles and progression under the player's control and to avoid operating a publisher-side player-data service. It does not by itself establish the publisher's legal identity, determine the legal role of a community server operator, eliminate IP-address processing, or remove obligations that may arise from publishing, distributing, moderating, licensing, or operating any other service. Do not advertise "complete anonymity", "zero legal responsibility", or "no GDPR obligations". Obtain a qualified review of the actual shipped build and distribution model before public release.

## 9. Superseded requirements

Where older sections or records require any of the following, this decision takes precedence: EOS/Epic account sign-in, third-party player identity, central friends/presence, central invitations, public matchmaking, central server listings, publisher-operated relay/voice, centralized player reports/bans, server-side cloud progression, or automatic account-based cross-device sync.

Older gameplay and interface ideas may remain only where they can be delivered without reintroducing those services. A feature must not be silently retained by adding a different third-party backend.

# RIXE / FRAYSHIFT — privacy engineering status

**Status: draft, updated 6 December 2026.** This is an engineering record, not a finished public privacy notice, legal opinion, or guarantee that the publisher has no legal duties. The final notice must match the exact build distributed.

## 0. Publisher and scope

- Public project account: GitHub `@zouavi` — https://github.com/zouavi
- A public pseudonym is not, by itself, the legal identity of a publisher or data controller. This file does not decide the owner's legal status.
- The owner-approved target architecture is recorded in `DECISIONS_ZERO_DATA_2026-12-06.md`: no FRAYSHIFT account, no publisher-operated server, and no third-party online service integrated for player identity, friends, presence, matchmaking, reports, progression, analytics, telemetry or cloud saves.
- That target is **not yet fully implemented**. Do not describe the current source tree or any build as fully zero-data.

There are three distinct states:

1. **Published test build `v0.1.0-test.1` (commit `27b98e4`)**: direct-IP/listen-server multiplayer. Its packaged configuration uses `DefaultPlatformService=Null`; EOS account login, friends, presence, reports, invitations, lobbies, matchmaking and EOS voice are not enabled. Direct-IP networking still processes IP addresses.
2. **Current source tree (13 December 2026)**: the legacy EOS Auth, Connect, friends, presence, player reports, P2P and lobby code, plugins and dependencies have been removed. The published test builds were made before this removal and were packaged without EOS settings.
3. **Approved future design**: local identity, local friends, local progression, player-controlled export/import, player-hosted matches and community-hosted dedicated servers. The game itself does not connect to a publisher or third-party online service for those features.

## 1. Data in the currently published test build

Direct-IP multiplayer necessarily uses network addresses to establish a connection. The player hosting a listen-server match can see the connecting clients' IP addresses. The joining player uses and therefore knows the host's address. Routers, ISPs and other network intermediaries may also process connection metadata.

The published test build does not provide central accounts, central matchmaking, central friends/presence, analytics or an in-game central player-report service. Diagnostic logs are stored locally on the player's PC; inspect and redact them before sharing because they may contain technical or connection details.

This statement applies only to the exact older test build above, not automatically to later builds or to the current source tree.

## 2. Local profile code currently present in main

PR #182 added `URixeLocalProfileSubsystem`:

| Data | Current location/format | Current behaviour and limit |
|---|---|---|
| Local random identifier | `Saved/RixeLocal/Profile.txt` | Generated locally; not derived from a hardware identifier in this subsystem |
| Friends list | `Saved/RixeLocal/Friends.txt` | Friend display name and local random identifier; plain text |
| Chosen pseudonym | `Saved/RixeLocal/Pseudonym.txt` | Used in the friend code only; matches and joins use a temporary alias |
| Favourite servers | `Saved/RixeLocal/Servers.txt` | Names and IPv4 addresses the player typed; plain text; nothing is downloaded |
| Match history | `Saved/RixeLocal/Matches.txt` (+ `.bak`) | The player's own finished matches, at most 500: UTC date, game version, map, mode, side, result, own kills, deaths, assists and contribution, length, number of players and of bots, hosted here or joined. No name, identifier or address of anybody; plain text; never sent. The player can switch it off or erase it in "Mes données"; also removed by the profile reset and by deleting all game data. Part of the encrypted backup and of the readable export, not of the `RIXE1;` code |
| Readable export (CSV and JSON) | Files in the folder the player chooses | Own career totals and own match history for the chosen modes and period; written only on a click; not removed by the game afterwards |
| Profile export/import | Text code beginning `RIXE1;` | Not encrypted: identifier, friends, career counters, pseudonym, favourite servers, local block list |
| Complete export and backup | Encrypted code beginning `RIXE2:` | The above plus the match history and the graphics, crosshair and game settings; an import keeps replaced files as `.bak` |
| Loading-screen image (optional) | `Saved/RixeLocal/LoadingScreen.jpg` and `.txt` | A downscaled copy of the image the player chose, and its framing; never sent, not part of exports or backups; removed by "Fond par défaut" or by deleting all game data |
| Menu choices | `Saved/SaveGames/RixeChoixMenu.sav` | Map and mode to host, and the three weapon models; never sent, not part of exports or backups; removed by deleting all game data |
| Local course times | Directly under Saved, current normalized local ID or Guest, Canopy or Drift, v3 open or v2 flow easy/hard, move2.txt and interrupted .tmp writes | Full erasure only. Other identifiers and personal exports are preserved. |
| Profile reset | `ResetAllData()` | Deletes only this subsystem's `Saved/RixeLocal/` directory and creates a new local identifier |
| Match alias | In-memory generated alias | A helper exists; end-to-end per-match use has not been verified |
| Server bans (host or server operator only) | `Saved/RixeLocal/ServerBans.txt` | Salted digest of the banned address (no address), match alias, end date; written only for a ban with a duration; brute-forceable by someone who has the file |
| Server admin log (host or server operator only) | `Saved/RixeLocal/ServerAdmin.log` (+ `.old`) | Time, who acted, action, player name; no address; 256 KB per file |

This subsystem does **not** yet prove that the player-facing friends interface works end to end. It does not implement progression persistence, a complete save export, cloud synchronisation, or a comprehensive deletion of every game-managed file. No UE build, Blueprint compilation, packaged test, or cross-device restore is claimed for PR #182 in this record.

## 3. Data and limitations of the approved future design

| Data or operation | Target location | Publisher-side handling |
|---|---|---|
| Identity and pseudonym | Player's own device | No publisher account or database |
| Friends and local blocks | Player's own device | No central friends list or reports |
| Progression and personal statistics | Player's own save files | No publisher-side progression copy |
| Backup/export | File or folder selected by the player | No upload or cloud-provider API by the game |
| Online connection | Player host or community server | No publisher-operated game server or relay |

Network addresses are still necessary for IP networking. Under the intended star topology, clients connect to the host/community server and do not receive other clients' IP addresses. The player host can see connecting clients' addresses. A community dedicated-server operator can also see connection addresses and may run its own logs or moderation tools. Network providers may independently process connection metadata.

A player may separately place an exported save in a folder synchronised by a cloud provider. FRAYSHIFT must not sign in to that provider or obtain its credentials. The provider may still process account, device, file and connection metadata. Until client-side encryption is implemented and tested, do not claim that the provider cannot read an exported save.

## 4. Deletion and retention

- The target game reset must delete the local profile, friends, progression, settings, local block data and all other player data locations explicitly managed by FRAYSHIFT on that device.
- The current `ResetAllData()` is narrower: it resets only `Saved/RixeLocal/`. Do not describe it as a complete game-data erasure control.
- Files manually exported, copied to another device, placed in a personal cloud folder, or retained in a provider's version history/trash are outside the game's local reset. The player must manage those copies with the relevant device or provider.
- The publisher has no remote game-account database or deletion endpoint in the approved target design because the game does not upload those profiles to the publisher.
- Community-server operators may independently keep connection logs, moderation records or server-specific bans. Their practices and responsibilities are not controlled by the publisher merely because the software is distributed in this repository.

## 5. Developer rules for the target design

1. Do not add a player account, email, phone, real-name, hardware fingerprint, third-party sign-in, cloud API, presence provider, central server browser, matchmaking service, report service, analytics, telemetry or automatic crash upload.
2. Do not send local identity, friends, progression, chat, voice, IP addresses or logs to the publisher.
3. Do not persist full IP addresses in game files or logs. Verify Unreal, platform SDK and crash-reporting behaviour in every distributed build.
4. Do not create direct client-to-client voice or data connections that expose peer addresses. Route voice through the host/community server if supported; otherwise leave voice disabled.
5. Keep permanent friend identifiers private except when the player deliberately shares a friend code. Use temporary per-match aliases for other match participants.
6. Make export/import complete and versioned. Encrypt exports locally before recommending a cloud-synchronised folder; never request cloud credentials.
7. The reset action must enumerate and test every game-managed player-data location. Clearly distinguish local game files from external copies.
8. Keep local mute/block tools. Do not upload reports. Community server moderation is separate and server-specific.
9. Do not reintroduce a publisher or third-party online service without a new owner decision.

## 6. Legal and release blockers

This architecture is intended to minimise publisher-side player-data handling. It does not automatically determine whether the publisher or a community operator is a controller, processor, software provider, or otherwise subject to a particular legal duty. It does not erase the processing of IP addresses by hosts, server operators, ISPs or providers; it does not resolve publisher-identification, consumer, licence, security, minors, or distribution requirements.

Before public release, review the actual packaged build, Unreal crash/telemetry defaults, network traffic, all SDKs, the public notice and the real operating model with a qualified adviser. Never claim complete anonymity, zero legal responsibility, or guaranteed exemption from data-protection law.

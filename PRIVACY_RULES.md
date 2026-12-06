# RIXE / FRAYSHIFT — privacy rules (draft for owner review)

Status: **draft, updated 6 December 2026**. Phase 3 item 6 asks for privacy rules before any public EOS test. This file records the current implementation and the decisions still required. It is not a final privacy policy or legal advice.

## 0. Project owner and scope

- Project owner / maintainer account selected by the owner: **GitHub `@zouavi`** — https://github.com/zouavi
- This pseudonym identifies the public project account. It does **not** establish the owner's legal identity or, by itself, satisfy the legal identification requirements for a data controller.
- Until the owner supplies the required legal identity and a privacy contact route, this document must remain a draft and must not be presented as a completed GDPR privacy notice.

There are two distinct scopes:

1. **Currently published test build `v0.1.0-test.1` (commit `27b98e4`)**: direct-IP / listen-server networking only. Its packaged configuration uses `DefaultPlatformService=Null`; EOS lobbies, EOS account login, EOS reports, EOS presence, EOS invitations and EOS voice are not enabled in that build.
2. **EOS implementation in the current source tree**: the code contains anonymous EOS Connect identity, optional Epic account linking, presence, P2P and Player Reports. These features are not covered by the privacy statement for the older test build. A new player-facing notice and completed owner decisions are required before distributing a build that enables them.

## 1. Data the game handles in the EOS implementation

| Data | Where it lives | Who can see it | Kept for |
|---|---|---|---|
| Display name (chosen in game, max 20 characters after server sanitising, `RixeName::MaxLength`) | Saved locally; sent to the host and shown to players in the same match | Players in the match | Locally until changed; not stored by the host after the match |
| EOS product user id (anonymous by default; created from a device id; no email or real name) | Created by Epic Online Services (EOS); replicated to the players in the same match so they can block or report a stable identity | Epic (as service provider); the game code of players in the same match (never shown in the UI) | As long as the EOS user exists (Epic's terms) |
| Optional Epic account (`/epic`; added 3 Dec 2026): Epic account id, display name, friends list, presence | Handled by EOS Auth, Friends, UserInfo and Presence. The Epic account is linked to the EOS product user id. A stored sign-in token is kept by the EOS SDK until `/epic off`. The preference is saved in `Saved/RixeEpic.txt` | Epic; the player's Epic friends see "RIXE : au menu" or "RIXE : en partie". While hosting, the private code is shared with Epic friends only if `/presence on` (default on, `/presence off` to stop) | Until the player signs out (`/epic off`) or removes the link in their Epic account |
| Text chat | In memory on the host and clients (last 8 lines) | Players in the match | Not saved to disk by the game; gone when the match ends |
| Voice chat | Streamed during the match only | Players in the match | **Never recorded** |
| Block list | `Saved/RixeSafety/Blocked.txt` on the player's own PC (display name plus EOS id when known) | Only that PC; never sent | Until the player unblocks, or deletes the file |
| Text-chat mute list | In memory | Only that PC | For the game session |
| Player reports (category, up to 200 characters of context, reporter and reported EOS ids) | Sent to EOS Player Reports | The project owner through the Epic Developer Portal | Epic's retention for the Reports service; to be confirmed by the owner before release |
| Game logs (`Saved/Logs`) | The player's PC | Only that PC, unless the player shares them | Rotated by Unreal Engine. EOS ids are written in shortened form only |

The EOS implementation does not intentionally collect location, contacts, payment data or analytics. Unreal Engine crash-reporting behaviour must be checked for every packaged build.

## 2. Data handled by the currently published direct-IP test build

The older public test build does not enable EOS services or central matchmaking. It does not create an EOS account, submit player reports, publish presence, use Epic friends, or use EOS voice.

Direct-IP multiplayer necessarily processes network addresses to establish a connection. The host and network infrastructure (for example, the players' routers and internet providers) may process the participating IP addresses. The project does not operate a central game server for this test build. Players should review diagnostic logs before sharing them, because logs can contain technical details about their system or connection.

This distinction is important: the statement "no data collection" must not be used as a blanket claim when direct-IP multiplayer is enabled. The more precise player notice is in `Tools/release/PLAYER_NOTICE.txt`.

## 3. Rules for developers (and for the agent)

1. **Minimise.** Add no new personal data without updating this file and asking the owner.
2. **Identity in logs.** Never log a full EOS product user id, IP address or credential. Use the shortened form (`URixeOnlineSubsystem::Redact`).
3. **Keep EOS ids out of the UI.** Never display an EOS product user id to players.
4. **Voice.** Never record voice. Never upload text chat for storage.
5. **Local tools.** Block and mute stay local and are never sent to anyone. Reports go only to EOS Player Reports.
6. **No automatic sanctions.** No automatic penalty from one report or from an opaque score (spec section 17.2).
7. **Secrets.** EOS credentials stay in Git-ignored files (`secrets.eos.json`, `Config/UserEngine.ini`). Never commit them.
8. **Report limits.** Reports are rate-limited on the client: one per target per 10 minutes, five per hour. The context is limited to 200 printable characters.

## 4. Owner decisions still required before any public EOS-enabled release

- **Legal identity of the data controller:** not supplied. The selected public owner account is `@zouavi`, but a pseudonym alone is not enough to complete this item.
- **Privacy contact route:** the GitHub profile (https://github.com/zouavi) is the current public project contact route, but a dedicated privacy contact and legally required controller details still need to be confirmed.
- **Deletion:** define and test how a player can request deletion of their EOS user/account link and player reports, including which actions must be performed by Epic.
- **Retention:** obtain and document the actual retention period for EOS Player Reports; do not invent a duration.
- **Service-provider roles and transfers:** confirm the applicable Epic/EOS terms, controller/processor roles, and any relevant international data transfers for the release configuration.
- **Player-facing notice:** review and publish a complete French and English notice for the exact EOS features enabled in the build.
- **Legal review:** determine whether a legal review is needed for the regions where the game is distributed.

Until these decisions are completed, do not describe the EOS-enabled implementation as having a complete GDPR privacy policy, and do not distribute it as a public release.

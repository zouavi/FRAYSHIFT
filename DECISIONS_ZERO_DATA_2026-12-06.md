# Zero-data, no third-party service — owner decision of 6 December 2026 (v2)

Status: **proposed by the owner in chat on 6 December 2026. Nothing here is implemented yet.** This record states the goal and the plan; it is not legal advice and does not prove that any code exists. Implementation and evidence go in `SUIVI_PHASES_RIXE.md`. Once approved, it replaces section 1 of `DECISIONS_ONLINE_MODES_2026-12-03.md` (Epic account sign-in) and the EOS parts of `PRIVACY_RULES.md`.

## 1. Owner's goal (translated from dictated messages)

- The owner collects **no player data**, runs **no server** and uses **no third-party online service** (no EOS, no Epic account, no Steam services).
- Players can play without an account, **add friends**, keep their **friends list and progression**, and play together. Players host their own matches.
- **Anonymity as far as possible, for the owner and for the players.**

## 2. Design

1. **Local identity.** At first launch the game creates a random identifier (UUID v4) saved on the player's PC. It is not derived from the hardware, the IP, a name or an account. The display name is free text chosen by the player.
2. **Local saves.** Progression, settings, friends list and block list live in `Saved/` on the player's PC. Nothing is uploaded, nothing is sent to the owner or to any service.
3. **Friends without a server.** Two ways to add a friend:
   - in a match: "add" stores the other player's display name and random identifier locally;
   - by a friend code (display name plus random identifier) exchanged outside the game.
4. **Playing together.** The host (a player, not the owner) creates a match and shares a connection code (encoded address and port). The friend pastes it in the game. Supported connection methods, all run by players:
   - direct connection (the host opens a port, or UPnP where available);
   - a VPN or overlay network that players install themselves (for example Tailscale, ZeroTier);
   - dedicated servers that the community runs from the server program shipped with the game.
5. **No presence list, no one-click join, no central reports.** These need a central service and are out of scope.
6. **Export and import.** A button exports the save (file or code) so a player can move to another PC.
7. **Deletion.** A "Reset my data" button deletes the local files. The owner holds nothing to delete.
8. **Local safety tools.** Block and mute stay local, as today. Nothing is reported to the owner.

## 3. Anonymity measures

For the players:
- No account, no email, no real name, no hardware id, no analytics, no crash upload, no telemetry.
- The random identifier is only shared with players in the same match, and is never shown in the UI.
- **IP addresses.** In direct play, the host and the players can see each other's IP. Say so in the player notice. Recommend the VPN or overlay option for players who want to hide their IP. Never log IPs; keep the existing rule of shortened ids in logs.
- Voice and text chat are never recorded (unchanged).

For the owner:
- No data about players is held, so no player contact point is needed for data requests. The notice states that no data is collected.
- The repository, the notice and the build must not contain the owner's real name, address or personal email. Use a pseudonym and a dedicated address if a contact is needed.
- **Limit:** a distribution site (itch.io, own website, a store) may still ask for the publisher's real identity, which is not shown to players. Consumer, licence and minor-protection laws still apply. Zero data lowers the risk a lot; it does not guarantee zero legal responsibility. A short legal review before the official release is recommended.

## 4. What is lost

Online status, one-click join, joining a friend from a list, centralised reports and bans, cross-device sync (replaced by export and import), and easy connection for players behind strict routers (replaced by the VPN guide).

## 5. Code impact (to be done in later steps, not in this record)

- Remove or disable EOS Connect, Auth, Friends, UserInfo, Presence and Player Reports, the `/epic` and `/presence` commands, and `Saved/RixeEpic.txt`.
- Replace the EOS product user id by the local random id in blocks, friends and match identity.
- Add the local friends list, friend code, export and import, and "Reset my data".
- Replace EOS-based session discovery by a connection code and direct connect.
- Update `PRIVACY_RULES.md`, `Tools/release/PLAYER_NOTICE.txt`, `SECURITY.md` and the relevant `Config/` files.

## 6. Next steps

1. Owner approves or edits this record.
2. Update `PRIVACY_RULES.md` and the player notice to match.
3. Implement section 5 in small steps, with tests.
4. Short legal review for the regions where the game is distributed.

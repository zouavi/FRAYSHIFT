# Zero-data, no third-party service — owner decision of 6 December 2026 (v3)

Status: **proposed by the owner in chat on 6 December 2026. Nothing here is implemented yet.** This record states the goal and the plan; it is not legal advice and does not prove that any code exists. Implementation and evidence go in `SUIVI_PHASES_RIXE.md`. Once approved, it replaces section 1 of `DECISIONS_ONLINE_MODES_2026-12-03.md` (Epic account sign-in) and the EOS parts of `PRIVACY_RULES.md`.

## 1. Owner's goal (translated from dictated messages)

- The owner collects **no player data**, runs **no server** and uses **no third-party online service** (no EOS, no Epic account, no Steam services).
- Players can play without an account, **add friends**, keep their **friends list and progression**, and play together. Players host their own matches.
- **Anonymity as far as possible, for the owner and for the players, including between players.** Most players will not install a VPN, so the default must protect them without any action.

## 2. Design

1. **Local identity.** At first launch the game creates a random identifier (UUID v4) saved on the player's PC. It is not derived from the hardware, the IP, a name or an account. The display name is free text chosen by the player.
2. **Local saves.** Progression, settings, friends list and block list live in `Saved/` on the player's PC. Nothing is uploaded, nothing is sent to the owner or to any service.
3. **Friends without a server.** Two ways to add a friend:
   - in a match: "add" stores the other player's display name and random identifier locally;
   - by a friend code (display name plus random identifier) exchanged outside the game.
4. **Playing together.** The host (a player, not the owner) creates a match and shares a connection code (encoded address and port). The friend pastes it in the game. The code expires when the session ends. Supported connection methods, all run by players:
   - direct connection (the host opens a port, or UPnP where available);
   - dedicated servers that the community runs from the server program shipped with the game (preferred, see section 3);
   - a VPN or overlay network that players install themselves (optional).
5. **No presence list, no one-click join, no central reports.** These need a central service and are out of scope.
6. **Export and import.** A button exports the save (file or code) so a player can move to another PC.
7. **Deletion.** A "Reset my data" button deletes the local files. The owner holds nothing to delete.
8. **Local safety tools.** Block and mute stay local, as today. Nothing is reported to the owner.

## 3. Anonymity between players (default, no VPN needed)

1. **Star topology only.** Clients connect to the host only. They never connect to each other, so a client never learns another client's IP. Only the host sees the IPs of the players who join.
2. **Voice goes through the host too**, never peer to peer. Direct voice links between clients would leak IPs.
3. **Temporary alias per match.** Each match gives every player a random alias (for example "Joueur-4821") shown to the others instead of the display name and the permanent random id. The permanent id and the real display name are only shared with a player the user chooses to add as a friend. Nobody can follow a player from match to match. The connection code and the alias expire at the end of the session.
4. **Host warning.** Before hosting, the game says that the players who join will see the host's IP address, and offers the dedicated-server option.
5. **Dedicated servers are the best option.** On a dedicated server run by a community member, players see only the server's IP, never another player's. The server operator is a player or a community, not the owner.
6. **Notice at first launch.** Plain language: no data is collected by the publisher; the host of a match sees your IP address; use a dedicated server or a VPN if you want to hide it. Informing players is a main legal protection.
7. **No IP in logs, no IP in the UI.** Keep the existing rule of shortened ids in logs.
8. Voice and text chat are never recorded (unchanged).

## 4. Why not a relay

A relay hides the players' IPs from each other but sees every IP itself. If the owner runs it, the owner processes personal data again, which breaks the zero-data goal. If a third party runs it (EOS, Steam), the owner depends on that party and its terms. Peer-to-peer hole punching also needs a server to exchange addresses. Anonymity networks (Tor, I2P) are too slow for a shooter. So the choice is: a middle party sees IPs, or the players see each other's IPs. The design above limits it to one trusted spot, the host or a dedicated server, chosen by the players.

**Optional, later:** a "bring your own relay" mode: a relay program that anyone can run, never operated by the owner. Players choose a relay or none. The relay operator is then responsible for the relay. The owner only ships the software and a notice. Check the owner's duties for distributing such software with a lawyer before offering it.

## 5. Anonymity of the owner

- No data about players is held, so no contact point for data requests is needed. The notice states that no data is collected.
- The repository, the notice and the build must not contain the owner's real name, address or personal email. Use a pseudonym and a dedicated address if a contact is needed.
- **Limit:** a distribution site (itch.io, own website, a store) may still ask for the publisher's real identity, which is not shown to players. Consumer, licence and minor-protection laws still apply. Zero data lowers the risk a lot; it does not guarantee zero legal responsibility. A short legal review before the official release is recommended. A small legal structure as publisher can keep a personal name out of the public notice.

## 6. What is lost

Online status, one-click join, joining a friend from a list, centralised reports and bans, cross-device sync (replaced by export and import), and easy connection for players behind strict routers (dedicated servers or a VPN solve it).

## 7. Code impact (to be done in later steps, not in this record)

- Remove or disable EOS Connect, Auth, Friends, UserInfo, Presence and Player Reports, the `/epic` and `/presence` commands, and `Saved/RixeEpic.txt`.
- Replace the EOS product user id by the local random id in blocks, friends and match identity.
- Add the per-match alias; make sure clients never receive other clients' IPs or permanent ids.
- Route voice through the host.
- Add the local friends list, friend code, export and import, and "Reset my data".
- Replace EOS-based session discovery by a connection code and direct connect.
- Update `PRIVACY_RULES.md`, `Tools/release/PLAYER_NOTICE.txt`, `SECURITY.md` and the relevant `Config/` files.

## 8. Next steps

1. Owner approves or edits this record.
2. Update `PRIVACY_RULES.md` and the player notice to match.
3. Implement section 7 in small steps, with tests.
4. Short legal review for the regions where the game is distributed.

# Zero-data architecture — owner decision of 6 December 2026

Status: **proposed by the owner in chat on 6 December 2026. Nothing here is implemented yet.** This record states the goal and the plan; it is not legal advice and does not prove that any code exists. Implementation and evidence go in `SUIVI_PHASES_RIXE.md`. It would replace the Epic-account decision of `DECISIONS_ONLINE_MODES_2026-12-03.md` section 1 once approved.

## 1. Owner's goal (translated from a dictated message)

- The owner collects **no player data** and runs **no server**. Players host their own matches.
- Players can play without an account, **add friends**, keep their **friends list and progression**, and play together.
- The owner wants to stay as anonymous as possible and to have no data-protection duties for player data.

## 2. Design

1. **Local identity.** At first launch the game creates a random identifier (UUID v4) saved on the player's PC. It is not derived from the hardware, the IP or any account.
2. **Local saves.** Progression, settings, friends list and block list live in `Saved/` on the player's PC. Nothing is uploaded.
3. **Friends without a server.** Two ways to add a friend:
   - in a match: "add" stores the other player's display name and random identifier locally;
   - by a friend code (display name plus random identifier) exchanged outside the game.
4. **Playing together.** The friend gives the host's private match code. Hosts are players, not the owner. No "who is online" list and no one-click join (both need a central service).
5. **Export and import.** A button exports a save file or code so a player can move to another PC.
6. **Deletion.** A "Reset my data" button deletes the local files. The owner holds nothing to delete.
7. **No reports sent to the owner.** Keep local block and mute. Do not send reports or contact details to any service run by the owner.

## 3. Open points (must be checked before relying on this)

- **Connectivity.** Without a relay, players behind a home router may not reach each other. Epic's EOS relay is the usual free fix. If EOS is kept for connection only (anonymous device-id login, no Friends, no Presence, no Reports), Epic holds an anonymous id: check Epic's terms and who is the controller of that data. Alternative: a self-managed relay, which makes the owner a processor of IP addresses, so it is not zero-data.
- **IP addresses.** Players see each other's IP in direct peer-to-peer play. This is a privacy risk for players, and should be stated in the player notice. Prefer relayed connections.
- **Anonymity of the owner.** Zero collected data reduces the owner's obligations a lot, but it does not guarantee zero legal responsibility or total anonymity: a store or platform (Epic, Steam, itch.io) requires the publisher's real identity, and consumer, licence and minors-protection rules can still apply. A short legal review before the official release is recommended (see `PRIVACY_RULES.md` section 3).
- **Cheating and safety.** Without central reports, abuse handling is local only.
- **Existing code.** Parts of the current code use EOS Auth, Friends, Presence and Player Reports (`PRIVACY_RULES.md` section 1). These would be removed or made optional. Not done in this record.

## 4. Next steps

1. Owner approves or edits this record.
2. Update `PRIVACY_RULES.md` and the player notice to match.
3. Implement the local friends list, the random id, export/import and "Reset my data".
4. Decide the connection method (EOS relay for connection only, or another).
5. Short legal review for the regions where the game is distributed.

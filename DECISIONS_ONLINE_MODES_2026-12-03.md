# Online identity and mode sizes — owner decisions of 3 December 2026

Status: approved by the owner in chat on 3 December 2026. This record states decisions; it does not prove that anything is implemented. Implementation and evidence live in `SUIVI_PHASES_RIXE.md`.

## 1. Superseded: online identity and sign-in

The owner decision of 6 December 2026 in `DECISIONS_ZERO_DATA_2026-12-06.md` supersedes this section in full. FRAYSHIFT must not require or integrate EOS Connect, Epic Account Services, an Epic account, Steam identity, or another third-party identity provider. The approved target is a locally generated pseudonymous identity, local friends list and player-controlled local saves, with player/community-hosted matches and no publisher-operated online service.

The earlier hybrid EOS sign-in plan below is retained only as historical context; it is not an approved implementation target. The mode-size and team-deathmatch decisions in sections 2 and 3 remain separate gameplay decisions.

## 2. Mode sizes: use the common industry standard

Owner's words (translated): "For the different game modes, look up on the internet what the standard is, for example what a Domination usually is, and do the same."

References requested by the owner: Call of Duty, XDefiant and Apex Legends (their arena modes, not the battle royale). Call of Duty is the spec's stated inspiration (sections 1 and 26); XDefiant and Apex confirm the 6v6 core size. The values are **starting values**, to be adjusted after real tests. They only apply to a mode once that mode exists: this record does not move any mode of sections 48–89 forward in the roadmap.

| RIXE mode (spec) | Standard format | Players | Common win condition (reference) | Source quality |
|---|---|---|---|---|
| Team deathmatch (current arena) | 6v6 | 12 | CoD: 100 kills (MW3 2023) or 75 (MW 2019), 10 min; Apex TDM: 50 kills, 10 min | Found (sources 1, 2, 8) |
| Domination (51) | 6v6, 3 zones | 12 | 200 points (CoD), holding 2 of 3 zones; XDefiant Domination 6v6, 3 flags; Apex Control 9v9, 3 zones | Found (sources 2, 3, 7, 8) |
| Search and destroy (49) | 6v6, one life per round, 2 sites | 12 | First to 6 rounds (common setting) | Team size found (source 4); round count not verified |
| Capture the flag (53) | 6v6 | 12 | 3 captures (common setting) | Not verified |
| Gunfight (59) | 2v2 | 4 | First to 6 rounds | Team size found (source 5); round count not verified |
| Gun game (52) | Free-for-all | 8 | Finish the weapon sequence | Not verified |
| One in the chamber (54) | Free-for-all | 8 | 3 lives, most points wins | Rules found (source 6); size not verified |
| Prime (58, bounty-style FFA) | Free-for-all | 8 | Score limit, 10 min (XDefiant Hot Shot is the team version, 6v6) | Size not verified; Hot Shot found (source 7) |
| Infection (57) | 1 infected vs the rest | 12–18 | Survivors win if one survives the timer | Rules found (source 3); size not verified |
| Paint / surface conquest (82) | 6v6 | 12 | Most surface at the end of the timer | No direct standard (closest: Splatoon Turf War 4v4) |
| Timed parkour (48) | Solo, others optional | 1–8 | Best time | No standard |
| Co-op campaign (50) | Co-op | 1–4 | Mission | Common co-op size, not verified |

Notes:
- Spec section 3 keeps "up to 10 v 10 when performance and stability allow" as a ceiling target. 6v6 is the standard size for the core modes; a larger playlist (for example 10v10) stays possible later, after the 20-pawn performance budgets of SUIVI section 64 are met.
- Bots fill the free seats according to the playlist (spec 28.1); humans count toward the sizes above, bots do not reduce the human seats.
- Score limit of the current arena: changed by section 3 below (100 instead of 20).

## 3. Team deathmatch: first team to 100, or the higher score after 10 minutes

Owner's words (3 December 2026, afternoon, translated from a dictated message): "The standard score: per team, [100] eliminations. So no longer 20 but 100. And do what you think is best." The dictation reads "sans élimination"; with "so no longer 20 but 100" it is taken as "cent éliminations" (100 eliminations per team). This replaces the owner decision of 24 November 2026 (score limit 20).

- **Score limit (owner decision):** the first team to reach **100** eliminations wins. A team point is still scored only when an enemy eliminates a player of the other team (`DECISIONS_GAMEPLAY_2026-11-25.md`).
- **Time limit (RIXE choice, under "do what you think is best"):** **10 minutes**, the standard of the references above (Call of Duty: 100 kills or 10 min; Apex TDM: 10 min). When the time runs out, the team with the higher score wins.
- **Equal scores when the time runs out (RIXE choice):** an official **draw** (banner "ÉGALITÉ"), then the match restarts as after a victory. No overtime for now: spec section 70 allows a mode to declare a draw and forbids a random winner; an overtime rule stays possible later under section 70 (off in ranked until proven).
- The clock is run and checked by the host (server), never by a client (spec 70.15). The time left and the score to reach are shown at the top of the screen.
- Test builds only: a test host may shorten the match (`rixe.match.ScoreLimit`, `rixe.match.TimeLimit`, not present in Shipping builds), so the network tests that need match restarts keep running in minutes. Official builds always play the values above.
- These are starting values, to be adjusted after real tests, like the sizes of section 2.

## Sources (consulted 3 December 2026)

1. Screen Rant, "Call of Duty: Modern Warfare: Multiplayer Game Modes Explained": https://screenrant.com/call-of-duty-modern-warfare-multiplayer-modes/
2. Breakingpoint, "Every Game mode in Modern Warfare 3": https://breakingpoint.gg/posts/every-game-mode-in-modern-warfare-3
3. Call of Duty, Black Ops 6 Domination guide: https://callofduty.com/guides/blackops6/modes/call-of-duty-guides-black-ops-6-multiplayer-mode-domination
4. ExpertBeacon, "The Ultimate Guide To Call Of Duty Party Sizes": https://expertbeacon.com/what-is-the-max-party-size-in-cod/
5. Medium / DreamTeam, "Call Of Duty Modern Warfare: Multiplayer Modes In 2020": https://medium.com/dreamteam-media/call-of-duty-modern-warfare-multiplayer-modes-in-2020-4472cbffe761
6. Activision blog, "Mode Recon: One in the Chamber" (18 June 2020): https://blog.activision.com/call-of-duty/2020-06/Mode-Recon-One-in-the-Chamber

7. Siege.gg, "XDefiant game modes list" and esports.gg, "How many people can play in an XDefiant match?" (every XDefiant match is 6v6): https://siege.gg/news/xdefiant-game-modes-list , https://esports.gg/guides/xdefiant/how-many-players-are-in-an-xdefiant-match
8. EA Help, "Every Apex Legends game mode and how they work" and esports.gg TDM guide (TDM 6v6, 50 kills, 10 min; Control 9v9): https://help.ea.com/en/articles/apex-legends/game-modes/ , https://esports.gg/guides/apex-legends/the-quintessential-guide-to-team-deathmatch-in-apex-legends

Several official pages (callofduty.com mode guides, the Call of Duty wiki) could not be fetched during the research; values marked "not verified" come from common practice and must be checked before they are presented as facts.

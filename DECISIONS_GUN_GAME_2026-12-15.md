# Gun Game rules — owner decisions of 15 December 2026

Status: **approved by the owner in chat on 15 December 2026** ("Validate everything"), answering the proposal in
issue #262 (comment 7749230701). This record states decisions; it does not prove that anything is implemented.
Implementation and evidence live in `SUIVI_PHASES_RIXE.md`.

It settles the rules that spec section 52 leaves to the owner, inside the PC 1.0 scope of
`DECISIONS_PC_SCOPE_2026-12-12.md`. **No requirement is removed from the specification.**

## 1. Reference and format

Owner's words (translated): "Do the same Gun Game as Black Ops 2." Free-for-all, 8 players, on Arena or Depot, as in
issue #262. Same first weapon and same sequence for everyone; the first kill with the last step wins (spec 52.1).

## 2. Rules

| # | Rule | Decision |
|---|---|---|
| 1 | Weapon sequence | One step per weapon of the current game, so **8 steps**: AR → SMG → Shotgun → LMG → DMR → Sniper → Revolver → Pistol. Tunable after play. |
| 2 | Suicides and falls | Demotion of one level (never below step 1), no credit to anyone. The existing respawn delay applies (3 s, +1 s after a suicide, SUIVI section 37). |
| 3 | Simultaneous eliminations | The server processes eliminations one at a time, in its own event order, and logs each. If two last-weapon eliminations land in the same server tick, the match ends as a draw between those two players; otherwise the first one processed wins. |
| 4 | Disconnect and rejoin | Level kept if the same player rejoins the same match; a new match starts everyone at step 1. |
| 5 | Duration and tie | 10 minutes, as the team deathmatch. At time up: highest level wins; tie on level → most eliminations in total; still tied → draw. |
| 6 | Assists | Out of scope: the game does not track them (PR #269 / SUIVI section 143). |
| 7 | Melee | A melee kill does not advance the killer; the victim drops one level. Spec 52.1 makes this optional for the first prototype; the owner approved it for the first version. It needs a server-confirmed melee kill. |

Also from spec 52.1 and 52.2: mode statistics are kept apart from career stats and from XP and mastery; no
equipment or ability outside the weapon sequence.

## 3. More weapons later

Owner's words (translated): "Later in the real game there will be many more weapons. Many more are planned; there
are just not many at the start."

Consequence for the design: the weapon sequence must be **data, not a hard-coded list**, and its length must not be
fixed at 8. New weapons are added to the sequence when they enter the game, and the win condition stays "a kill
with the last step". The 8-step order above is the starting version only.

## 4. Not decided here / not verified

- That all 8 weapons exist as usable weapon classes in game, and that the game distinguishes a melee kill from
  other kills: not checked. Both belong to the implementation.
- The Black Ops II details: the exact weapon order and final weapon of that game are not reproduced (not verified);
  only the behaviours in the table are adopted. Sources read on 15 December 2026: Call of Duty Wiki (Gun Game page:
  party game mode in Black Ops II, free-for-all, suicide demotion), a Cold War Season 2 patch-note report (20 weapons,
  one-level set-back after a melee kill).
- Implementation: free-for-all scoring and spawns are new work, and the match end is team-based today
  (`Source/fps/Private/RixeMatchClock.cpp`). Acceptance still needs a multi-client test, on separate machines when
  possible (spec 52, issue #262).

## 5. Additional owner decision — 30 December 2026, 18h00 Paris

Bot eliminations advance the Gun Game ladder only in local standalone games and private listen-host matches. Public matches keep player-only ladder progression. The game server decides the mode at the start of each match; no client-supplied flag can enable it. A player must still use the current ladder weapon; bot deaths do not create fake player standings, and bot kills do not award career XP or mastery. Deaths caused by bots continue not to demote players. The rest of the approved ladder, end-of-match and suicide rules are unchanged. Implementation and actual validation are tracked separately.

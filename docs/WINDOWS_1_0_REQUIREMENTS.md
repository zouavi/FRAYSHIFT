# Windows 1.0 requirements: what is proven, what is not

**Latest evidence, 28 December 2026:** [SUIVI §260](../SUIVI_PHASES_RIXE.md#260-windows--intégration-github-et-stabilité-sur-un-pc-28-décembre-2026) records the integrated source, runtime-equivalent private build, regression limits and Shipping ZIP. The older evidence columns below remain dated; section 6 is updated for the candidate. No phase is newly accepted.

See the [27 December Windows regression report](QA_WINDOWS_2026-12-27.md) for subsequent local tests and remaining gaps.

**State on 26 December 2026.** This table compares the approved Windows 1.0 scope with the evidence that exists. It validates no
phase: only phases 0 and 1 are formally validated, and only the owner can accept another one.

Sources: [PC scope of 12 December](../DECISIONS_PC_SCOPE_2026-12-12.md), [PC completion plan](PC_COMPLETION_PLAN.md),
[ROADMAP](../ROADMAP.md), the exit criteria of [spec 12.2](../spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md) and
[spec 15](../spec/015-conditions-minimales-d-une-alpha-publique.md). "§" is a section of [SUIVI_PHASES_RIXE.md](../SUIVI_PHASES_RIXE.md),
which holds the evidence and its conditions.

**Reference code.** "Current code" below means `be3aff5`, the code of `main` after the final search for defects (§253). It was built,
passed the automation and passed the whole packaged suite. The other checks of §251 and §252 ran on the code just before it: since then only
the HUD correction ([#439](https://github.com/zouavi/FRAYSHIFT/pull/439), §252), the reading of the match history file, a test command and comments changed. The test package is a Development build with test
commands; the Shipping package has none, so the detailed checks cannot be repeated in it.

**Newer graphics source:** e17215d was built on both Win64 Development targets and passed 129/129 automation and Blueprint compilation (§255).
The graphics and map rows below identify this newer source evidence. The packaged regression and exact Shipping ZIP are still the earlier reference; they have not been rebuilt with the graphics pass.

## States

| State | Meaning |
|---|---|
| **Current** | Checked on the earlier reference code, on one PC. |
| **Current source** | Built or tested on the newer graphics source (e17215d); not yet a new packaged release. |
| **Earlier** | Checked on an older commit. Still used because a later test or the automation of the current code covers the same system; the reason is given. |
| **One PC cannot** | Needs a second PC, another network, a clean Windows, other hardware or a person. |
| **Not done** | Not implemented, or implemented and never checked. |

A row can hold two states: the part that is proven and the part that is not.

## 1. Game modes and maps

| Requirement | State | Evidence | Missing |
|---|---|---|---|
| Team deathmatch: score limit, time limit, next match (spec 3, 6) | **Current** | Packaged `score`, `slowscore`, `time`, `respawn` (§251); standard rules and a 60 s match run again (§252) | A whole match played by hand |
| Gun Game: free-for-all, eight weapons in order, level kept on rejoin, ten-minute limit (spec 52, rules 1 to 5) | **Current** | Automation and packaged short ladder (§251); full ladder won in a package (§§216, 223); full ladder run again (§252) | Two machines; Shotgun feel ([#262](https://github.com/zouavi/FRAYSHIFT/issues/262)) |
| Gun Game: melee elimination takes one level from the victim (rule 7) | **Not done** | The rule exists in the match code and its automation; the game has no melee attack | A melee attack and its animation (#262) |
| Gun Game statistics kept apart, no XP | **Current** | Automation; §189 | |
| Maps Arena and Depot, chosen by the host | **Current** | §§152, 185, 251, 252 | Balance judged by players (spec 15) |
| Visual finish of both maps | **Current source**, owner acceptance not done | Arena and range §245, Depot hall §246, quality tiers on e17215d (§255), eye-level pass on e017a9b (§256) | Estuaire Balanced shadow sample improved. Ultra spikes on Arena and Depot, packaged performance and owner visual acceptance remain open ([#293](https://github.com/zouavi/FRAYSHIFT/issues/293)) |
| Bots fill the teams and play | **Current** | §§157, 217, 219; every packaged match | Bot movement judged by a player |

## 2. Combat and network (phase 2)

| Requirement | State | Evidence | Missing |
|---|---|---|---|
| Damage, score and respawn decided by the server | **Current** | Automation; §§130–131, 172, 174, 175 | Findings of §172 that wait for an owner decision |
| Same match on the host and its clients, with delay and loss | **Current** | `conditions` on Arena (§§251, 253) and Depot (§252); `views` 3 of 3 once its test command was corrected (§253) | Two machines ([#250](https://github.com/zouavi/FRAYSHIFT/issues/250)). One earlier failure of `views` is not explained (§253) |
| Joining late, leaving, coming back, match restart | **Current** | Arena §251, Depot §252 | Two machines. The early client exit is not reproduced and not explained ([#296](https://github.com/zouavi/FRAYSHIFT/issues/296)); joins during a restart are corrected: refused player (§235), HUD drawn twice (§252) |
| Joining over the Internet | **One PC cannot** | The owner reported one direct join and one reconnection on two PCs of the same network (test.9) | Private code on two PCs, two distinct networks (#250) |
| Performance limits with 20 characters | **Current** on this PC | Owner limits reached: Arena 11.99 / 16.65 ms, Depot 11.05 / 14.18 ms (§§237, 238); Depot after its new hall §246 | Other hardware |
| Ranked mode disabled | **Current** | No ranked mode in the code, the settings or the menus (§223) | |

## 3. Profile, friends, hosting (phases 3 and 4)

| Requirement | State | Evidence | Missing |
|---|---|---|---|
| Local profile and friends, kept after a restart; no account | **Current** | Automation; packaged `names`, `private` (§251); §§86–90 | |
| Connection code: created, used, revoked | **Current** | `private`, `capacity` (§251); Arena and Depot §§183, 186 | Two PCs, two networks (#250) |
| Return to a private match after a lost connection | **Current** | `rejoin` (§251); §§191, 211 | Two PCs |
| Private lobby, several matches in a row, both modes | **Current** | `lobby` (§251); §§186, 187, 223 | Two PCs |
| Host moderation: exclude, ban, block; ban kept after a restart | **Current** | Arena §251, Depot §252 | A ban by address needs an owner decision (§172) |
| No client learns another client's address | **Current** | Arena §251, Depot §252 | Two PCs |
| Dedicated server executable | **Not done** | Target and [guide](DEDICATED_SERVER.md) only | Engine source, or move after 1.0: owner decision ([#253](https://github.com/zouavi/FRAYSHIFT/issues/253)) |

## 4. Saves and progression (phase 5)

| Requirement | State | Evidence | Missing |
|---|---|---|---|
| Local saves: restart, damaged file, oversized file, older version | **Current** | Automation; `menubackup` (§251) | Interruption by a real power cut |
| XP and levels | **Current** | `xp` on Arena (§251) and Depot (§252) | Two machines ([#255](https://github.com/zouavi/FRAYSHIFT/issues/255)) |
| Match history and career statistics | **Current** | `history` (§253); §244; file limited to 64 KB (§253) | 500 matches played one after the other; the limit itself is covered by the automation |
| Encrypted backup restored in another profile | **Current** | `restore` (§251); §225 | A second PC ([#254](https://github.com/zouavi/FRAYSHIFT/issues/254)) |
| Readable export, full reset | **Earlier** | §§202, 224; the automation of the current code covers both | |

## 5. Settings, interface, information

| Requirement | State | Evidence | Missing |
|---|---|---|---|
| Keys and movement settings | **Current** | `keys`, `sprint`, `motion` (§251); §§206–208, 242 | Physical keyboard by a person |
| Field of view, display, interface size | **Current** | `fov`, `display` (§251); §§193, 203, 204 | Other screens |
| Graphics presets and frame pacing | **Private Development, one PC** | §257, [settings, limits and 18 paired samples](MAP_QUALITY_FINISH.md), 1cf7f69 | Sustained performance, visual review, other GPUs and displays, provider licences and integration |
| Volumes and sound indicator | **Earlier** | §§143, 198, 242; automation of the current code | Listening by a person ([#258](https://github.com/zouavi/FRAYSHIFT/issues/258)) |
| Crosshair | **Earlier** | §153; restored with a backup in `restore` (§251) | |
| Team colours (spec 88) | **Current** for the settings and their effect | `colours` (§251, one of its runs inconclusive); §§154, 214, 241 | Every palette on both maps under varied light; a colour-blind person ([#263](https://github.com/zouavi/FRAYSHIFT/issues/263)) |
| HUD, radar, team pings, death summary | **Current** | `pings`, `recap` (§251); §§227, 239–241 | The hit zone of the death summary is not shown (§199) |
| Gamepad in the menus | **One PC cannot** without the device | Simulated input only (§§239, 243) | A real gamepad (#263) |
| Local bug report (spec 69) | **Earlier** | §§123, 205; automation of the current code | [#360](https://github.com/zouavi/FRAYSHIFT/pull/360) would remove more private data from its log extract: owner decision |
| Showcase website (spec 83) | **Current** | Online, names test.10 as a test version | Review of the current text by the owner |

## 6. Package, rights and publication (phases 6 and 7)

| Requirement | State | Evidence | Missing |
|---|---|---|---|
| Build and automation | **Private runtime-equivalent source** | `8987d09`: 139/139 RIXE, 366 Blueprints without error or warning; Rust CI is integrated and green on #455 (§260) | No fresh UE build of the merge SHA |
| Packaged regression | **Private Development, one PC** | 29/30 initial, Gun Game separate strict retest passed, 2/2 additional Depot runs (§260) | Instability retained; two PCs/networks and human checks |
| Shipping package | **Private**, one PC | ZIP of `8987d09`: content, notices, three starts, language persistence, Depot lobby and bot-match start (§260) | Full hand-played host/client match on both maps, clean Windows |
| Start on a clean Windows | **One PC cannot** | The Visual C++ installer is in the ZIP (§221) | Windows without the runtime ([#257](https://github.com/zouavi/FRAYSHIFT/issues/257)) |
| No secret, no private file | **Current** | §254 | |
| Licences and provenance | **Private candidate**, with limits | `8987d09` exact ZIP: 53 components, 330 project packages, 3,221 paths checked, no blocked/unknown/missing portrait (§260) | Noncommercial restrictions remain; no distribution or commercial clearance |
| Rollback | **Earlier** | Git history and older packages; test.7 to test.9 kept as withdrawn drafts | A written procedure tried from start to end |
| Known defects closed or accepted by the owner | **Not done** | Ten open issues, listed below | |
| Formal acceptance of the Windows version | **Not done** | | Owner, after all the rows above |

## 7. What stays open

**Issues.** [#250](https://github.com/zouavi/FRAYSHIFT/issues/250) two PCs and two networks;
[#253](https://github.com/zouavi/FRAYSHIFT/issues/253) dedicated executable;
[#254](https://github.com/zouavi/FRAYSHIFT/issues/254) restore on a second PC;
[#255](https://github.com/zouavi/FRAYSHIFT/issues/255) XP on two machines;
[#257](https://github.com/zouavi/FRAYSHIFT/issues/257) clean Windows and publication;
[#258](https://github.com/zouavi/FRAYSHIFT/issues/258) listening and feel;
[#262](https://github.com/zouavi/FRAYSHIFT/issues/262) melee elimination and Gun Game on two machines;
[#263](https://github.com/zouavi/FRAYSHIFT/issues/263) gamepad and colours;
[#293](https://github.com/zouavi/FRAYSHIFT/issues/293) visual acceptance;
[#296](https://github.com/zouavi/FRAYSHIFT/issues/296) early client exit.

**Set aside by the owner for later:** tests on two physical PCs and on distinct networks, virtual machine or clean Windows, other
hardware, Steam Deck, consoles, the modes after 1.0, extra gamepad buttons, on-screen keyboard.

**Decisions of the owner:**

1. Dedicated server: engine source now, or after 1.0 (#253).
2. Melee attack for Gun Game rule 7: before or after 1.0 (#262).
3. Remaining historical pull requests: [#347](https://github.com/zouavi/FRAYSHIFT/pull/347) (release test discovery delivered by #455; review any remaining historical documentation), [#356](https://github.com/zouavi/FRAYSHIFT/pull/356) (isolated Rust prototype; current save-recovery parity unproven). Previous PRs were integrated or closed as superseded; their branches and history remain.
4. Ban by a hash of the address (§172); health at a respawn and numbers of the distinctions (§210).
5. Visual finish of the maps (#293), sounds and feel (#258), text of the website.
6. A match by hand in the exact private ZIP, then its publication or not (#257).
7. Manual validation of the implemented frame limit and vertical synchronisation controls in a Windows package (spec 30, §255).

## 8. Keeping this table true

Update a row only with a result recorded in SUIVI, with its commit and its limits. A change in `Source/`, `Content/` or `Config/`
turns "Current" into "Earlier" for the systems it touches until they are tested again.

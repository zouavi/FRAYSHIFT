# Windows 1.0 requirements: what is proven, what is not

**Latest evidence, 30 December 2026 (SUIVI section 285).** Main and jeu-unreal match `0a8a534` (#488; all three post-merge workflows succeeded). The four-language Development candidate `d1241a2` passed two Win64 builds, 147/147 RIXE, 12/12 localization tests, 327 portable and 60 release checks, and 825 cooked packages; seven menu routes and a partial team match on Depot passed. English is the default; FR, zh-Hans and Japanese are selectable, preference persists locally. The private Shipping ZIP of `fc2b3e7` is older (three languages, 586,781,109 bytes; SHA-256 `ec9600c374fdfdb0c4f99f387a2143b7c6b71f2786ef04212ff625c224e44a98`); an isolated 75-second startup and provenance checks passed, but no complete match on this ZIP. After #293, build and test a new private four-language Shipping ZIP. #296 cold Depot test on 29 December passed with two transitions (#480, SUIVI section 277); no cause proven, retest only on fresh failure or targeted final regression. GPU, dedicated server, VM and physical two-machine tests remain deferred as directed by the owner. The following dated evidence is historical and does not imply acceptance.

**Integration audit, 29 December 2026 (§284).** Both remote branches were at `d73e8da` when checked. PRs #480–486 merged with 21 successful push workflows. On the earlier `561abeb5` package, the lobby suite passed 8/8. The modes suite passed 6/7 initially, then the corrected history check passed separately (§§280–281). The latest Depot run completed two transitions without an early exit (§277). Its cause remains unknown. The private Shipping ZIP at `765e261` started for 75 seconds. No match is proven on that ZIP.

**Local candidate `cb45e955`.** Arsenal, lobby, HUD, radar and the translated rename error passed both Win64 Development builds and the tests recorded in §284. Three packaged UI runs covered FR team play on Depot and Gun Game on Depot (EN) and Arena (zh-Hans), including the 2D/3D round trip. Only EN reached match end by timeout and returned to the lobby. The raw Development package includes the debug DLL excluded by the release script. At the time of this local audit, Shipping and remote CI were unverified; #487 subsequently integrated this work with green CI. The older table uses the reference revisions stated below. Only phases 0 and 1 have formal acceptance.

**Windows evidence, 29 December 2026.** [Development §261](../SUIVI_PHASES_RIXE.md#261-windows-p6) covers `a2a8f7d`. [Shipping §262](../SUIVI_PHASES_RIXE.md#262-shipping-windows) covers `f10f6a4`. Only phases 0 and 1 have formal acceptance. [Test-harness diagnostic §263](../SUIVI_PHASES_RIXE.md#263-diagnostic-views) distinguishes a teardown accounting defect from remaining intermittent observations. [Transition-counting diagnostic §264](../SUIVI_PHASES_RIXE.md#264-contrôle-réseau-et-comptage-des-transitions) records the further correction in PR #463, with an unsuccessful and a successful controlled run; the intermittent runtime symptoms remain unresolved.

**Later one-PC evidence (29 December, §§265–269):** source `561abeb5` passed 146/146 Unreal tests and both Win64 Development builds; the private Development package passed a packaged XP smoke test. The additional protected Arena spawn destinations passed a full Gun Game test and team matches; bot early-hit results were mixed. The latest instrumented network run passed, but earlier intermittent issues remain unresolved. The isolated Rust diagnostic agreed with the native oracle on 69 synthetic cases (not a general compatibility proof or runtime integration). The latest graphics sweeps and CPU profile locate bottlenecks without claiming a speed-up. Estuaire was not cooked in the Windows 1.0 package. No new Shipping ZIP, multi-hardware validation, publication clearance or formal phase acceptance is implied.

**Cloud tools, 29 December (§270):** #470–472 improve the network log analyser, reproducibility of headless test launchers and six-preset performance comparison. 316 portable and 60 release tests passed; no new Windows runtime results or Shipping publication.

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
The dated entries below preserve their original scope. See section 6 for the latest packaged evidence.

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
| Visual finish of both maps | **Current source**, owner acceptance not done | Arena and range §245, Depot hall §246, quality tiers on e17215d (§255), eye-level pass on e017a9b (§256) | Estuaire Balanced shadow sample improved. Ultra frame pacing remains limited, with one measured 1080p Arena sweep in §261; sustained measurements on both maps and owner visual acceptance remain open ([#293](https://github.com/zouavi/FRAYSHIFT/issues/293)) |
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
| Encrypted backup restored in another profile | **Private Development** | `restore` and `menubackup` on `a2a8f7d` (§261) | Second PC (#254). Keep #356 separate from recovery |
| Readable export, full reset | **Earlier** | §§202, 224; the automation of the current code covers both | |

## 5. Settings, interface, information

| Requirement | State | Evidence | Missing |
|---|---|---|---|
| Keys and movement settings | **Current** | `keys`, `sprint`, `motion` (§251); §§206–208, 242 | Physical keyboard by a person |
| Field of view, display, interface size | **Current** | `fov`, `display` (§251); §§193, 203, 204 | Other screens |
| Graphics presets and frame pacing | **Private Development, one PC** | §261, six presets, custom shadows off, FSR, XeSS, Reflex and fallback. §269 adds paired reference/current 1080p Arena sweeps and Depot measurements; Ultra is GPU-limited at approximately 73 ms GPU time. The Arena CPU profile identifies animation and movement as slow-frame contributors. | Like-for-like optimization, sustained performance, real multi-hardware validation per [benchmark procedure](PHASE2_BENCHMARK.md#extend-validation-to-different-pc-classes-29-december-2026), visual review and distribution terms |
| Volumes and sound indicator | **Earlier** | §§143, 198, 242; automation of the current code | Listening by a person ([#258](https://github.com/zouavi/FRAYSHIFT/issues/258)) |
| Crosshair | **Earlier** | §153; restored with a backup in `restore` (§251) | |
| Team colours (spec 88) | **Current** for the settings and their effect | `colours` and `colours_depot` on current private Development (§275), with eight real Ultra screenshots; §§154, 214, 241, 251 | Human visibility under varied light, a colour-blind person and actual controller ([#263](https://github.com/zouavi/FRAYSHIFT/issues/263)) |
| HUD, radar, team pings, death summary | **Current** | `pings`, `recap` (§251); §§227, 239–241. Head/body labels are implemented since the 11B integration (`17adee6`); one-PC Development `a2a8f7d` native client logs contain both labels, including mixed zones. | Owner visual HUD review in four languages; Japanese Development HUD sampled (SUIVI section 285). No finer body-zone granularity claimed. |
| Gamepad in the menus | **One PC cannot** without the device | Simulated input only (§§239, 243) | A real gamepad (#263) |
| Local bug report (spec 69) | **Source verified** | #360 closed. Its README, redact.rs and report.rs match main. #452 provides Rust CI. | No fresh end-to-end privacy review of a real report |
| Showcase website (spec 83) | **Current** for the public test.10 showcase | The former test.8 ZIP returned 404. After owner approval, gh-pages `ca7fb700` deploys the existing test.10 page; live site, release, ZIP and SHA-256 links returned HTTP 200 (§270). | Future content changes require owner review; download integrity was not rerun |

## 6. Package, rights and publication (phases 6 and 7)

| Requirement | State | Evidence | Missing |
|---|---|---|---|
| Integrated Development checks | **Local** | `cb45e955`, §284, 327 portable and 60 release tests | Later source integrated in #487/#488 with green CI; four-language Shipping and human acceptance remain. |
| Build and automation | **Private Development** | `a2a8f7d`, Win64 Editor and Game, 143/143 RIXE, 366 Blueprints clean, 293 portable and 58 release tests (§261) | 20 startup condition errors before automation |
| Packaged regression | **Private Development, one PC** | `a2a8f7d`, 29/30 stable, `views` failed, inconclusive, passed (§261). Gun Game passed this time. | §263 separates terminal teardown accounting from an internal gap on a degraded network and a separate movement-correction count. Both later runs failed; keep earlier instability (§260). Two PCs and human checks pending |
| Shipping package | **Private**, one PC | Latest private ZIP of `fc2b3e7`, verified extraction and 75-second startup (§285); earlier Arena and Depot play on `f10f6a4` (§262) | New four-language Shipping ZIP, host/client matches on both maps on exact candidate, clean Windows (deferred). |
| Start on a clean Windows | **One PC cannot** | The Visual C++ installer is in the ZIP (§221) | Windows without the runtime ([#257](https://github.com/zouavi/FRAYSHIFT/issues/257)) |
| No secret, no private file | **Current** | §254 | |
| Licences and provenance | **Private candidate**, with limits | Latest `765e261`, 55 components, 330 project packages and 3,226 listed paths, no unknown origin or missing notices (§276) | Noncommercial restrictions remain. No distribution or commercial clearance |
| Rollback | **Private one-PC rehearsal** | [Procedure](WINDOWS_ROLLBACK.md), §272: private Shipping 8987d09 → f10f6a4 → 8987d09, three 75 s starts, 8 synthetic profile files restored prelaunch and 177 payload files unchanged | Actual career progression, forward-save downgrade compatibility, new Shipping and clean Windows; older public test.10 rejected by current layout preflight |
| Known defects closed or accepted by the owner | **Not done** | Eight open issues, listed below | |
| Formal acceptance of the Windows version | **Not done** | | Owner, after all the rows above |

## 7. What stays open

**Open issues at the audit.** [#250](https://github.com/zouavi/FRAYSHIFT/issues/250) two PCs and two networks;
[#253](https://github.com/zouavi/FRAYSHIFT/issues/253) dedicated executable;
[#254](https://github.com/zouavi/FRAYSHIFT/issues/254) restore on a second PC;
[#255](https://github.com/zouavi/FRAYSHIFT/issues/255) XP on two machines;
[#257](https://github.com/zouavi/FRAYSHIFT/issues/257) clean Windows and publication;
[#262](https://github.com/zouavi/FRAYSHIFT/issues/262) melee elimination and Gun Game on two machines;
[#293](https://github.com/zouavi/FRAYSHIFT/issues/293) visual acceptance;
[#296](https://github.com/zouavi/FRAYSHIFT/issues/296) early client exit.

**Closed as deferred, still untested by people.** #258 covers listening and input feel. #263 covers physical gamepad use and team colour visibility. Both were closed as `not_planned`.

**Set aside by the owner for later:** tests on two physical PCs and on distinct networks, virtual machine or clean Windows, other
hardware, Steam Deck, consoles, the modes after 1.0, extra gamepad buttons, on-screen keyboard.

**Decisions of the owner:**

1. Dedicated server and multi-machine validation have been deferred by the owner for now (#253); retain the requirement, not a phase acceptance.
2. Melee attack for Gun Game rule 7: before or after 1.0 (#262).
3. [#356](https://github.com/zouavi/FRAYSHIFT/pull/356) is a draft at `86fbe6f`. The compatible reader addresses the eight earlier differences (§261). The 69-case comparison found zero differences and preserved all 75 fixture hashes. Five canonical cases and 23 primary/backup folders also matched (§278). Strict validation remains separate. Only C++ reads saves in the game. Owner review is required before merging the prototype and workflow. #347 was superseded by #455–457 and closed.
4. Ban by a hash of the address (§172); health at a respawn and numbers of the distinctions (§210).
5. Visual finish of the maps (#293), sounds and feel (#258), text of the website.
6. A match by hand in the exact private ZIP, then its publication or not (#257).
7. Manual validation of the implemented frame limit and vertical synchronisation controls in a Windows package (spec 30, §255).

## 8. Keeping this table true

Update a row only with a result recorded in SUIVI, with its commit and its limits. A change in `Source/`, `Content/` or `Config/`
turns "Current" into "Earlier" for the systems it touches until they are tested again.

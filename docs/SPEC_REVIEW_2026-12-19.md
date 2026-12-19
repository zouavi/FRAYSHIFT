# Specification review: overlaps, conflicts and what actually exists — 19 December 2026

Status: **proposal for owner decision. No `spec/` file is changed by this document.** Scope, features, priorities and phases stay as approved (CLAUDE.md section 3).

Method: read `spec/INDEX.md` (93 files), grep the section files for service-dependent wording and for duplicated topics, read the candidate sections side by side, then check `Source/fps/Public` and `Tools/` on `main` at `6ebf648`. "In source" means code exists. It does **not** mean the feature is validated: only phases 0 and 1 are formally accepted (ROADMAP).

Not done: no Unreal build, no play test, no reading of all 400 KB of every section. Sections not named below were not found to overlap, which is weaker than "checked and clean". Section 70 (tie-break overtime) was not read.

## 1. Main finding: sections that contradict the 6 December decision and carry no note

`DECISIONS_ZERO_DATA_2026-12-06.md` (section 9) says it supersedes any requirement for matchmaking, central lobby/presence/reports/sanctions, server directories, relays and publisher-side progression. Only 7 spec files mention it: the preamble, 004, 012, 018, 042, 060 and 066. The sections below still read as live requirements, so a reader of `spec/` alone will plan work the owner has already ruled out.

| Spec | What it still asks for | Conflict | Suggested treatment (owner decides) |
|---|---|---|---|
| 68 Service health dashboard | Status page for authentication, groups, matchmaking, sessions | The publisher operates no service, so there is nothing to report | Retire. Keep only a local "can I reach this host" result, which is spec 61 |
| 39 Matchmaking choice, 28.1 human-priority matchmaking, 29.2 premade-aware matchmaking, 20.3 level calibration and matchmaking abuse, 26 public lobby with auto-launch, 29.8 regional ping, 17 data-driven balancing | A public queue with regions and populations | No public matchmaking exists in the approved model | Mark deferred/superseded. Keep only what a host can do locally: 29.6 team balancing before launch, 35.3 unstable-connection protection |
| 87 Automatic best-host selection | Measures every lobby player and picks the host | Needs a lobby and mutual measurements. The approved flow is a host-created connection code | Defer. A local "this host looks poor" hint is already covered by 61 |
| 61 Pre-join connection check | Tests "services or test points", compares regions | Partly compatible: a test against the host named in a code works. Region comparison does not | Keep, restricted to the target host (the roadmap already lists it as a Rust tool) |
| 17 report queue and minimal telemetry, 29.1 cancel and repair compromised matches, 38.2 integrity report | Central report queue, decisions, appeals, telemetry | The decision says no report feed, no global sanctions, no telemetry | Keep the server-operator-side parts (kick, ban, server-specific). Drop the central queue and telemetry |
| 85 Clan wars, 56 Tournaments, 38.1 Rivalries, 74 Referral | Server-computed seasons, shared accounts, rankings | Needs accounts and a trusted central authority (decision section 4) | Already "after 1.0" in the PC scope. Add a visible note that they are blocked by the decision, not just postponed |
| 69 Bug reports | "Transmitted / pending" status and a report ID the player can look up | Needs a receiver. The built Rust tool never sends anything and the player sends the file | Align the text with the tool (see section 3) |

Recommendation: add one short "Superseded or restricted by the 6 December decision" note at the top of each section above, in the same form 004 and 018 already use. This is a documentation change and needs your approval because it alters how approved sections read.

## 2. Overlapping sections: which one to keep

| Topic | Sections | Verdict |
|---|---|---|
| End-of-match statistics | 6, 19 E | Same table specified twice. **Keep 19 E** (more complete: validated events, consistency with career stats, missing data shown as missing). Reduce 6 to a pointer. The "distinctions" block in 6 has no counterpart elsewhere, keep it |
| Personal history | 36.4, 46.3, 47, 65 | Layered on purpose (46.3 extends 36.4, 65 exports it). Not duplicates. Keep |
| Repair, update, versions | 22.8, 44.1, 66 | One mechanism, explicitly cross-referenced (66 reuses 44.1, 44.1 reuses 22.8). Not duplicates. 22.8 is versioning, 44.1 is verify and repair, 66 is download comfort |
| Experimental or test environments | 29.7, 38.3, 31.2 | Three descriptions of one idea (opt-in experimental rules with isolated statistics). **Merge into 38.3** and point the others to it. In the player-hosted model this is simply a community server running different rules. 31.2 was matched by title and keywords only, not read in full |
| Pause and timeouts | 29.4, 64 | 64 is the technical pause for private games, 29.4 is competitive timeouts and forfeit. Distinct, but 29.4 depends on a ranked/competitive context that does not exist. Keep 64, defer 29.4 |
| Replays and spectating | 20.1, 40.3, 60, 89 | 20.1 is the base. 40.3 (highlights) and 89 (watch a friend) depend on it. Do not start 40.3 or 89 before 20.1. All are after 1.0 |
| Controls and accessibility | 21, 32.2, 45.3, 76, 88 | Different settings, no duplicate text found. 21 and 88 are the ones already in source |
| Voice | 44.4, 45.4, 62 | The decision allows voice only if it works without an external service. Treat all three as one deferred item |
| Gameplay consolidation | 3, 43 | 43 states it avoids duplicates. No contradiction found in the parts read. Health policy lives in `DECISIONS_SETTINGS_LICENSE_2026-11-28.md` section 4, not in the spec; I did not compare the numbers |

## 3. What actually exists, from the code on `main`

| Area | Spec | In source | Validation |
|---|---|---|---|
| Crosshair | 21 | `RixeCrosshair`, `RixeCrosshairPanel` | In source, not independently validated |
| Team colours | 88 | `RixeTeamColours`, `RixeTeamColourPanel` | In source |
| Sound indicator and sound choices | 76, 77 | `RixeSoundIndicator`, `RixeSoundPrefs`, `RixeSoundPanel` | In source; listening test is an open owner item |
| Gun Game | 52 | `RixeGunGame`, `RixeGunGameDirector` | In source; the PC plan still lists it as work to finish (#262), I did not check the issue state |
| Graphics presets | 30 | `RixeGraphicsPresets`, `RixeGraphicsPanel` | Benchmark tooling exists; game-thread target not met |
| Loading screens | 72 | `RixeLoadingScreen*` | In source |
| Local profile, friends, connection code | 18, 79 | `RixeLocalProfileSubsystem`, `RixeConnectCode`, `RixePrivateCodeSubsystem` | One-PC checks only; two physical PCs open (#250) |
| Career save, XP, encrypted export | 18, 42 | `RixeCareerSave`, `RixeCareerStats`, `RixeSecureExport` | Packaged one-PC check; second-PC restore open (#254) |
| Moderation | 17 (local part) | `RixeModeration` | In source |
| Bug report | 69 | Rust `Tools/RixeBugReport`: local queue, preview, redaction, never sends | Tests on Ubuntu and Windows CI. Matches the zero-data model; 69 should be reworded to match |
| File integrity | 44.1 | Rust `Tools/RixeIntegrity`: read-only verification | Repair and download are not built and need approval |
| Replays, clans, tournaments, referral, matchmaking, best-host, domination and other modes | 20.1, 85, 56, 74, 39, 87, 51 and others | Nothing found in `Source/fps` | Not started, consistent with the 12 December scope |

Two items in `docs/PC_COMPLETION_PLAN.md` are worth a second look: it lists Gun Game as the only extra mode for 1.0, and issue #292 is described as closed on 15 December while SUIVI 157 still says open (the plan already notes this).

## 4. Rust: where it helps and where it does not

Already built: integrity check (44.1, read-only), bug report (69, local only). In draft: career-save validator (#356, not yet compared against files written by Unreal).

Best next candidates, in the roadmap's own order, judged by value against the risk of a second mechanism:

1. **Repair and update (44.1, 66).** Highest value, but it must reuse the 22.8 versioning and needs a place to download from. That is a hosting decision (EUR 0 budget, no publisher service), so it needs an owner decision on where files live.
2. **Pre-join check against a host (61, restricted).** Small, no publisher service, fits the connection-code flow. Needs a game-side hook, so it touches Unreal.
3. **Dedicated-server helper (phase 4).** Blocked until a dedicated executable exists (#253).

Not suitable for Rust: gameplay, bots, match networking, replays (they stay in Unreal C++, per ROADMAP).

## 5. Decisions needed from the owner

1. Approve adding the supersession notes of section 1 to `spec/` (documentation only).
2. Approve merging 29.7 and 31.2 into 38.3, and reducing 6 to a pointer to 19 E.
3. Choose where repair/update files would be hosted, since it blocks Rust item 1.
4. Confirm 69 should be reworded to the local-only behaviour the tool already has.

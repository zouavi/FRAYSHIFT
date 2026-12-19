# Specification review: overlaps, conflicts and what actually exists — 19 December 2026

Status: **proposal for owner decision. No `spec/` file is changed by this document.** Scope, features, priorities and phases stay as approved (CLAUDE.md section 3).

Method: read `spec/INDEX.md` (93 files), grep the section files for service-dependent wording and for duplicated topics, read the candidate sections side by side, then check `Source/fps/Public` and `Tools/` on `main` at `6ebf648`. "In source" means code exists. It does **not** mean the feature is validated: only phases 0 and 1 are formally accepted (ROADMAP).

Not done: no Unreal build, no play test, no reading of all 400 KB of every section. Sections not named below were not found to overlap, which is weaker than "checked and clean". Section 70 (tie-break overtime) was not read.

Correction made the same day: the first version of this document grouped 31.2 with 29.7 and 38.3. After reading it, 31.2 is **not** a duplicate: it is the player feedback mechanism that 38.3 says it reuses. Only 29.7 and 38.3 are duplicates.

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
| 69 Bug reports, 31.2 structured feedback | "Transmitted / pending" status, a report ID the player can look up, central grouping of feedback, periodic published summaries | Needs a receiver. The built Rust bug-report tool never sends anything and the player sends the file | Align both texts with the local-only behaviour. 31.2 and 69 also overlap each other: 69 is the bug channel, 31.2 the balance/quality opinion channel. Keep both, say so in each |

Recommendation: add one short "Superseded or restricted by the 6 December decision" note at the top of each section above, in the same form 004 and 018 already use. This is a documentation change and needs your approval because it alters how approved sections read.

## 2. Overlapping sections: which one to keep

| Topic | Sections | Verdict |
|---|---|---|
| End-of-match statistics | 6, 19 E, 3 (contribution score) | 6 and 19 E list the same table. **Keep 19 E** (more complete: validated events, consistency with career stats, missing data shown as missing). Reduce 6 to a pointer, keep its "useful players" rule and its distinctions block. The point scale stays in 3 |
| Personal history | 36.4, 46.3, 47, 65 | Layered on purpose (46.3 extends 36.4, 65 exports it). Not duplicates. Keep |
| Repair, update, versions | 22.8, 44.1, 66 | One mechanism, explicitly cross-referenced (66 reuses 44.1, 44.1 reuses 22.8). Not duplicates. 22.8 is versioning, 44.1 is verify and repair, 66 is download comfort |
| Experimental test environment | 29.7, 38.3 | Same idea twice: an opt-in space for experimental rules with isolated statistics. **Merge 29.7 into 38.3.** 31.2 is not part of this merge |
| Pause and timeouts | 29.4, 64 | 64 is the technical pause for private games, 29.4 is competitive timeouts and forfeit. Distinct, but 29.4 depends on a ranked/competitive context that does not exist. Keep 64, defer 29.4 |
| Replays and spectating | 20.1, 40.3, 60, 89 | 20.1 is the base. 40.3 (highlights) and 89 (watch a friend) depend on it. Do not start 40.3 or 89 before 20.1. All are after 1.0 |
| Controls and accessibility | 21, 32.2, 45.3, 76, 88 | Different settings, no duplicate text found. 21 and 88 are the ones already in source |
| Voice | 44.4, 45.4, 62 | The decision allows voice only if it works without an external service. Treat all three as one deferred item |
| Gameplay consolidation | 3, 43 | 43 states it avoids duplicates. No contradiction found in the parts read. Health policy lives in `DECISIONS_SETTINGS_LICENSE_2026-11-28.md` section 4, not in the spec; I did not compare the numbers |

### Merge prepared for the two real duplicates

Prepared and checked in a scratch clone of `main` at `6ebf648` (`python Tools/split_spec.py join`, then `check`, then `python Tools/validate_project.py`: all OK). It is **not pushed**: the GitHub connector used for this work cannot upload the 400 KB generated mirror `CAHIER_DES_CHARGES_RIXE.md`, and CI rejects a spec change without it. It must be applied in a session with a normal checkout.

- `spec/006-statistiques.md`: the bullet list becomes a pointer to 19 E and the contribution scale in section 3. The sentence about valuing useful players and the distinctions block stay.
- `spec/038-...md`, 38.3 absorbs the unique content of 29.7: try upcoming official changes (weapons, maps, modes, recoil, spawns, network rules, balance), as a playlist or a community server; compare results to test goals before publishing, changing or removing an experiment; separate from ordinary community servers and from official matchmaking; preparation and public opening conditions, independent of ranked play; a note that the telemetry 29.7 mentioned stays subject to the 6 December decision.
- `spec/029-...md`: 29.7 keeps its number and heading but becomes a one-line pointer to 38.3, so existing references stay valid. The "priorities" line that mentions 29.7 points to 38.3.
- `spec/019-...md`: the reference "(section 29.7)" becomes "(section 38.3, ancienne 29.7)".
- Then run `python Tools/split_spec.py join` and `check`; `spec/INDEX.md` and the mirror regenerate.

Net effect: 5 requirement lines removed from 29.7, 4 list lines removed from 6, three lines added to 38.3 to keep what was unique. Nothing approved is dropped except the central telemetry, which the 6 December decision already forbids.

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

Rust stays outside gameplay, bots, match networking and replays (ROADMAP). Within that limit, ranked by value against the risk of building a second mechanism:

1. **Repair and update (44.1, 66).** Highest value, but it must reuse the 22.8 versioning and needs a place to download from. That is a hosting decision (EUR 0 budget, no publisher service), so it needs an owner decision on where files live.
2. **Personal statistics export to CSV/JSON (65).** Purely local, no service, and the spec already defines it. It can reuse the career-save reader written for #356, so it adds little new risk. Depends on #356 being validated against Unreal-written files first.
3. **Pre-join check against a host (61, restricted).** Small, no publisher service, fits the connection-code flow. Needs a game-side hook, so it touches Unreal.
4. **Dedicated-server operator helper (phase 4, spec 12).** Config generation, start/restart supervision, log rotation without full IP addresses (the 6 December decision forbids them in logs), server-specific ban list handling. Blocked until a dedicated executable exists (#253).
5. **Release verifier for players.** Check a downloaded ZIP against the published checksum and manifest. Close to `RixeIntegrity`, so extend that tool rather than create another.

## 5. Decisions needed from the owner

1. Approve adding the supersession notes of section 1 to `spec/` (documentation only).
2. Approve the two merges of section 2 (29.7 into 38.3, 6 as a pointer to 19 E) and have them applied from a normal checkout.
3. Choose where repair/update files would be hosted, since it blocks Rust item 1.
4. Confirm 69 and 31.2 should be reworded to the local-only behaviour the tool already has.

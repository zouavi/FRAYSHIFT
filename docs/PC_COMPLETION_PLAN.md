# PC completion plan — working directive

**As of 12 December 2026.** This orders already-approved work. It adds no feature and changes no scope:
[spec/012](../spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md) and the owner decision records stay authoritative.
Evidence lives in [SUIVI_PHASES_RIXE.md](../SUIVI_PHASES_RIXE.md). Open work is tracked in the
[GitHub milestones](https://github.com/zouavi/FRAYSHIFT/milestones).

**Goal:** the validated, complete Windows PC version (phase 7). Steam Deck and consoles start only after that.

For the Phase 2 graphics measurements, use the [Windows performance validation procedure](PHASE2_BENCHMARK.md).

## 1. Where each phase stands

| Phase | Exists today (checked on one PC) | Missing before it can be validated |
|---|---|---|
| 2 Combat and network | Server-side combat fixes, bots, sprint, slide, mantle, doors | Test on two physical PCs and two networks; performance within the provisional budgets |
| 3 Local identity and connection | Profile, friends, connection code, pseudonym | Two-PC validation; removal of the legacy EOS code |
| 4 Community hosting | Listen host, favourite servers, kick and ban, server target and guide | A built dedicated-server executable (needs a source-built engine); clients from several networks |
| 5 Local progression | Versioned atomic saves, encrypted export, full reset, career stats | Restore on a second PC; XP and levels verified in a real match |
| 6 Quality and alpha | Graphics presets, benchmark, packaged Development build | Shipping build on a clean machine; measurements on other hardware |
| 7 Complete PC version | — | Owner-approved release scope; every retained feature finished and tested |

Only phases 0 and 1 are formally validated.

## 2. Work order

One main item at a time (spec 12.1). Each item ends in a merged PR with evidence.

1. **Land work in flight:** XP and levels, server moderation, chosen sounds and sound indicator, performance baseline.
2. **Remove the legacy EOS code and configuration** (decision of 6 December, step 7). Tag a rollback point first.
   Done when: no EOS module, plugin or config is left; editor and game targets build; automation tests and
   `CompileAllBlueprints` pass; hosting and joining by code still work.
3. **Performance:** find why the default preset lost frame time since 3 December and bring it within budget.
4. **Second-machine evidence** with Windows Sandbox: join by code, match restart, disconnect and reconnect,
   encrypted restore on a clean system. This is partial evidence, not a substitute for two physical PCs.
5. **Map choice in the menu** (Arena / Depot, owner request of 12 December).
6. **Shipping build** checked on a clean system, then a new pre-release when the changes are large.
7. **Features of the PC 1.0 scope** (section 4): Gun Game, team colours, crosshair settings in the menu.

May run beside the main item because they are independent and reversible: documentation, GitHub upkeep,
the free showcase website (spec 83, published only after the owner has read it).

## 3. Needed from the owner

- [ ] Run [the two-PC test](TWO_PC_TEST.md) on two computers, ideally on two networks.
- [ ] Judge the sounds and the mouse and keyboard feel in the latest build.
- [x] Approve the PC 1.0 scope below (12 December 2026).
- [ ] Dedicated server: link an Epic account to GitHub for the free engine source, or move the executable after 1.0.
- [ ] Read the website before it goes online.

## 4. PC 1.0 scope — approved by the owner on 12 December 2026

The specification holds 89 sections, including a co-op campaign, tournaments and more than a dozen modes.
Spec 12.2 (phase 7) allows features to be marked as post-release updates. Nothing below is removed.
Record: [DECISIONS_PC_SCOPE_2026-12-12.md](../DECISIONS_PC_SCOPE_2026-12-12.md).

| In 1.0 | After 1.0 |
|---|---|
| Team deathmatch (done) and one second mode: Gun Game (spec 52) | Other modes (spec 48, 49, 51, 53, 54, 57–59, 78, 82, 84) |
| Two maps: Arena and Depot | Third map and further maps |
| Local profile, friends, connection code, listen host, moderation | Tournaments, clan wars, spectating, replays |
| Local saves, export, XP and levels | Co-op campaign (spec 50), referral (spec 74) |
| Settings: keys, FOV, graphics, sound, crosshair, team colours (spec 88) | Text translation (spec 62), stream mode (spec 60) |
| Local bug report, showcase website | Community dedicated-server executable, if the engine source is not available |

## 5. How sessions work

- At most two working sessions: each extra one costs plan quota and queues for the single Unreal install.
- One Unreal process at a time on the development PC (lock in `.claude/skills/rixe-director/PARALLEL.md`).
- Match the model to the task: a small model for searches and mechanical edits, the strongest one only for
  architecture and hard debugging. Check the weekly limit before starting a new item.
- Merge only as `CLAUDE.md` section 4 allows.

# Release evidence checklist

What to record for a release candidate before it is called a public alpha. It adds no requirement: the rows are the eight conditions of [spec section 15](../spec/015-conditions-minimales-d-une-alpha-publique.md). This file records no result; progress is in [PC_COMPLETION_PLAN.md](PC_COMPLETION_PLAN.md) and [SUIVI_PHASES_RIXE.md](../SUIVI_PHASES_RIXE.md).

Use one record per candidate (source commit, configuration, ZIP SHA-256). Mark each row pass, fail or not run, with a link to the evidence. A result for another build does not count.

| Condition | What to keep |
|---|---|
| Hosting and joining documented and tested on several networks | The [player hosting guide](PLAYER_HOSTING.md) and the results of the [two-PC procedure](TWO_PC_TEST.md), on one LAN and between distinct networks, recorded separately. |
| Leaving and reconnecting tested | Deliberate leave and rejoin, and recovery after a match restart, as separate results. Do not count an unexpected client exit as a leave. |
| Combat and score validated by the server | In a packaged match, what the host and a guest saw: damage, eliminations, respawns, final score. A connection alone or a solo performance capture is not enough. |
| No secret in the repository | The secret-scan result for the exact source commit. Check the staged package for private data separately. |
| Shipping build starts on a clean machine | The result on the exact Shipping candidate, on a PC without the development tools. The [ZIP preflight](WINDOWS_ZIP_PREFLIGHT.md) and a start on the development PC do not replace it. |
| Initial maps balanced | Play notes for each map, covering both sides and repeated spawn pressure. Performance captures do not show balance. |
| Licences of the distributed parts verified | The [package provenance check](PACKAGE_PROVENANCE_CHECK.md), notices and owner approvals for the exact package. Stop on an unknown or unapproved file. |
| Limits of player hosting stated | The player-facing text says that the host's PC runs the match, that there is no central matchmaking or relay, and that some networks refuse incoming connections. |

For each run, keep locally: date, build commit and configuration, map and preset, host and client roles, network, steps with their result, next action. Use a test profile of its own. On GitHub, share only redacted excerpts: no address, code, password, backup file, whole log or user path.

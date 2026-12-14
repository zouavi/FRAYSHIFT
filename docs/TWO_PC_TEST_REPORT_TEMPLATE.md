# Two-PC test report (template)

Copy this file, fill it in, and transcribe the result into `SUIVI_PHASES_RIXE.md`. Do not commit raw logs, join codes, passwords, backups or IP addresses. An empty or partly empty report is not evidence.

Procedure: [TWO_PC_TEST.md](TWO_PC_TEST.md). Remote tester guide: [TWO_PC_TEST_REMOTE_TESTER.md](TWO_PC_TEST_REMOTE_TESTER.md).

## 1. Run identity

| Field | Value |
|---|---|
| Date | |
| Code commit | |
| Build SHA-256 (same on both PCs? yes/no) | |
| UE version / build configuration | |
| Map used (Arena / Depot) | |
| Route (same LAN / hotspot / port forwarding / VPN name / reverse direct) | |
| PC A hardware (CPU, GPU, RAM, Windows version) | |
| PC B hardware (CPU, GPU, RAM, Windows version) | |
| Both PCs used a disposable `-UserDir`? | |

## 2. Results per step

Use only: **passed**, **failed**, **not run** (give the reason).

| Step | Result | Notes (what was seen, time taken, message shown) |
|---|---|---|
| A1 join by address | | |
| A2 5 minutes of play, same state on both screens | | |
| A3 restart client and rejoin | | |
| A4 join by temporary code | | |
| A5 revoked code refused | | |
| A6 network off 10 s, recovery time | | |
| A7 host quits, client returns to menu | | |
| A8 match end and restart | | |
| A9 sound check | | |
| B (second network) repeat of A1 to A7 | | |
| C1 profile, favourite, preset persist | | |
| C2 backup created | | |
| C3 restore on second PC matches | | |
| C4 wrong password and truncated file refused | | |
| C5 join from restored favourite | | |
| C6 full reset clears everything | | |

## 3. Network measurements (from `NetStats` lines)

| Measure | Typical | Worst |
|---|---|---|
| `rtt_ms` | | |
| `jitter_ms` | | |
| `in_loss_pct` | | |
| `out_loss_pct` | | |

## 4. Defects and limits

- Defects found (one GitHub issue each, without private data):
- Limits of this run (not covered, different route, hardware):

## 5. Conclusion

State only what the table supports. Which phase criteria are now evidenced, and which remain open? Do not mark a phase validated: only the owner does.

# Player flow checklist for Windows test builds

Run this on the latest [test release](https://github.com/zouavi/FRAYSHIFT/releases) and record its tag and commit with the results. The checklist was first written after v0.1.0-test.4 (`64f4f43`). Every box below is unchecked: nothing here is recorded evidence for any build.

## P0: start a match and leave it

On a Windows PC, extract the ZIP into a clean folder. Use a separate test profile and do not delete the player's saves. Make two mouse-driven passes: one on Arena and one on Depot. Test a local loopback client in a separate pass.

- [ ] **Menu → Play.** The main action is visible without going through the settings. The map and lobby state match the match. If the connection fails, a message explains it and lets the player go back or retry.
- [ ] **Loading → match.** The requested map opens. The loading screen disappears when the game starts and the player gets mouse and controls back. With a custom image, check that it appears and does not block entry.
- [ ] **Match → menu → new match.** After leaving and starting again, the cursor, controls and lobby information match the new state. Repeat after a match restart.

### Loopback movement check on Arena

For [#292](https://github.com/zouavi/FRAYSHIFT/issues/292), use a Win64 Development test package and record both viewpoints before and after each restart. Save both logs from the same run before repeating it. Replace the sample paths below with the files printed by the runner.

```powershell
python Tools/packaged_listen_restart_test.py --build "D:/Builds/Windows" --map arena --travels 2
python Tools/packaged_listen_restart_test.py --movement-logs "D:/QA/host.log" "D:/QA/client.log" --map arena
```

The second command reads existing logs locally. It checks the roles, map and time overlap, then orders warnings by timestamp. Each row gives the role and line number, character, coordinates and penetration depth when available (`?` otherwise). A streak counts consecutive warnings for one character in one view with gaps of at most two seconds. Travel and reconnect markers reset the count. Exit 1 flags three or more for review, 2 means invalid input, and 0 means no such sequence in the supplied logs.

- [ ] Compare both recordings near the reported times, especially around Arena coordinates (-1366, -1530, 98) and (-56, 1304). Distinguish a brief overlap from a bot that stops moving. Actor names can differ across processes.
- [ ] Record the build, role, time, location, nearby obstacle and observed duration. Keep raw logs private. Warnings alone cannot confirm a visible stall or normal movement.

## P1: a readable, predictable Arsenal

- [ ] Test one AR, one SMG and one pistol. The selected model is distinct from the equipped one, and the visible model matches the selection after equipping.
- [ ] Go back to **STANDARD**. The original look returns. Variants stay cosmetic and the eight fire-rate/damage profiles do not change.
- [ ] Open and close the Arsenal during a match. The selection behaves as intended for the local session and game controls return. Do not describe these variants as replicated to other players.

## Fix order

1. Fix anything that blocks entering or leaving a match.
2. Then fix whatever makes lobby status or weapon choice least clear.
3. Replay the affected steps on Arena and Depot; record the tested commit, map, mode (solo or loopback), result and the exact failing step.

Leave animation and visual polish until after this first pass. Loopback does not validate the [two-PC network test](TWO_PC_TEST.md). No balance change, Depot removal or new release is required.

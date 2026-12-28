# Player flow checklist for Windows test builds

Use a packaged test build that contains the features under test and record its tag or source commit plus its configuration with the results. A feature absent from the chosen build must be marked not applicable, not passed. The checklist was first written after v0.1.0-test.4 (`64f4f43`). Every box below is unchecked: nothing here is recorded evidence for any build.

## P0: start a match and leave it

On a Windows PC, extract the ZIP into a clean folder. Use a separate test profile and do not delete the player's saves. Make two mouse-driven passes: one on Arena and one on Depot. Test a local loopback client in a separate pass.

- [ ] **Menu → Play.** The main action is visible without going through the settings. The map and lobby state match the match. If the connection fails, a message explains it and lets the player go back or retry.
- [ ] **Loading → match.** The requested map opens. The loading screen disappears when the game starts and the player gets mouse and controls back. With a custom image, check that it appears and does not block entry.
- [ ] **Match → menu → new match.** Really leave the session: opening the menu with M during the match is not a pass. Start a new match without restarting the game; the cursor, controls and lobby information match the new state. Repeat after a match restart.

## P1: a readable, predictable Arsenal

- [ ] Test one AR, one SMG and one pistol. The selected model is distinct from the equipped one, and the visible model matches the selection after equipping.
- [ ] Go back to **STANDARD**. The original look returns. Variants stay cosmetic and the eight fire-rate/damage profiles do not change.
- [ ] Open and close the Arsenal during a match. The selection behaves as intended for the local session and game controls return. Do not describe these variants as replicated to other players.

## Fix order

1. Fix anything that blocks entering or leaving a match.
2. Then fix whatever makes lobby status or weapon choice least clear.
3. Replay the affected steps on Arena and Depot; record the tested commit, map, mode (solo or loopback), result and the exact failing step.

Leave animation and visual polish until after this first pass. Loopback does not validate the [two-PC network test](TWO_PC_TEST.md). No balance change, Depot removal or new release is required.

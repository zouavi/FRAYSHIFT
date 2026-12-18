# Two-PC network test procedure

Status: **full procedure not yet verified.** The owner reported a successful test.9 direct-IP join and reconnection after match restart on two PCs on the same LAN. The full playthrough, private-code and cross-network results remain open; see the [acceptance checklist](PC_ACCEPTANCE_CHECKLIST.md). It covers the open network criteria of phase 2 (direct connection) and phase 3 (temporary connection code), and the second-PC restore of phase 5, in the service-free architecture. It replaces the EOS-based steps of `SUIVI_PHASES_RIXE.md` sections 58 and 75 for these two criteria. A completed run is evidence; this page is not.

## 1. What you need

- Two Windows PCs. PC A hosts, PC B joins.
- A second network for test B (for example a phone hotspot for PC B).
- The same packaged build on both PCs. A different game version is refused at connection.
- Permission from the router owner to make a temporary inbound rule, if required for test B.

## 2. Prepare the build

Use an already-authorized **private** test package on both PCs. Record its build SHA and compare the SHA-256 of the same archive on both machines before extracting. If no suitable package is available, cook the current test commit:

```powershell
<UE_5.8>\Engine\Build\BatchFiles\RunUAT.bat BuildCookRun -project="<repo>\fps.uproject" -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive -archivedirectory="<output folder>"
```

Copy only the test build, not `Windows\fps\Saved` or any backup from the developer's checkout. Keep the candidate private; these tests do not approve redistribution.

On each PC, create a **new disposable user directory** outside the packaged build. Use a distinct path per run and keep it through restarts. For example, on PC A from the package root:

```powershell
$QaProfile = 'C:\FRAYSHIFT_QA\2026-12-14-host'
.\fps.exe "-UserDir=$QaProfile" -log -ExecCmds="rixe.net.LogStats 5"
```

Use a separate directory (for example `C:\FRAYSHIFT_QA\2026-12-14-client`) on PC B. Before testing restore or reset, check that the new game log and saves actually appear under the chosen directory. Stop if the game uses a normal profile or if the directory cannot be verified. Preserve the same `-UserDir` for every subsequent invocation on that PC.

Allow the Windows firewall prompt for private networks on PC A. If no prompt appears and PC B cannot connect, check the inbound UDP 7777 rule.

## 3. Test A: same local network

On PC A, find the local IPv4 of the active Ethernet or Wi-Fi adapter with `ipconfig`, then host from the game menu (in test.9 press M, then "Héberger une partie"). For this test use the private LAN address, not the public address or localhost.

| # | Step | Expected result |
|---|---|---|
| A1 | PC B: menu, enter the address of PC A, "Rejoindre" | PC B is in the match; the PC A log shows `Join succeeded` |
| A2 | Play 5 minutes: move, shoot each other, die, respawn, open the scoreboard (Tab) | Same positions, damage, deaths and score on both screens |
| A3 | PC B: close the game, restart it, join again | Join works; note what happens to the score (a restarted game is a new player) |
| A4 | PC B leaves. PC A: pause menu, "Partie privée", "Créer et copier le code". Send the code to PC B, which pastes it and selects "Rejoindre" | PC B joins; the PC A log shows `Connection code created` |
| A5 | PC A: "Révoquer", then PC B leaves and tries the same code again | Refused with a French message; the PC A log shows `RIXE_CODE_REVOKED` |
| A5b | PC B: enter the address of PC A without a code, "Rejoindre" | Refused: "Partie privée…"; the PC A log shows `RIXE_CODE_REQUIRED` |
| A6 | PC B: disable its network for 10 seconds, then enable it | Note: reconnection or message shown, and how long it takes |
| A7 | PC A: quit the game while PC B is connected | PC B returns to the menu with a message, no crash |
| A8 | Restart PC A's game with the same `-UserDir` and `-ExecCmds="rixe.net.LogStats 5,rixe.match.TimeLimit 60"`, host, join PC B, wait for the match to end | The match restarts and PC B stays connected |
| A9 | While playing A2, listen on both PCs: shots, hits, eliminations, footsteps, doors, menu clicks | Each is heard, from the right direction; note anything missing, too loud or unpleasant |

## 4. Test B: two different networks

1. Forward UDP 7777 on the router of PC A to the local address of PC A.
2. Connect PC B to the other network.
3. Find the public address of PC A's router (router admin page).
4. Repeat A1 to A7 with the public address. For A4, type the public address in the address field before creating the code.
5. Remove the port forwarding rule after the test.

If PC A's provider uses carrier-grade NAT (the router's WAN address differs from the public address), incoming connections will not arrive: record it, and use another host network or a virtual network (ZeroTier, Radmin VPN) as a separate, labelled case.

## 5. Test C: profile, favourites and restore on the second PC

Use only the disposable profiles confirmed in section 2. Type the `/profil` commands in the chat box of a match played alone. Use a test-only password and a test-only backup folder; never include the password or backup in a shared report.

| # | Step | Expected result |
|---|---|---|
| C1 | PC A: Amis screen, set a pseudonym and add PC B's friend code; Partie privée screen, add a favourite server; choose a graphics preset other than the current one | All are still there after restarting the game |
| C2 | PC A: `/profil dossier <folder>` then `/profil sauvegarder <password>` | A backup file appears in the folder |
| C3 | PC B: copy the file, then `/profil restaurer <password> <file>` and restart the game | Pseudonym, friend, favourite server, graphics preset and career statistics match PC A |
| C4 | PC B: repeat C3 with a wrong password, then with a copy of the file cut short | Refused with a message; nothing on PC B changes |
| C5 | PC B: join PC A from the restored favourite server | PC B is in the match |
| C6 | PC B: recheck the disposable path, then `/profil effacer confirmer` and restart with the same `-UserDir` | Pseudonym, friends, favourites and statistics are gone |

## 6. Record the result

Read logs from the chosen disposable profile on each PC. Remove private and public network addresses, join codes, secrets, passwords and local file paths before sharing excerpts. Never commit a raw log, player save or backup.

For each run, record in `SUIVI_PHASES_RIXE.md`:

- date, code commit, UE version, build configuration;
- hardware of both PCs and the network topology (same LAN, hotspot, port forwarding, VPN);
- result of each step: passed, failed or not run;
- from the `NetStats` lines: typical and worst `rtt_ms`, `jitter_ms`, `in_loss_pct`, `out_loss_pct`;
- defects and limits.

Record which map was used. Where possible, repeat the LAN join and the packaged restart check on both Arena and Depot. Do not treat loopback or Windows Sandbox evidence as a pass on two physical PCs. A passed test A does not prove Internet play. Neither test covers 12 players, IPv6, a dedicated server or the Shipping configuration.

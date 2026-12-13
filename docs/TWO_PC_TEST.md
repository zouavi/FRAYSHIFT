# Two-PC network test procedure

Status: **procedure only, never run.** It covers the open network criteria of phase 2 (direct connection) and phase 3 (temporary connection code), and the second-PC restore of phase 5, in the service-free architecture. It replaces the EOS-based steps of `SUIVI_PHASES_RIXE.md` sections 58 and 75 for these two criteria. A completed run is evidence; this page is not.

## 1. What you need

- Two Windows PCs. PC A hosts, PC B joins.
- A second network for test B (for example a phone hotspot for PC B).
- The same packaged build on both PCs. A different game version is refused at connection.
- Access to the router of PC A for test B (forward UDP 7777 to PC A).

## 2. Prepare the build

Simplest: on both PCs, download the zip of [v0.1.0-test.3](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.3), check its SHA-256 and extract it; `fps.exe` is at the top of the folder. To test a newer commit, make a package:

```powershell
<UE_5.8>\Engine\Build\BatchFiles\RunUAT.bat BuildCookRun -project="<repo>\fps.uproject" -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive -archivedirectory="<output folder>"
```

If you made the package, copy the `Windows` folder to PC B **without** `Windows\fps\Saved`: it holds the local profile and friends list of PC A.

Keep the copy private. It is a test build with embedded third-party assets, not a release.

On both PCs, start the game from the `Windows` folder with a log window and a network measurement every 5 seconds:

```powershell
.\fps.exe -log -ExecCmds="rixe.net.LogStats 5"
```

Allow the Windows firewall prompt for private networks on PC A. If no prompt appears and PC B cannot connect, check the inbound UDP 7777 rule.

## 3. Test A: same local network

On PC A, find its IPv4 address with `ipconfig`, then host from the game menu (M, "Héberger une partie").

| # | Step | Expected result |
|---|---|---|
| A1 | PC B: menu, enter the address of PC A, "Rejoindre" | PC B is in the match; the PC A log shows `Join succeeded` |
| A2 | Play 5 minutes: move, shoot each other, die, respawn, open the scoreboard (Tab) | Same positions, damage, deaths and score on both screens |
| A3 | PC B: close the game, restart it, join again | Join works; note what happens to the score (a restarted game is a new player) |
| A4 | PC B leaves. PC A: pause menu, "Partie privée", "Créer et copier le code". Send the code to PC B, which pastes it and selects "Rejoindre" | PC B joins; the PC A log shows `Connection code created` |
| A5 | PC A: "Révoquer", then PC B leaves and tries the same code again | Refused with a French message; the PC A log shows `RIXE_CODE_REVOKED` |
| A6 | PC B: disable its network for 10 seconds, then enable it | Note: reconnection or message shown, and how long it takes |
| A7 | PC A: quit the game while PC B is connected | PC B returns to the menu with a message, no crash |
| A8 | Restart PC A's game with `-ExecCmds="rixe.net.LogStats 5,rixe.match.TimeLimit 60"`, host, join PC B, wait for the match to end | The match restarts and PC B stays connected |
| A9 | While playing A2, listen on both PCs: shots, hits, eliminations, footsteps, doors, menu clicks | Each is heard, from the right direction; note anything missing, too loud or unpleasant |

## 4. Test B: two different networks

1. Forward UDP 7777 on the router of PC A to the local address of PC A.
2. Connect PC B to the other network.
3. Find the public address of PC A's router (router admin page).
4. Repeat A1 to A7 with the public address. For A4, type the public address in the address field before creating the code.
5. Remove the port forwarding rule after the test.

If PC A's provider uses carrier-grade NAT (the router's WAN address differs from the public address), incoming connections will not arrive: record it, and use another host network or a virtual network (ZeroTier, Radmin VPN) as a separate, labelled case.

## 5. Test C: profile, favourites and restore on the second PC

Type the `/profil` commands in the chat box of a match played alone. Use a throwaway password and a backup folder you choose (a USB key works).

| # | Step | Expected result |
|---|---|---|
| C1 | PC A: Amis screen, set a pseudonym and add PC B's friend code; Partie privée screen, add a favourite server; choose a graphics preset other than the current one | All are still there after restarting the game |
| C2 | PC A: `/profil dossier <folder>` then `/profil sauvegarder <password>` | A backup file appears in the folder |
| C3 | PC B: copy the file, then `/profil restaurer <password> <file>` and restart the game | Pseudonym, friend, favourite server, graphics preset and career statistics match PC A |
| C4 | PC B: repeat C3 with a wrong password, then with a copy of the file cut short | Refused with a message; nothing on PC B changes |
| C5 | PC B: join PC A from the restored favourite server | PC B is in the match |
| C6 | PC B: `/profil effacer confirmer`, restart | Pseudonym, friends, favourites and statistics are gone |

## 6. Record the result

Logs are in `Windows\fps\Saved\Logs\fps.log` on each PC. They contain IP addresses and the connection code secret: remove both before sharing any line, and never commit a raw log.

For each run, record in `SUIVI_PHASES_RIXE.md`:

- date, code commit, UE version, build configuration;
- hardware of both PCs and the network topology (same LAN, hotspot, port forwarding, VPN);
- result of each step: passed, failed or not run;
- from the `NetStats` lines: typical and worst `rtt_ms`, `jitter_ms`, `in_loss_pct`, `out_loss_pct`;
- defects and limits.

A passed test A does not prove Internet play. Neither test covers 12 players, IPv6, a dedicated server or the Shipping configuration.

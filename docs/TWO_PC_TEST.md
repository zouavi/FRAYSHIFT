# Two-PC network test procedure

Status: **partially tested.** The owner reported a direct-IP join and reconnection after match restart on two physical PCs using Arena in test.9 on the same LAN. This does not cover the full combat sequence, private codes, two networks or profile restore. [#364](https://github.com/zouavi/FRAYSHIFT/pull/364) covered simulated drop and recovery on one PC, not two physical PCs. This guide supersedes the older EOS steps for these checks.

**Reprendre sans refaire le LAN direct :** sur le même matériel et réseau, reprenez par **Dépôt avec code privé** (option **1** du kit PowerShell, ou étape **A4** ci-dessous). L’hôte lance Dépôt avant de créer le code. L’option **2** est l’essai sur deux réseaux (box + 4G/5G) ; l’option **3** est le contrôle séparé d’une vraie build Shipping sur Windows propre. Le ZIP public test.9 est une build Development.

## 1. What you need

- Two Windows PCs. PC A hosts, PC B joins.
- A second network for test B (for example a phone hotspot for PC B).
- The same packaged build on both PCs. A different game version is refused at connection.
- Permission from the owner of the router of PC A to make a temporary inbound rule, if required for test B.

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

On PC A, find the local IPv4 address of the active Ethernet or Wi-Fi adapter with `ipconfig`, then host from the game menu. Test.9 uses M, "Héberger une partie"; in a newer build that starts on the home screen, choose Jouer. Do not use localhost or the public address for the LAN test.

| # | Step | Expected result |
|---|---|---|
| A1 | PC B: menu, enter the address of PC A, "Rejoindre" | PC B is in the match; the PC A log shows `Join succeeded` |
| A2 | Play 5 minutes: move, shoot each other, die, respawn, open the scoreboard (Tab) | Same positions, damage, deaths and score on both screens |
| A3 | PC B: close the game, restart it, join again | Join works; note what happens to the score (a restarted game is a new player) |
| A4 | PC A: host Dépôt before opening “Partie privée”. Create a code using the host PC’s local IPv4 (not localhost or the public address). PC B pastes the code and selects “Rejoindre”. | Confirm both PCs are on Dépôt. In this private match, play, verify combat, observe the restart and check reconnection; record each result separately. |
| A5 | PC B leaves. PC A revokes the code and stays hosting. PC B fully quits and relaunches with the same test profile, then tries the revoked code before its original expiry. | A fresh admission is refused with a French message; PC A records `RIXE_CODE_REVOKED`. A client with a retained slot is not a valid test of revocation. |
| A5b | PC B: enter the address of PC A without a code, "Rejoindre" | Refused: "Partie privée…"; the PC A log shows `RIXE_CODE_REQUIRED` |
| A6 | PC A: create a fresh valid code and admit PC B again. PC B: disable its network for 10 seconds, then enable it | Note: reconnection or message shown, and how long it takes |
| A7 | Establish a fresh connection, then PC A: quit the game while PC B is connected | PC B returns to the menu with a message, no crash |
| A8 | For a separate Development-only shortened restart check, restart PC A's game with the same `-UserDir` and `-ExecCmds="rixe.net.LogStats 5,rixe.match.TimeLimit 60"`, host, join PC B, wait for the match to end | The match restarts and PC B stays connected; record this separately from a full-length match |
| A9 | While playing A2, listen on both PCs: shots, hits, eliminations, footsteps, doors, menu clicks | Each is heard, from the right direction; note anything missing, too loud or unpleasant |

## 4. Test B: two different networks

1. Install the same build before moving PC B onto the other network, especially when using mobile data. PC A stays on the home network; PC B uses the phone hotspot (4G/5G) or another Internet connection, not the same Wi-Fi.
2. With the router owner's permission, forward UDP 7777 only to PC A's LAN IPv4 for the duration of the test if direct hosting needs it.
3. Find the public address of PC A's router (router admin page).
4. Start a fresh hosted session on PC A before the direct-IP steps A1–A3; a session previously made private stays private after revocation. Repeat the needed cases in A1–A7 with the public address. For A4 and any fresh code, enter that address before generating the code; do not reuse the code from the LAN run. Log this as a separate run.
5. Remove any temporary forwarding rule after the test, even if it fails.

If the router's WAN address differs from its public address, there may be another router or carrier-grade NAT upstream. The local rule alone may not be enough. Record the limitation instead of bypassing controls; a separately authorized virtual network test is not a successful direct Internet test.

## 5. Test C: profile, favourites and restore on the second PC

Use only the disposable profiles confirmed in section 2. Type the `/profil` commands in the chat box of a match played alone. Use a test-only password of at least eight characters with no spaces. Create a test-only backup folder outside the game profile before using `/profil dossier`. Wait for the game to confirm each background backup/restore before restarting. Never include the password or backup in a shared report.

| # | Step | Expected result |
|---|---|---|
| C1 | PC A: Amis screen, set a pseudonym and add PC B's friend code; Partie privée screen, add a favourite server; choose a graphics preset other than the current one; change one key in the Touches tab | All are still there after restarting the game |
| C2 | PC A: `/profil dossier <folder>` then `/profil sauvegarder <password>` | A backup file appears in the folder |
| C3 | PC B: copy the file outside the game profile, then `/profil restaurer <password> <file>` and restart the game | Pseudonym, friend, favourite server, graphics preset, changed key and career statistics match PC A |
| C4 | PC B: repeat C3 with a wrong password, then with a copy of the file cut short | Refused with a message; nothing on PC B changes |
| C5 | PC B: join PC A from the restored favourite server | PC B is in the match if PC A is hosting without a private-code requirement; otherwise a favourite address alone is not sufficient |
| C6 | PC B: preserve any needed test evidence outside its disposable profile, recheck the profile path, then `/profil effacer confirmer` and restart with the same `-UserDir` | Pseudonym, friends, favourites and statistics are gone; local settings and logs can also be wiped, but the external backup remains |

## 6. Record the result

Read logs from the chosen disposable profile on each PC. Remove private and public network addresses, join codes, secrets, passwords and local file paths before sharing excerpts. Never commit a raw log, player save or backup.

For each run, record in `SUIVI_PHASES_RIXE.md`:

- date, code commit, UE version, build configuration;
- hardware of both PCs and the network topology (same LAN, hotspot, port forwarding, VPN);
- result of each step: passed, failed or not run;
- from the `NetStats` lines: typical and worst `rtt_ms`, `jitter_ms`, `in_loss_pct`, `out_loss_pct` (write “not captured” if absent, never zero);
- defects and limits.

### Short result form

Duplicate this block for each topology. Use `not run` for steps you did not try; do not copy the existing Arena result into a new Dépôt run. The old direct-IP test and option **1** (Dépôt, private code, same box) are different.

```text
Date / build and configuration / map:
Host and client hardware / topology:
Private-code join:
Match finished / automatic restart:
Client rejoined after leaving:
Admission without code / with revoked code:
Network interruption / host shutdown:
RTT / jitter / loss (write “not captured” if absent):
Failure and last successful step, if any:
```

Record which map was used. Keep the existing Arena direct-IP result attached to test.9; verify only the missing cases first. Repeat instead if the candidate build, configuration or network changes. Do not treat loopback or Windows Sandbox evidence as a pass on two physical PCs. A passed test A does not prove Internet play. Neither test covers 12 players, IPv6, a dedicated server or the Shipping configuration.

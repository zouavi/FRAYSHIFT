# Two-PC network test procedure

Status: **full procedure not yet verified.** The owner reported a successful test.9 direct-IP join and reconnection after match restart on two PCs on the same LAN. The full playthrough, private-code and cross-network results remain open; see the [acceptance checklist](PC_ACCEPTANCE_CHECKLIST.md). This procedure covers the open network criteria of phase 2 (direct connection) and phase 3 (temporary connection code), and the second-PC restore of phase 5, in the service-free architecture. It replaces the EOS-based steps of `SUIVI_PHASES_RIXE.md` sections 58 and 75 for these two criteria. A completed run is evidence; this page is not.

## Démarrage rapide : reprendre les tests sur deux PC

**Déjà fait :** sur Arène avec test.9, les deux PC ont réussi la connexion directe par adresse locale et la reconnexion après redémarrage du match. Ne recommencez pas cet essai si vous reprenez sur les mêmes PC, le même réseau et la même build.

| Menu PowerShell, si vous utilisez le kit | PC du haut (hôte, H) | PC du bas (client, C) |
|---|---|---|
| **1. Dépôt, même box** | Restez sur la box ; choisissez l’**IPv4 locale de ce PC**, sur la carte Ethernet ou Wi-Fi qui le relie à la box. Souvent `192.168.x.x`. N’utilisez ni `localhost` ni l’adresse publique. | Restez sur la même box et collez le **code privé** généré par l’hôte. |
| **2. Dépôt, box et 4G/5G** | Restez sur la box et utilisez l’**adresse publique** pour générer un nouveau code. Voir les prérequis du [test B](#4-test-b-two-different-networks). | Après avoir récupéré la même build, passez sur le partage 4G/5G et utilisez le nouveau code. |
| **3. Windows Shipping** | Utilisez une vraie build Shipping sur un Windows propre, pas le ZIP public test.9. Voir la [checklist Windows](PC_ACCEPTANCE_CHECKLIST.md). | Ce contrôle de lancement est distinct du test réseau à deux PC. |

**À faire maintenant : option 1, pas l’ancien test LAN direct.** Sans le kit, commencez à **A3** dans le [test A](#3-test-a-same-local-network). Lancez le PC du haut en premier, attendez que Dépôt soit chargé et que l’hôte affiche le code, puis rejoignez depuis le PC du bas. Une fois les deux PC dans la partie, vérifiez le combat, la fin du match, son redémarrage et la reconnexion. Un bilan de connexion seul ne valide pas les étapes non jouées. Notez le résultat avec le [formulaire court](#short-result-form), sans y mettre le code ni les adresses.

## 1. What you need

- Two Windows PCs. PC A hosts, PC B joins.
- A second network for test B (for example a phone hotspot for PC B).
- The same packaged build on both PCs. A different game version is refused at connection.
- Permission from the router owner to make a temporary inbound rule, if required for test B.

## 2. Prepare the build

For the reported baseline, both PCs can use the same [public test.9 Windows ZIP](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.9). The release page and the direct ZIP link in the [README](../README.md#télécharger-et-essayer-le-jeu) are two ways to get the same build. Check the SHA-256 against the official value before extracting on each PC. Test.9 is **Development**, not **Shipping**.

To test a source change, use the same authorized private package on both PCs and record its source commit, configuration and trusted SHA-256. If none exists, build privately with the matching Unreal version. Example from the repository root in PowerShell (replace the two paths):

```powershell
$Ue = 'C:\Program Files\Epic Games\UE_5.8'
$Stage = 'D:\FRAYSHIFT-QA\Build'
$Project = (Resolve-Path .\fps.uproject).Path
& "$Ue\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=$Stage"
if ($LASTEXITCODE -ne 0) { throw 'BuildCookRun failed' }
```

Copy only the test build, not `Windows\fps\Saved` or any backup from the developer's checkout. Keep the candidate private; these tests do not approve redistribution.

On each PC, create a **new disposable user directory** outside the packaged build. Use a distinct path per run and keep it through restarts. For example, on PC A from the package root:

```powershell
$QaProfile = 'C:\FRAYSHIFT_QA\2026-12-14-host'
.\fps.exe "-UserDir=$QaProfile" -log -ExecCmds="rixe.net.LogStats 5"
```

On PC B, run the same command with a separate directory (for example `C:\FRAYSHIFT_QA\2026-12-14-client`). Before testing restore or reset, check that the new game log and saves actually appear under the chosen directory. Stop if the game uses a normal profile or if the directory cannot be verified. Preserve the same `-UserDir` for every subsequent invocation on that PC.

Allow the Windows firewall prompt for private networks on PC A. If no prompt appears and PC B cannot connect, check the inbound UDP 7777 rule.

## 3. Test A: same local network

Keep both PCs on the same home network. On PC A, find the IPv4 address of the active Ethernet or Wi-Fi adapter with `ipconfig`. Use the host’s LAN IPv4, not localhost or the public address. In test.9 the address field mentions a public IP; for this same-box run, enter the LAN IPv4 there so that it does not pick the wrong adapter. In test.9, PC A presses **M**, selects the map in the row above the host button, then chooses "Héberger une partie". Wait until the hosted map has loaded before opening "Partie privée": creating a code from a solo game does not start a server. For a newer build, use its hosting menu and record the build tested.

**Resume without repeating:** direct IP join and reconnection after match restart already passed on Arena with test.9, as reported by the owner. For the next private-code test, choose **Dépôt and start at A3**. On a different build or network, repeat the direct-IP baseline as needed.

| # | Step | Expected result |
|---|---|---|
| A1 | Host without creating a code. PC B enters the host’s LAN IPv4 and selects "Rejoindre". | PC B enters the match; PC A records `Join succeeded`. |
| A2 | Complete a match, observe restart, then disconnect and rejoin by local IP. | Record automatic restart and rejoining separately. |
| A3 | In "Partie privée", PC A enters its LAN IPv4 and selects "Créer et copier le code". PC B pastes the code in "Partie privée" and selects "Rejoindre". | PC B enters Dépôt; note successful entry on both PCs. Keep the code private. |
| A4 | Play and compare movement, hits, respawn and score on both PCs. Finish the match and observe the restart. | Both show consistent results; note whether PC B stays connected. |
| A5 | PC B leaves and rejoins with a valid code. | Joining works again. If the code expires or runs out of uses, generate a fresh one and record that fact. |
| A6 | PC B leaves and tries the host address without a code, while the match is private. | Refused; PC A records `RIXE_CODE_REQUIRED`. |
| A7 | After PC B leaves the match, PC A revokes the code. PC B fully quits and relaunches the game with the same test profile, then pastes the revoked code before its original expiry. Keep PC A hosting. | The fresh client is refused; PC A records `RIXE_CODE_REVOKED`. Revocation prevents new joins. A client that has kept its previously admitted slot in memory may still reconnect; that is not this test. |
| A8 | Generate a fresh code and rejoin. Briefly disconnect PC B’s network, then reconnect it. | Record whether and how play recovers, the time taken and any message. |
| A9 | On a fresh connection, PC A closes the game while PC B is connected. | PC B returns to the menu or shows a clean disconnect message without crashing. |

Optional for a **separate Development-only** restart check: add `-ini:Engine:[ConsoleVariables]:rixe.match.TimeLimit=60` to the host launch. Label the shortened run; it is not evidence for a full-length match. Record sound and input feel during A4, separately from network results.

## 4. Test B: two different networks

1. Install the same build before moving PC B onto mobile data. PC A stays on the home box; PC B uses the phone hotspot (4G/5G) or another Internet connection, not the same Wi-Fi.
2. With the router owner’s permission, forward UDP 7777 only to PC A’s LAN IPv4 for the duration of the test if direct hosting needs it.
3. Start a fresh hosted session on PC A before the direct-IP steps A1–A2; a session previously made private stays private after revocation. Repeat the needed cases in A1–A9. For direct-IP joins on PC B, use the host’s **public** address. For A3 and any fresh code, enter that address on PC A before generating it; do not reuse the code from the LAN run. Log this as a separate run.
4. Remove any temporary forwarding rule after testing, even if the test fails.

If the router’s WAN address differs from its public address, there may be another router or carrier-grade NAT upstream. The local rule alone may not be enough. Record the limitation instead of bypassing controls; a separately authorized virtual LAN test is not a successful direct Internet test.

## 5. Test C: profile, favourites and restore on the second PC

Use only the disposable profiles confirmed in section 2. Type the `/profil` commands in the chat box of a match played alone. Use a test-only password of at least eight characters with no spaces. Create a test-only backup folder outside the game profile before using `/profil dossier`. Wait for the game to confirm each background backup/restore before restarting. Never include the password or backup in a shared report.

| # | Step | Expected result |
|---|---|---|
| C1 | PC A: Amis screen, set a pseudonym and add PC B's friend code; Partie privée screen, add a favourite server; choose a graphics preset other than the current one | All are still there after restarting the game |
| C2 | PC A: `/profil dossier <folder>` then `/profil sauvegarder <password>` | A backup file appears in the folder |
| C3 | PC B: copy the file outside the game profile, then `/profil restaurer <password> <full path on PC B>` and restart the game | Pseudonym, friend, favourite server, graphics preset and career statistics match PC A |
| C4 | PC B: repeat C3 with a wrong password, then with a copy of the file cut short | Refused with a message; nothing on PC B changes |
| C5 | PC B: join PC A from the restored favourite server | PC B is in the match if PC A is hosting without a private-code requirement; otherwise a favourite address alone is not sufficient |
| C6 | PC B: preserve any needed test evidence outside its disposable profile, recheck the profile path, then run `/profil effacer confirmer` and restart with the same `-UserDir` | Pseudonym, friends, favourites and statistics are gone; local settings and logs can also be wiped, but the external backup remains |

## 6. Record the result

Read logs from the chosen disposable profile on each PC. Remove private and public network addresses, join codes, secrets, passwords and local file paths before sharing excerpts. Never commit a raw log, player save or backup.

For each run, record in `SUIVI_PHASES_RIXE.md`:

- date, code commit, UE version, build configuration;
- hardware of both PCs and the network topology (same LAN, hotspot, port forwarding, VPN);
- result of each step: passed, failed or not run;
- from the `NetStats` lines: typical and worst `rtt_ms`, `jitter_ms`, `in_loss_pct`, `out_loss_pct` (write “not captured” if absent, never zero);
- defects and limits.

### Short result form

Duplicate this block for each topology. Use `not run` for steps you didn't try; do not copy the existing Arena result into a new Dépôt run. The old direct-IP test and option **1** (Dépôt, private code, same box) are different.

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

Record which map was used. Keep the existing Arena direct-IP result attached to test.9; verify only the missing cases first. Repeat instead if the candidate build or configuration changes. Do not treat loopback or Windows Sandbox evidence as a pass on two physical PCs. A passed test A does not prove Internet play. Neither test covers 12 players, IPv6, a dedicated server or the Shipping configuration.

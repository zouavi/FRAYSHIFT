# FRAYSHIFT community dedicated server — operator guide

Status: **draft, not validated.** No dedicated-server executable has been built or packaged yet (see "Current state" below). This guide states what is true in the repository today and what still has to be verified.

## 1. What it is

A dedicated server runs a FRAYSHIFT team-deathmatch match without a local player, window or GPU rendering. Players connect to it directly; it holds the match rules (network authority), not the players.

- The publisher hosts, rents, monitors and administers **no** server. There is no central matchmaking, server list, account service, report feed or global ban list (`DECISIONS_ZERO_DATA_2026-12-06.md` sections 2.8 and 2.10; spec section 4).
- A server is run by a player or a community on its own machine or rented host, at its own cost and under its own responsibility, with no promise of availability.
- The operator can see the network addresses of the players who connect, and so can its network provider. Players do not see each other's address: each client talks only to the server (star topology, decision section 3).
- The operator manages its own server: who may join, kicks and server-specific bans. Mute and block remain local to each player.

## 2. Current state (11 December 2026)

| Item | State |
| --- | --- |
| `Source/fpsServer.Target.cs` (`TargetType.Server`) | In the repository. |
| Building it with the installed UE 5.8.4 (Epic Games Launcher) | **Impossible.** `Build.bat fpsServer Win64 Development` stops with `Server targets are not currently supported from this engine distribution.` (`Engine/Build/InstalledBuild.txt` present). |
| Packaged dedicated server (`-server -noclient`) | **Not produced, not tested.** |
| Server mode of the editor binary (`UnrealEditor.exe fps.uproject <map> -server`, uncooked content) | **Works on one PC** (SUIVI_PHASES_RIXE.md section 96): world in `Dedicated Server` net mode, listening on UDP 17790, a `-game` client on `127.0.0.1:17790` was welcomed and joined; match rules and bots ran. Development and testing only: it needs the full project and editor, it is not a distributable server. |
| Two machines, LAN, Internet, port forwarding | **Not tested.** |

## 3. How to build the server

Requirements (Epic's UE 5.8 dedicated-server guide): a C++ project (FRAYSHIFT has the `fps` module) and an **Unreal Engine 5.8 source build**. A launcher-installed engine cannot build server targets.

1. Get the Unreal Engine source from Epic's GitHub repository. This needs an Epic Games account linked to a GitHub account and acceptance of the Unreal Engine EULA by the person who builds. The publisher does not provide engine binaries.
2. Build the engine (`Setup.bat`, `GenerateProjectFiles.bat`, then the `UnrealEditor` target), and switch `fps.uproject` to that engine.
3. Fab Standard assets used by the game live in the Git-ignored `Content/FabPrivate/` (see `CONTRIBUTING.md` / `DEVELOPMENT.md`); a source clone must download them before cooking, as for the game.
4. Build and package the server (Windows example):

```powershell
Engine\Build\BatchFiles\RunUAT.bat BuildCookRun -project="<path>\fps.uproject" -platform=Win64 -server -noclient -serverconfig=Development -build -cook -stage -pak -archive -archivedirectory="<output folder>"
```

The result is a `WindowsServer` folder containing `fpsServer.exe`. Server and clients must come from the **same game version**; a different build is refused at connection.

## 4. Running the server

```powershell
fpsServer.exe /Game/Variant_Shooter/Lvl_ArenaShooter -log -port=7777
```

- Map: without a map argument the server loads `ServerDefaultMap` (`Lvl_ArenaShooter`, `Config/DefaultEngine.ini`) with `BP_ShooterGameMode` (`GlobalDefaultServerGameMode`).
- `?listen` is not needed: a dedicated server always listens.
- Port: UDP **7777** by default; `-port=<n>` changes it.
- Players: `MaxPlayers=12` (`Config/DefaultGame.ini`, 6 v 6).
- `-log` opens a log window; without it the server runs with no window.

## 5. Firewall and router

- Allow inbound **UDP** on the server port (7777 by default) in the Windows firewall for `fpsServer.exe`.
- Behind a home router, forward UDP 7777 (or the chosen port) to the server machine's local address. Carrier-grade NAT (CGNAT) prevents incoming connections; use a host with a public address or a virtual network (ZeroTier, Radmin VPN) shared with the players.
- Open only the game port. Never expose other ports (for example editor or tooling ports) on the server machine.

## 6. How players connect

- In the game menu (menu M, Multiplayer), "Rejoindre" with `<server address>:<port>` (for example `203.0.113.10:7777`; port 7777 can be omitted), or the console command `open <address>:<port>`.
- The temporary connection codes (`/code`, `RIXE-…`) are created by a **host player** in a running game and checked by that host. A dedicated server has no local player, so it does not create codes: give players the address and port directly. Using codes with a dedicated server is not implemented and not verified.

## 7. Logs

The server writes `fps.log` (older logs `fps-backup-<date>.log`) in `Saved/Logs/` next to the server's `fps` folder in the packaged output (`WindowsServer/fps/Saved/Logs/`). Logs contain connecting players' addresses: keep them only as long as needed and do not publish them.

## 8. Updates

Rebuild and redeploy the server from the same repository commit as the client build players use. Stop the server, replace the whole packaged folder (keep `Saved/` if you want old logs), start it again. Clients on another version cannot join.

## 9. Testing without a source build (developers only)

The editor binary can run the game in dedicated-server mode with uncooked content. It needs the project, its compiled editor module (`Build.bat fpsEditor Win64 Development`) and the Fab assets, so it is a test tool, not something to give to a community:

```powershell
UnrealEditor.exe "<path>\fps.uproject" /Game/Variant_Shooter/Lvl_ArenaShooter -server -log -port=17790
UnrealEditor.exe "<path>\fps.uproject" 127.0.0.1:17790 -game
```

From Git Bash, set `MSYS_NO_PATHCONV=1` first, otherwise `/Game/...` is rewritten into a Windows path and the map fails to load.

## 10. Removing a player

The person who runs the server can remove a player or refuse them until the process stops.

| Listen host (chat box) | Server console (dedicated or host) | Effect |
|---|---|---|
| `/joueurs` | `rixe.players` | Lists the connected remote players. |
| `/kick NAME` | `rixe.kick NAME` | Removes the player. They can join again. |
| `/ban NAME` | `rixe.ban NAME` | Removes the player and refuses their network address. |
| `/unban` | `rixe.unban` | Forgets every ban. |

- Bans are kept in memory only: nothing is written to disk and no list is shared. Restarting the server clears them.
- A ban is by network address. It also refuses other people behind the same address, and a player who changes address (new IP, VPN) gets back in. There are no accounts to ban.
- A banned player is removed on the frame after login, so they briefly appear as connecting.
- Players who are not the host get a refusal message and nothing is sent to the server.

## 11. Limits and not verified

- No packaged dedicated server has been built: the steps in sections 3, 4 and 7 follow Epic's documented procedure and the project configuration, but have **not** been run on this project.
- Not tested: two machines, LAN, Internet, router port forwarding, Windows firewall rules, CGNAT, Linux server, long-running servers, a full 12-player match, match restart (`servertravel`) on a dedicated server, bots on a dedicated server.
- There is no server password, no permanent ban list, no admin roles and no remote administration: commands are typed on the machine that runs the server. Keep a community server's address private. The engine does not check a `?Password=` option by itself, so none is offered. The commands of section 10 have not been tried on a packaged dedicated server. Security audit of 11 Dec 2026: the `ModelContextProtocol` and `MCPClientToolset` plugins are `Editor`-only in `fps.uproject`, so the server target does not load them.
- Voice chat uses the `Null` online platform, which is local-network only (`UNREAL.md`).

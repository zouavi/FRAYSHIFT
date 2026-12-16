# RIXE under Unreal Engine 5.8 — change log

Base project: "First Person" template, "Arena Shooter" variant (Blueprint).

> **Scope of this document:** a log of the implementation observed in the prototype, not a functional specification. The behaviours described here do not automatically become final rules. If they differ, follow the authoritative section files indexed in `spec/INDEX.md` and record the difference as a task to fix. `CAHIER_DES_CHARGES_RIXE.md` is their generated aggregate mirror. The tests mentioned are historical in-editor tests; they do not prove validation on a packaged build or over the Internet.

> **Convention on the old steps:** the titles "Step 1: rendering, performance, interface" and "Step 2: weapons, shooting range, arsenal" are historical names of work batches of 18 November 2026. They do not match phases 1 and 2 of the current consolidated timeline and are not proof that a phase was passed. See `SUIVI_PHASES_RIXE.md` for the criteria and evidence.

> **Language:** this file is English only (`CLAUDE.md`, section 7). Game UI strings that are French on screen are quoted as they appear.


## Owner clarification — keep Unreal Engine, remove Epic online dependencies (6 December 2026)

Unreal Engine **5.8 remains the selected game engine**. The owner's reason for retaining it is its high-end visual rendering capability. Do not propose replacing Unreal Engine or migrating FRAYSHIFT to another engine as a way to remove EOS.

Unreal Engine is not a graphics-only library: FRAYSHIFT continues to use the engine/runtime systems it needs, such as rendering, materials, lighting, geometry, animation, physics, gameplay framework, asset loading and packaging. This does not imply use of Epic-operated online services.

**Target boundary:** keep Unreal Engine 5.8 and required engine/editor functionality; remove EOS, Epic Account Services and EOS-backed identity, friends, presence, matchmaking, lobbies, P2P relay and voice from the future distributed game. The Unreal Engine EULA, asset provenance and third-party plugin licences remain applicable.

**Current code status (13 December 2026, SUIVI 150):** the EOS subsystems, plugins and module dependencies are removed from the source tree; `DefaultPlatformService` stays `Null`. The last commit with the old code is tagged `eos-last`.

## Configuration gaps found — to audit, not validated

- Hardware ray tracing is off by default: since 12 Dec 2026 the project compiles it in (`r.RayTracing=True`, `r.RayTracing.EnableOnDemand=True`) but starts with `r.RayTracing.Enable=0`; only the Ultra preset (or the custom option) switches it on at runtime, on DXR GPUs. Running it on a DXR GPU is **not verified** yet (no such GPU on the test PC); see "Graphics presets".
- The configuration declares D3D12/SM6 and D3D11/SM5 for Windows, plus Linux/Vulkan SM6 and Mac/Metal SM6 targets. Their presence in the file proves neither that they compile nor that they work; Windows remains the initial target.
- **Clean-up done on 19 November 2026:** exact duplicates of `DefaultGraphicsRHI=DefaultGraphicsRHI_DX12` and of `r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange` were removed from `Config/DefaultEngine.ini` on both branches. No different graphics value was arbitrated; check the effective behaviour in Unreal before any other change.
- `fps.uproject` declares `GameplayStateTree` and `ModelingToolsEditorMode` alongside the local development tools `ModelContextProtocol`, `MCPClientToolset` and `AllToolsets`. The three MCP tools are enabled and restricted to the Editor target (`"TargetAllowList": ["Editor"]`); they are **not** marked `"Optional"` (see the update of 1 Dec 2026 below). They are Engine/Plugins/Experimental plugins shipped with every UE 5.8 install, and the game target must never load their modules. Keep each upstream plugin's licence/version recorded before redistributing anything.
  - **Update 24 Nov 2026 (commit `006a31c`):** before the Editor-only restriction, the MCP runtime module could be enabled in the game target and exposed an HTTP server. After that restriction, `fps.target` and the staging manifests of the packaged Development builds contained no MCP module. The Editor workflow remains available when the tools are installed. Shipping packaging is still not tested.
  - **Update 28 Nov 2026 (repository audit):** the three MCP plugin references were marked optional without disabling them for the owner's local Editor setup. CI checked that they remained present, optional and Editor-only, and checked the configured server map/game mode against the actual tracked assets. The "optional" part was superseded on 1 Dec 2026 (next update).
  - **Update 1 Dec 2026 (SUIVI section 29):** the `"Optional": true` flag stopped the three plugins from loading at all (editor and cook) and broke the packaged cook, so it was removed. `GameFeatures` is enabled Editor-only for the `GameFeatureData` asset-manager rule. `Tools/validate_project.py` now fails if one of the three plugins is marked `Optional` or is not Editor-only.
  - **Update 24 Nov 2026 (commits `006a31c`, `04355ca`):** `Config/DefaultGame.ini` declares an Asset Manager rule for `GameFeatureData` with `bIsEditorOnly=True`; without it the cook failed (ExitCode 25), and a runtime rule caused a handled ensure at game startup.
- **Update 28 Nov 2026 (configuration patch, not a dedicated-server build):** split screen turned off (`bUseSplitscreen=False`), `ServerDefaultMap` and `GlobalDefaultServerGameMode` set to the arena and `BP_ShooterGameMode` for a future server target, mouse smoothing turned off (`bEnableMouseSmoothing=False`), `CopyrightNotice` filled in. These INI values do **not** create or validate a dedicated-server executable. At that date RIXE was a Blueprint-only project with no `<PROJECT_NAME>Server.Target.cs` (since 1 Dec 2026 it has a C++ module, `Source/fps`, with the `fps` and `fpsEditor` targets, but still no server target); Epic's UE 5.8 dedicated-server guide requires a C++ project and a source build of Unreal Engine. No dedicated-server target has been built or tested ([Epic UE 5.8 requirements](https://dev.epicgames.com/documentation/unreal-engine/setting-up-dedicated-servers-in-unreal-engine)). **Update 11 Dec 2026 (SUIVI 96):** `Source/fpsServer.Target.cs` exists, but the installed UE 5.8.4 refuses it (`Server targets are not currently supported from this engine distribution`); the editor binary in `-server` mode ran a dedicated-server world that a loopback client joined. Operator guide: `docs/DEDICATED_SERVER.md`.

## Done in the editor

- **Project:** public name "FRAYSHIFT" (`ProjectName` / `ProjectDisplayedTitle` in `Config/DefaultGame.ini`; "RIXE" is the former code name, which remains in asset paths), start map and game map = `Variant_Shooter/Lvl_ArenaShooter`, default game mode = `BP_ShooterGameMode`. The shared project default keeps the editor MCP server auto-start **off** (`Config/DefaultEditorPerProjectUserSettings.ini`). A developer may start it on demand with `ModelContextProtocol.StartServer` or explicitly opt in through **Edit > Editor Preferences > Agentic Workflows > Model Context Protocol**. The personal preference is stored under ignored `Saved/Config/<Platform>Editor/EditorPerProjectUserSettings.ini`, not shared with other contributors. Keep the listener on loopback: Epic documents the editor MCP service as unauthenticated and not intended for remote use ([Unreal MCP security and setup](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor)).
- **"Twilight" art direction** (`Content/Rixe/Materials`):
  - `MI_Rixe_Wall`, `MI_Rixe_Floor`: dark concrete with a fine grid for walls and floors;
  - `MI_Rixe_Red`, `MI_Rixe_Blue`: team colours, applied automatically according to the side of the arena;
  - `MI_Rixe_Gold`: metal elements of the central area.
- **Lighting:** low sun (3900 K), red and blue team lights near the spawn points, warm light in the centre.
- **Post-processing:** bloom, colour grading (cool shadows, warm highlights), vignette, light grain, light chromatic aberration, reduced motion blur.
- **Match rules** (`Content/Rixe/Blueprints/BP_RixeMatchRules`, placed in the arena): the first team to reach `ScoreLimit` (**100** by default since 3 Dec 2026, editable on the actor) wins, the victory is shown, then the match restarts after 6 seconds.
  - **Match clock (3 Dec 2026, `DECISIONS_ONLINE_MODES_2026-12-03.md` section 3, SUIVI section 75):** `BP_RixeGameState` now derives from the C++ `ARixeGameState` (`Source/fps/Public/RixeMatchClock.h`). On the server it finds the map's rules actor (int `ScoreLimit` + function `RestartMatch`), publishes the replicated `MatchScoreLimit` and `MatchEndTime` (`MatchTimeLimit` 600 s on the class defaults) and logs `Match rules: first team to 100, time limit 600 s.`. A one-shot timer at the end time sets `WinningTeam` (1 red, 2 blue, **3 draw** on equal scores; 0 = match running), sets the rules' `bMatchOver`, logs `Match time up: red R, blue B, <result>.` and calls the rules' `RestartMatch` 6 s later. Every gate that tests `WinningTeam != 0` (scoring, respawn, actions, bot director) treats the draw as a finished match. `WBP_RixeHUD` shows the end banner through `URixeMatchLibrary::EndBannerText` (`VICTOIRE DE L'ÉQUIPE ROUGE/BLEUE`, `ÉGALITÉ`). The C++ overlay `URixeMatchClockWidget` (local player subsystem, like the crosshair) paints the time left and `OBJECTIF 100` at the top centre, hidden once the match is over.
  - **Test overrides (non-Shipping only):** `rixe.match.ScoreLimit` and `rixe.match.TimeLimit` (seconds) apply to the next match a host starts; tools pass them as `-ini:Engine:[ConsoleVariables]:rixe.match.ScoreLimit=20`. The restart-based tools (`packaged_listen_restart_test.py`, `packaged_late_join_test.py`, `net_conditions_test.py`, `net_eos_p2p_test.py`) use 20 so a match restart still comes about every minute; `Tools/match_rules_test.py` checks the standard rules and the end on time.
  - **Update 24 Nov 2026 (commit `aeaf808`):** the placed instance in `Lvl_ArenaShooter` had overridden `ScoreLimit` to 75. Owner decision (24 Nov 2026): keep the base value. The override was reset, so the arena uses the class default (20 then, 100 since 3 Dec 2026). The actor is also no longer spatially loaded (`bIsSpatiallyLoaded=false`, commit `34eeea3`), so match rules are always present in World Partition.
- **Saved settings** (`Content/Rixe/Blueprints`):
  - `BP_RixeGameInstance` (the project's game instance) keeps the sensitivity, the field of view, the master volume and the inversion of the vertical axis; it loads them at startup and saves them in the save slot `RixeReglages`;
  - `BP_RixeSaveSettings` is the matching save object;
  - the `Aim` function of `BP_FirstPersonCharacter` applies the sensitivity, the inversion and the field of view.
- **Pause / Settings menu** (`Content/Rixe/UI/WBP_RixeMenu`), opened and closed with **Esc** or **M** (in the editor, Esc stops the game: use M). The match keeps running behind the menu, as in an online FPS; the player can no longer move, aim or shoot while the menu is open.
  - Graphics: quality (Low, Medium, High, Epic), display (full screen, borderless window, windowed), vertical sync, frame-rate limit (60, 120, 144, unlimited), field of view (see the FOV note below).
  - **Gap to fix:** specification section 30.1 requires six presets (Ultra performance, Performance, Équilibré, Qualité élevée, Très haute qualité, Ultra) and a separate Personnalisé mode; the four levels of the prototype do not meet this target yet. The owner reconfirmed this on 28 Nov 2026 (`DECISIONS_SETTINGS_LICENSE_2026-11-28.md`).
  - **FOV note:** this log used to give two different ranges (70 to 120 and 80 to 120). The slider of the latest work (Step 1 below) is 80 to 120. Owner configuration decision of 28 Nov 2026: default **70**, current minimum **70** (working assumption, subject to owner review after comfort tests), maximum **120**. The Editor still has to apply and test it.
  - Controls: aim sensitivity (0.1 to 3), vertical-axis inversion.
  - Audio: master volume.
  - Show or hide the frame counter, quit the game.
  - The graphics settings are saved by Unreal (`GameUserSettings`), the others by `BP_RixeGameInstance`.
  - Opening logic: functions `OpenRixeMenu` / `CloseRixeMenu` of `BP_ShooterPlayerController`.
- **Bot attack fix (SUIVI 99):** in `StateTreeTask_SenseEnemies` the `Controller` context variable stays `None` for the whole run (the `Character` one is set), so the bots never subscribed to perception and never attacked. The task now takes the controller from its own Outer (`Get Outer Object`, cast to `BP_ShooterAIController`) on EnterState and on Tick (the task ticks, `ST_Shooter` recompiled), and the old `IsValid(Controller)` guard is gone. Do not read the `Controller` variable in this task.

## Online multiplayer

Current network model: **listen server** (one player hosts, the others join). The prototype already delegates some documented elements to the server, notably projectile damage, deaths and the provisional match score. This does not prove full server authority: rate of fire, ammunition, movement, abilities, spawns, RPCs and results still have to be audited against the specification. Clients request actions; the server must validate every sensitive action before applying it.

- **Host / Join** (menu M, Multiplayer section):
  - "Pseudo" field saved with the other settings;
  - "Carte" (map) chooses Arena (`Lvl_ArenaShooter`) or Depot (`Lvl_RixeDepot`) for the hosted match; the row is added from C++ (`URixeMenuButtonsSubsystem`) and the choice lasts until the game is closed;
  - "Héberger" (Host) starts the chosen map in `listen` mode;
  - "Rejoindre" (Join) opens the entered IP address (`open <ip>`), UDP port 7777. To play outside the local network: open port 7777 on the host's router, or use a virtual network (ZeroTier, Radmin VPN) and enter the address that software gives;
  - "Amis" opens the friends screen (same as `/profil menu`), "Partie privée" the connection code screen (same as `/code menu`). This row is added from C++ when the menu is shown (`URixeMenuButtonsSubsystem`), not in the widget asset.
- **Player actions:** `ServerRixeAction(Action, Text)` in `BP_ShooterPlayerController` (reliable "run on server" RPC): 0 = stop firing, 1 = fire, 2 = swap weapon, 3 = chat message, 4 / 5 = sprint on / off, 6 = reload, 7 / 8 = aim (ADS) on / off, 9 = loadout. Server guard `RixeCanAct` (SUIVI section 10): every action except 3 and 9 is refused when the controlled pawn is missing or dead, or when `WinningTeam` is not 0 (match over). Before that guard, `RixeServerGate` runs `RixeValidateAction` (SUIVI section 17): action must be 0..9, text at most 256 characters, token bucket of 30 refilled at 30/s per controller; refused calls are counted in `RixeActDropped` and logged on the 1st and every 100th drop.
- **Replicated variables:**
  - `BP_ShooterCharacter`: `bFiringRep`, `SwapCountRep`, `bDeadRep`, `Current HP` (with notification), `Team Byte`; the copies of the other players fire, swap weapons and die through the `OnRep_` functions;
  - `BP_ShooterNPC`: `bShootingRep`, `AimTargetRep`, `bDeadRep`;
  - `BP_RixeGameState` (new): `RedScore`, `BlueScore`, `WinningTeam`, `ChatLog`.
- **Server authority:** bots are created only by the server (`BP_ShooterNPCSpawner`), projectile damage applies only on the server (`BP_ShooterProjectileBase`), death is decided by the server and then replicated.
- **Starting equipment:** every player spawns with a pistol and a rifle (`BeginPlay` of `BP_ShooterCharacter`), like a class loadout; weapons on the ground can still be picked up.

- **Replicated weapon actors (Update 25 Nov 2026; code commit `fed4266`, SUIVI section 24):** weapon classes replicate; the server alone spawns player and bot weapons. `Owned Weapons` and bot `Weapon` use RepNotify so clients attach the replicated actors to their holders, apply the current weapon index, and reproduce the attachments and skin. `CurrentBullets` is written only on authority; clients keep a local prediction counter only for the auto-reload guard, while `OnRep_CurrentBullets` drives the owner's HUD from the server value. The listen-server PIE census covered 23 weapons for 20 holders across three server travels, deaths and respawns; a packaged Development host/client loopback test also joined, fired and showed the same victory. **Limits:** the owner's HUD ammo is one round trip late; the pickup path `EventAddWeaponClass` is not authority-gated; there was no late-join test, no separate-machine or Internet test, and no dedicated-server test. These results do not validate Phase 2.
- **Nicknames:** at launch the saved nickname is applied (`setname`). Without a nickname, the game assigns "JoueurNN" and keeps it for the whole session.
- **Animations:** the weapon Anim Blueprints (`ABP_FP_*`, `ABP_TP_*`) use `GetBaseAimRotation` instead of the controller, which does not exist for the other players; no more "Accessed None" errors, and the weapon tilt follows the aim of the other players.

## Player-versus-player teams

- **Current team assignment:** `RixeAssignTeam` in `BP_ShooterGameMode` is called from `OnPostLogin`, with a fallback from `ChoosePlayerStart`. It counts the other assigned human player controllers and assigns the new player to the smaller team; ties go to Red (team 0). `bTeamAssigned` prevents the same controller from being assigned repeatedly (a controller replaced by a seamless match restart is cleared from C++, SUIVI section 76). The former arrival-order alternation has been removed (SUIVI section 20, code commit `9aeeb98`).
- **Current spawning:** `ChoosePlayerStart` selects a `PlayerStart` tagged `RED` or `BLUE` according to the assigned team, including after death. This remains a simple per-team spawn selection, not the adaptive selector required by specification section 3 (enemy/ally positions, line of sight, nearby combat/objectives, recent spawn history and spawn-kill risk). The adaptive system and its server-side validation still need implementation and testing.
- **Bots — known gap with the product target:** bots are spawned and refilled on the server by `BP_RixeBotDirector` (timer-driven `DirectorTick`, gated on `WinningTeam == 0` since PR #32). PIE tests with a listen server and a remote client (SUIVI sections 10, 15 and 16) show bots staying in the match while human clients are connected; the earlier description (bots only in solo, removed by `OnPostLogin` when a second player joins) no longer matches what was observed. The exact fill rule has not been re-documented here. This is current prototype behaviour, **not a final rule**. The specification, notably its section 28.1, plans explicit human/bot preferences, transparent filling according to the playlist and separate statistics. Replace this automatic removal with the rules of the mode concerned before considering matchmaking or team filling finished.
- **Dead bots' AI controllers (fixed 2 Dec 2026, SUIVI section 54):** `AController::K2_DestroyActor` is an engine no-op ("disallow destroying controller from Blueprints"), so the template's `DestroyActor` in `BP_ShooterAIController.OnDeath` never destroyed the controller and every dead bot left one until the next server travel. `OnDeath` now calls `SetLifeSpan(0.1)` after `UnPossess`. Never use `DestroyActor` on a controller from Blueprint; destroying a still-possessed pawn also destroys its controller (no player state). The CSV `ActorCount/*` stats only drop at garbage collection (`AActor::BeginDestroy`), so read them just after a GC: the character and generic-actor growth reported in section 53 was destroyed actors waiting for GC, not a leak.
- **No friendly fire:** `RixeFriendlyAuth` (`BP_ShooterProjectileBase`, server side) cancels damage between two members of the same team. The shooter's team is cached on the projectile from the authoritative `Team Byte`, and an unknown team counts as friendly. It replaced the old `RixeFriendly` in `bdce5e2` (SUIVI section 12).
- **Colours:** players and bots are tinted red or blue (`ApplyTeamColor`, "Paint Tint" parameter of the mannequin), updated for everyone through `OnRep_Team Byte`.
- **Interface:** "ÉQUIPE ROUGE" or "ÉQUIPE BLEUE" (RED TEAM / BLUE TEAM) under the score, in the team colour.
- **Ally and enemy colours (spec 88, C++ `URixeTeamColoursSubsystem`):** "Couleurs d'équipe" at the end of the graphics page: official red/blue (default), three colour-blindness palettes, or two custom hues with a preview. Applied on this PC only, after the actor tick: "Paint Tint" of characters, overhead health bars and scoreboard team headers; a custom pair that fails the contrast check (`RixeColours::Check`) keeps the official colours. The HUD team label (`TxtTeam`) and the two score headings (`LblRed`, `LblBlue`) of `WBP_RixeHUD` follow the choice too (16 Dec 2026, set from C++, asset unchanged). Saved in `RixeColours.sav`, included in the local profile backup, export and reset.

## XDefiant-style controls

- **ZQSD:** `IMC_Default` also accepts Z (forward) and Q (left) for AZERTY keyboards, in addition to WASD.
- **Sprint:** holding Left Shift raises the speed from 600 to 900 (`BP_ShooterCharacter`). The server applies the same speed through `ServerRixeAction` (actions 4 = sprint, 5 = walk), otherwise it would correct the position. Since `af14d22` (audit L13, SUIVI section 31) the sprint speed applies only while the velocity is within 45° of facing (`RixeSprintDirOk`, below 50 cm/s counts as forward); `RixeSprintTick` (server and owning client, every tick while sprint is held) ends the sprint on ADS, reload or fire; firing while sprinting opens a per-weapon sprint-out window (`RixeSprintOutTime`, pistol/revolver 0.15 s, SMG 0.22, shotgun 0.23, AR 0.25, DMR/LMG 0.40, sniper 0.60) during which `Fire Bullet` is refused (`RixeSprintGate`); a semi-auto press inside the window fires once when it closes (`RixeSprintOutShot`). The decision record targets a sprint/walk ratio of 1.5; the editor test below measured about 1.3 (see "Tested"). Re-measure before retuning.
- **Crouch:** C toggles, Left Ctrl held; `bCanCrouch` enabled on the `CharMoveComp` (300 crouched).
- **Aim:** right button held → field of view × 0.7 (variable `bRixeADS` read by the `Aim` function of `BP_FirstPersonCharacter`, called on press and on release).
- **Server ADS time (audit L2, since 1 Dec 2026, SUIVI section 36):**
  - `BP_ShooterPlayerController` keeps an ADS progress value from 0 to 1. `RixeSpeedFromAction` records the progress and the server time (`RixeAdsA0`, `RixeAdsT0`) whenever action 7 (aim) or 8 (release) changes the state, so ADS starts when the server receives the request.
  - `RixeAdsAlpha(AdsTime, Focus)` rises over `AdsTime + Focus` and falls over `0.85 × AdsTime`. `RixeResetMoveState` (possess and death) resets it to 0.
  - Weapon side: `RixeAdsAccAlpha` returns the server value on authority, and the local flag (0 or 1) on clients, which is cosmetic only. `RixeSpawnXf` lerps the spread from 1 to `RixeAdsSpreadMul` with that alpha. `RixeIsAds`, which drives the ×0.7 ADS recoil, is true only at full progress.
  - Per-class values in `RixeAdsTime` / `RixeAdsFocus`: pistol and revolver 0.18 s, SMG 0.19, shotgun 0.22, AR 0.27, DMR 0.35, LMG and sniper 0.45; the sniper has a 0.10 s focus. Template pistol 0.18, rifle and grenade launcher 0.27.
  - The client camera zoom (`RixeAdsTick`) now moves at a constant rate from the same values (`RixeAdsVisSpeed`) instead of an exponential interpolation at speed 14.
  - Movement speed follows ADS progress (SUIVI section 38). `BP_ShooterCharacter.RixeMoveAdsAlpha` keeps its own progress value, marked when `bRixeADS` changes, using the current weapon's `RixeAdsTime` (0.85× on the way out). `RixeApplySpeed` lerps from walk or sprint speed to 420 with it.
    - The server pawn (from the ADS action) and the owning client (from local input) run the same function, and `RixeSprintTick` re-applies the speed every tick for 0.6 s after each change.
  - Flinch (SUIVI section 39): `BP_ShooterCharacter.RixeFlinch`, called at the end of `OnRep_Current HP`, kicks the view of the locally controlled player when health drops while aiming: pitch input -0.3 x stack (0.75 degrees per stack with the default input scale), random yaw up to +/-0.15 x stack. The stack grows by 1 per hit within 1 s of the previous one, up to 4, and resets to 1 after 1 s without a hit. No effect at hip fire or on death.
- **Weapons:** 1 = rifle (primary), 2 = pistol (secondary), wheel = alternate; Shift no longer changes weapon. Server side (SUIVI section 18): action 2 advances the replicated absolute index `RixeWeaponIdxRep` (0.15 s server cooldown); other machines apply it in `OnRep_RixeWeaponIdxRep`, and the owning player snaps to it 0.5 s after its last local swap if the server refused the swap. On an AZERTY keyboard, Unreal reads the "1" key as "&" and "2" as "é": both are bound.
- **Reload:** R sends action 6. The server clears `bFiringRep` and calls `RixeServerReload`, which calls `RixeReload` on the server copy of the current weapon; the weapon's own `RixeReloadTime` applies (minimum 0.5 s), and the reload is refused when already reloading or when the magazine is full. Swapping weapons cancels the reload (`RixeCancelReload` on `DeactivateWeapon`). Fire is refused while reloading (`RixeSyncReloading`). The fixed 1.6 s delay was removed in `38f298e` (SUIVI section 15). The template's instant reload with an empty magazine is still in place.
- **Client ammunition:** the server fires in place of the client, so the client's bullet counter did not move. `Current Bullets` (`BP_ShooterWeaponBase`) is now replicated; `OnRep_Current Bullets` updates the interface of the player holding the weapon. Tested: 35 bullets on the server and on the client after five client shots.

## Interactive doors (SUIVI section 57)

- `ARixeDoor` (`Source/fps/.../RixeDoor.*`): replicated `DoorState` (open, swing side, server timestamp, RepNotify). Every machine animates the hinge locally from that state (`SwingDuration` 0.25 s, `OpenAngle` 100°), catching up the time elapsed since the server change; the rotation itself is not replicated. The server picks the swing side away from the user. The leaf ignores pawns (Overlap) only while swinging; at the end of every swing it blocks again, after the server reopens a door that closed on a pawn or moves a pawn out of a door that opened into it. Options: `bStartOpen`, `bLocked`, `bOpenForAI` (AI-controlled pawns open a closed door when they enter `AIOpenTrigger`, server only), `MinToggleInterval` 0.3 s. Helpers: `RixeIsOpen`, `RixeIsMoving`, `RixeGetOpenAlpha`, `RixeGetDoorState`, `RixeSetOpen` (authority only), event `OnRixeDoorStateChanged` for sound.
- `ARixeCharacter::RixeInteract()` (BlueprintCallable): local sphere sweep along the view (200 cm), then `ServerRixeInteract(Door)`. The server re-checks reach from its own eye point (200 + 50 cm to the leaf collision), line of sight (Visibility, other pawns skipped) and a per-player limit (0.2 s); the door applies its own lock and limit. `RixeFindInteractDoor()` (BlueprintPure) serves a HUD prompt.
- **Editor wiring (done):** `IA_Interact` (Boolean, `Content/Rixe/Input`) mapped to **E** in `IMC_Rixe` (player-mappable name `Interact`, shown "Interagir", row added to the Keys tab of `WBP_RixeMenu` via `RixeAddInteractRow`); `BP_ShooterCharacter` calls `RixeInteract` on its Started event (a held key is one use). No gamepad binding yet.
- **Placement (done):** `Lvl_ArenaShooter` had one doorway, the template `BP_DoorFrame` (an automatic, non-replicated sliding door) at (-950, 0, 0). It is replaced by its static frame meshes (`RixeDoorFrame_0..4`, Static, folder `RixeDoors`) and a double door: `RixeDoor_Arena_A` (hinge -1150, 0, 0, yaw 0) and `RixeDoor_Arena_B` (hinge -750, 0, 0, yaw 180), each leaf 200 x 10 x 240 cm (`M_FlatCol`), trigger extent (110, 150, 120). The doorway is a 300 cm deep tunnel, so both instances use `OpenAngle` **85** (at 100 the open leaf ends inside the frame posts and cannot be aimed at to close it). Navmesh rebuilt (static); path through the doorway valid.
- **Tested in PIE** (listen server + 2 clients, then 120 ms / 1 % loss, SUIVI 57.1). Not tested: packaged build, dedicated server, two machines.

## Settings (tabbed menu)

`WBP_RixeMenu` is organised in tabs **Play / Arsenal / Graphics / Controls / Keys / Sound** (labels are French on screen), in a futuristic style (dark background, cyan borders). The button of the active option is highlighted (`RefreshOptions`).

- **Rebindable keys:** Enhanced Input user settings enabled (`DefaultInput.ini`, `bEnableUserSettings`). Every keyboard/mouse key has a name (`MoveForward`, `Sprint`, `Aim`…) in `IMC_Default`, `IMC_Weapons` and the new `IMC_Rixe` (`Content/Rixe/Input`, actions `IA_Sprint`, `IA_Aim`, `IA_Reload`, `IA_Weapon1/2`, `IA_CrouchToggle/Hold`, `IA_Chat`, `IA_Voice`, the last one off: see "Voice chat"). One `WBP_RixeKeyRow` row per action, with two `InputKeySelector` boxes (primary / secondary); the change is applied immediately and saved (`SaveSettings` of Enhanced Input). "Reset keys" button.
- **Sensitivity:** normal and while aiming (multiplier, adjusted according to the weapon zoom), axis inversion, aim mode hold / toggle.
- **Saving:** `BP_RixeSaveSettings` (slot `RixeReglages`) keeps sensitivities, field of view, volume, inversion, aim mode, FPS counter and nickname; the graphics go through `GameUserSettings`.

## Step 1: rendering, performance, interface

- **Rendering:** Lumen (global illumination and reflections), Nanite, virtual shadows and TSR stay active by default. The arena's post-process volume locks the exposure (min = max = -0.5 EV, no more brightness "pumping"), limits sky leaks (`LumenSkylightLeaking` 0.1), lightens the shadows without making them black (local exposure: shadows 0.75, highlights 0.9) and raises the contrast (1.15) and the saturation (1.08 to 1.12) a little.
- **Prototype quality** Low / Medium / High / Epic (`GameUserSettings`; the log used to list the same four levels as Basse / Moyenne / Haute / Ultra, and the on-screen labels are still French); at **Low**, Lumen is switched off (`r.Lumen.DiffuseIndirect.Allow 0`, `r.Lumen.Reflections.Allow 0`) for small graphics cards. Anti-aliasing selectable **TSR / TAA / FXAA** (`r.AntiAliasingMethod` 4 / 2 / 1), frame-rate limit (60 / 120 / 144 / unlimited), vertical sync, display mode, field of view slider **80 to 120**. `ApplyGraphicsPrefs` (`BP_RixeGameInstance`) reapplies these choices at launch; the anti-aliasing is saved with the other settings (`AAMethod`).
- **Interface kit:** panels with rounded corners (8 to 16 px), blurred background (`BackgroundBlur`), 1.5 px glowing cyan border, highlighted active tab; same style for the HUD score and chat.

## Graphics presets (C++, spec 30.1, 11-12 Dec 2026, SUIVI 98, 100, 101, 102)

**Where the player finds it:** menu (M or Escape) → GRAPHISMES → "Qualité graphique" button (shows the active setting, e.g. `Équilibré  ›  modifier`) → graphics screen. The prototype 4-level row `PageGfx/RowQuality` is hidden from C++; the `.uasset` is not modified. Display mode, VSync, FPS limit, anti-aliasing method and field of view stay in the menu page.

**Graphics screen (`SRixeGraphicsPanel`, `RixeGraphicsPanel.*`):**
- One page, and every click applies at once (no Apply button). On top, the six presets side by side from the smoothest to the best looking (the active one filled in cyan, one line of description; Équilibré is the default), then one orange line per option this PC replaces.
- "Personnalisé": one row of buttons per option, the value really used filled in. Always shown: 3D resolution (50 / 65 / 75 / 90 / 100 %), shadows, lighting, reflections, textures, effects. "Plus d'options": anti-aliasing quality, post-process, view distance, foliage, materials, landscape, hardware ray tracing. View distance and effects never go under Moyen. Values equal to a preset's select that preset again. Tooltips on the option names.
- "Mes configurations" (save under a name, apply, Renommer / Supprimer, 20 max). Footer: "Tester mon PC (45 s)", "Annuler mes changements" (back to what was active when the screen was opened), "Fermer (Échap)" on top.

**Benchmark (spec 30.2, SUIVI 104):** "Tester mon PC (45 s)". `URixeGraphicsSubsystem::StartBenchmark` applies the six presets in turn on the current, still view (1.5 s warm-up + 6 s measured each, `t.MaxFPS` and `r.VSync` set to 0 at their own priority and put back), without saving them, then applies the player's choice again. Results (average, 1 % low = 99th-percentile frame, worst frame; scene, resolution, date) are kept as last and previous run in `graphics.json`; the screen shows both with the change, and recommends the best-looking preset whose average reaches the chosen target (60/90/120/144/240) and whose 1 % low reaches 75 % of it, applied only on the player's click. Closing the screen, choosing a setting or the data reset cancels a run. Test command `rixe.gfx.Bench [s] [quit]`.

**Default (Équilibré), 13 Dec 2026 (SUIVI 158)** uses GI 0, reflections 1, anti-aliasing and shadows 1, other groups 2 and 75 % 3D resolution. Performance also uses GI 0, reflections 1 and 75 % resolution. UE 5.8 enables Lumen diffuse lighting at GI 1, including in the older test.3 package on supported hardware.

**Ultra is the game's maximum, not one PC's:** every scalability group at Cinematic (4), native 3D resolution, and Lumen with hardware ray tracing (`r.RayTracing.Enable=1`, `r.Lumen.HardwareRayTracing=1`, `r.Lumen.HardwareRayTracing.LightingMode=1`: full lighting at each ray hit). The project compiles ray tracing in (`r.RayTracing=True`, `r.RayTracing.EnableOnDemand=True`) but starts with `r.RayTracing.Enable=0`; only Ultra or the custom option switches it on at runtime. Without a DXR GPU (e.g. GTX 1070), `Resolve` records "Ray tracing matériel → Lumen logiciel" and Ultra runs as Cinematic with software Lumen. No other preset uses ray tracing.

**Code:** `URixeGraphicsSubsystem` (GameInstance, not on dedicated servers, not auto-applied in PIE; `RixeGraphicsPresets.*`) owns the state; `FRixeGraphicsRules` is the pure preset table (11 scalability groups + 3D resolution) and `Resolve` (support checks, floors, recorded replacements). Applied with `UGameUserSettings::ApplyNonResolutionSettings`; saved in `Saved/RixeLocal/graphics.json` (cleared by the local data reset → Équilibré). The prototype `BP_RixeGameInstance.ApplyGraphicsPrefs` and the menu's `ApplyGfx` set the Lumen switches from the console: the subsystem re-sets them after each apply and when the menu closes. Blueprint API: `GetPresets`, `GetPresetValues`, `ApplyPreset`, `ApplyCustomValues`, `ApplyCustomConfig`, `GetActive`, `GetCustomConfigs`, `Save/Rename/DeleteCustomConfig`, `OpenGraphicsPanel`. Console: `rixe.gfx.List`, `rixe.gfx.Preset <0-5|name>`, `rixe.gfx.Show`; test only `rixe.gfx.Sweep`, `rixe.gfx.MenuTest [panel]`, `rixe.gfx.Shot PATH [s] [quit]`. Tests `RIXE.GraphicsPresets.*`.

**Weapon detail per preset (16 Dec 2026, SUIVI section 167):** every weapon, iron sight and attachment mesh has five models: LOD0 Ultra, LOD1 High and Very high, LOD2 Balanced, LOD3 Performance, LOD4 Ultra performance. `SyncWeaponDetail` selects the minimum level through `r.StaticMesh.MinLodQualityLevel`. Triangle counts and the rebuild steps are in `docs/ARSENAL_SERIE1.md`. `NearClipPlane` is 2 cm (was 5), so the rear of the weapon is not cut while aiming.

**Ammunition counter:** the player controller creates it after the first weapon is active, so `RixePresentation::SyncBulletCounter` gives it the held weapon's values when it appears.

## Aiming through the sight

While aiming, `RixeAdsTick` (`BP_ShooterCharacter`, every frame, local player) places the camera behind the weapon's sight point (`RixeSightOffset`, `RixeEyeDist`) and reduces the field of view (`RixeAdsFov`), with a smooth transition. The server knows the aim state (actions 7 / 8): movement slowed to 420.

## Score and end of round

The prototype counts the eliminations of each team (`TeamScores`): the Red score matches the deaths of the Blue team, and the other way round. `BP_RixeMatchRules` uses the same rule. **Death credit and respawn (1 Dec 2026, SUIVI sections 22 and 37):** a death gives a point to the enemy team only if an enemy damaged the victim in the last 5 s (`RixeNoteDamage` / `RixeScoreDeath`), once per pawn (`RixeDeathScored`); a player who leaves within 5 s of enemy damage also gives that point (`BP_ShooterGameMode.RixeLogoutCredit` from `OnLogout`). The corpse is removed and the player respawns 3.0 s after a credited death and 4.0 s after a suicide or uncredited death (`RixeRespawnDelayV`); bots use the same delay and the director refills them on its 1 s tick. **This elimination counter is not yet the final contribution score** defined in section 3 of the specification, which must also reward objectives, assists, defence and support with anti-farming protections. It must therefore be treated as a provisional prototype score, not as a complete implementation of the approved scoring. On victory, the "VICTOIRE DE L'ÉQUIPE …" (TEAM … WINS) banner is shown to every player, then the server restarts the arena (`servertravel`) and the clients reconnect on their own.

## Game interface (`Content/Rixe/UI/WBP_RixeHUD`)

Red | Blue score at the top, the time left and the score to reach under it (C++ overlay, 3 Dec 2026), end banner (victory or draw), chat at the bottom left, key help, microphone indicator. Outlined text to stay readable on a light background.

## Customisable crosshair (C++, spec section 21)

`URixeCrosshairSubsystem` (LocalPlayer subsystem, `Source/fps/.../RixeCrosshair.*`) adds a full-screen, hit-test-invisible `URixeCrosshairWidget` (Z order -10, under the HUD, menus and scope) whenever the local player controller changes, so it also returns after a `servertravel`. It paints a **cross** or **round** shape with size, thickness, gap, arm length, circle diameter, colour, opacity, centre dot, black outline and contrast halo. **Dynamic** mode opens it with the local pawn's own speed and while falling; it fades out while aiming down sights (reads `BP_ShooterCharacter.RixeAdsAlpha`). Purely visual: it reads nothing about other players.

Settings are saved in the `RixeCrosshair` save slot (active style, 3 profile slots, on/off), clamped on load. They are edited on the menu screen (below) or through the chat box, handled locally and never sent (routed from `URixeSafetySubsystem::HandleChatCommand`): `/xhair` (or `/reticule`) shows the current values and the usage; `/xhair forme rond|croix`, `taille`, `epaisseur`, `ecart`, `longueur`, `diametre`, `couleur cyan|jaune|magenta|blanc|vert|rouge|orange|RRGGBB`, `opacite`, `point|contour|halo|dynamique on|off`, `preset classique|point|rond|precis`, `reset`, `profil save|load 1-3`, `on|off`. Blueprint API: `GetStyle`, `SetStyle`, `ApplyPreset`, `SaveProfile`, `LoadProfile`, `SetCrosshairEnabled`; `URixeCrosshairWidget::PaintCrosshair` is shared with the live preview.

Menu screen (issue 264): a « Réticule » button at the end of the graphics page (`RixeBtnCrosshair`, added from C++ by `URixeMenuButtonsSubsystem`) opens `SRixeCrosshairPanel` over the menu: every setting with a live preview, presets, 3 profiles, reset; Escape or gamepad B closes. Sliders apply while dragged and save on release.

Not done yet: reaction to firing, per-weapon settings, cross-platform sync (no account system yet).

## Loading-screen background (C++, spec 72, SUIVI 155)

`URixeLoadingScreenSubsystem` (game instance; not created on dedicated servers or commandlets). The « Écran de chargement » button next to « Réticule » on the graphics page opens `SRixeLoadingPanel`: pick a PNG or JPEG with the Windows file selector, preview, confirm or cancel, veil, zoom and framing, back to the default background. `RixeLoadingImage` checks the real format from the header, the file size and 64-8192 pixels per side. The stored copy is `Saved/RixeLocal/LoadingScreen.jpg` (longest side 2560), the framing is in `LoadingScreen.txt`. MoviePlayer shows it during a map load, a viewport widget during seamless travel. WebP is not accepted.

## Sound effects (C++, SUIVI 140)

Every sound is original and synthesized at run time (`RixeAudioSynth`), with no asset. `URixeAudioSubsystem` (GameInstance, not on a dedicated server) reads what the machine already knows (replicated Blueprint variables such as `Current HP`, `Current Weapon`, `Current Bullets`, `RixeHitSeq`, movement, doors, match state, chat) and plays through the master submix, so the menu's master volume applies. Sounds in the world are spatialized and muffled by walls. No RPC is added. Console: `rixe.audio.Enabled`, `rixe.audio.Log`. Renaming one of those Blueprint variables silences its sound: `RIXE.Audio.BlueprintNames` fails.

The pause menu's Audio tab opens a "Sons" screen (C++ Slate, `RixeSoundPanel`): three library sounds, volume and on/off for hit, head hit, elimination and damage taken (spec 77), and the optional visual sound indicator (spec 76, off by default, `RixeSoundIndicator`). Saved in the `RixeSounds` slot, covered by export, import and full reset.

## Text chat

**Enter** opens the input area, **Enter** sends, **Esc** cancels. The server appends "Nickname: message" to the GameState's `ChatLog` (last 8 lines), replicated to everyone. Server-side protection: message cut to 100 characters, at most one message every 0.5 seconds per player. Since `c7de2a4` (phase 3 item 6, SUIVI section 32) `RixeChatLine` also replaces newlines and carriage returns, trims, drops empty messages, allows at most 5 messages per player per 10 s, refuses the same message (case-insensitive) within 10 s, and takes the sender name from the server `PlayerState` with `:` and control characters replaced (24 characters when written; names are limited to 20 characters by the server since SUIVI section 77). Player lines are stored as `¦Name : text`; system lines have no marker.

**Local text-chat mute:** typing `/mute <name>`, `/unmute <name>` or `/mutes` in the chat box is handled on the client only (`WBP_RixeHUD.RixeChatCommand`) and never sent. `RixeChatText` hides the muted senders' lines and shows a local note. The list lives in `BP_RixeGameInstance.RixeMutedNames` for the session (it survives match restarts, it is not saved). Names are not a stable identity: a renamed player is no longer muted. Blocking and reporting (SUIVI section 45): `/block`, `/unblock`, `/blocks` and `/report name category [context]` are handled by the C++ `URixeSafetySubsystem` through `WBP_RixeHUD.RixeChatCommand2`. The block list is saved locally by display name (`Saved/RixeSafety/Blocked.txt`) and follows a rename for as long as the player stays. There is no report service: `/report` says so and points to `/block` or the server's administrator.

## Voice chat (off)

There is no voice chat. Unreal writes the sender's platform id in every voice packet, and with the `Null` platform that id is "<PC name>-<Windows login id>", which the host relays to everyone: this breaks the zero-data decision (`DECISIONS_ZERO_DATA_2026-12-06.md`). It was on in the test builds up to `v0.1.0-test.8`.

- `DefaultEngine.ini`: `[OnlineSubsystem] bHasVoiceEnabled=false` and `[Voice] bEnabled=false`, read when the editor or the game starts. With them the `Null` platform has no voice interface: nothing is captured, sent, played or relayed.
- The Blueprints still contain the feature: `IA_Voice` (key V) runs `ToggleSpeaking`, the key list has its row, the HUD's help line names it, and the menu (Host / Join) and `RixeVoiceSession` in `BP_ShooterPlayerController` open an online session that only the engine's voice needs. `RixeVoice.cpp` follows the setting and takes this away at run time: the key is unbound for each player controller (`URixeLocalPlayer`), its row and its hint are hidden (`URixeMenuButtonsSubsystem`), and every session is closed as soon as it is created (`URixeSafetySubsystem`, dedicated servers included). An open `Null` session also answers searches on the local network with the PC name and the Windows login id.
- A player whose build still has voice on (`v0.1.0-test.8` or older) is disconnected by a newer host when they press V, because the host treats the packet as corrupted (read in the engine code, not tested). Everyone in a match should use the same version.
- Automation test: `RIXE.VoiceOff`.

Switching voice back on needs a sender id that does not come from the PC, and an owner decision.

## Movement, connection codes and moderation

- **Predicted movement speed (C++, audit S7, SUIVI section 44):**
  - `BP_FirstPersonCharacter` now derives from `ARixeCharacter`, whose movement component is `URixeCharacterMovement`.
  - Sprint and aim intent travel in saved moves (custom flags 0 and 1), and the ADS speed blend advances per move.
  - `GetMaxSpeed` = `lerp(sprint ? 900 : 600, 420, blend) × weapon RixeMoveMul`.
  - Blueprint feeds it through `RixeApplySpeed` → `RixeSyncMove` → `RixeSetMoveInputs(bSprint, bAds, bSprintBlocked, MoveMul, AdsTime)`. On the server copy of a remote player these values are the server's own checks.
  - Bots do not call it and keep `MaxWalkSpeed`.
- **Connection codes (C++, spec section 79):** `URixePrivateCodeSubsystem`. Host `/code [minutes]`, `/code ip`, `/code menu`, `/code off`, `/code show`, `/code copy`; player `/join CODE` or the code in the main-menu join field. A `RIXE-` code carries the host's address: the player confirms before connecting. Internet play needs port forwarding or a virtual network.
- **Player cap:** `[/Script/Engine.GameSession] MaxPlayers=12`; a 13th human is refused with "Server full"; bots use no seat.
- Chat routing: `WBP_RixeHUD.RixeChatCommand2` → `URixeSafetySubsystem` → `URixePrivateCodeSubsystem::HandleChatCommand` → moderation, then local profile.
- **Server moderation:** `URixeModerationSubsystem`, see [docs/PLAYER_HOSTING.md](docs/PLAYER_HOSTING.md).

## Anti-cheat

The prototype documents server authority over several elements: damage applied by projectiles, deaths, scores, victory, bot creation and chat length/frequency limits. **This is not a complete anti-cheat validation.** The RPCs and parameters received from the client, the rate of fire, ammunition, movement, abilities, spawns and results still have to be audited and tested against section 5 of the specification.

Known limits: the aim comes from the client and can be manipulated; a listen server belongs to a player who can cheat themselves or falsify the match state. Never claim that a modified client cannot cheat on the sole basis of the current PIE tests. Ranking and competitive rewards stay disabled until integrity is demonstrated. A possible client-side anti-cheat does not replace server authority and must be evaluated according to the platforms and licences actually chosen.

## Player names (3 Dec 2026, SUIVI section 77)

The host decides every player name: `ARixePlayerState::SetPlayerName` cleans it (at most 20 characters; no space, `:`, chat line marker, control or invisible character), makes it unique among human players and allows 5 changes per minute. Test: `Tools/net_name_test.py`. Look-alike letters from other alphabets are not detected.

## Tested

Match started in the editor: the arena shows with the new lighting, the 0 | 0 score is shown, no script error.

Pause menu tested in the editor with mouse and keyboard: opening and closing with M, "Reprendre la partie" (Resume) button, quality "Epic", axis inversion, sensitivity slider; the values are kept when the menu is reopened.

Multiplayer tested in the editor with 2 players (listen server + 1 client):

- the client connects, both players appear with pistol and rifle;
- chat: message typed on the client, shown on the client and on the server with the nickname;
- client shot: the server receives the order, fires in its place, the damage hits a bot (100 → 50 → 25 HP), the bot dies, the score becomes Red 1 | Blue 0 on the client;
- end of round: "VICTOIRE DE L'ÉQUIPE ROUGE" banner on both players, new round started 6 seconds later, the client reconnected, scores reset to 0;
- V key: commands `ToggleSpeaking 1` then `0` sent;
- log: no script error during the matches.

Teams tested in the editor with 2 players: server in Red on a `RED` point, client in Blue on a `BLUE` point, no bot, each sees the other in their colour; the Red player wounds then eliminates the Blue one, the score becomes Red 1, the Blue player respawns on the Blue side with **500 HP (unintended, see `DECISIONS_SETTINGS_LICENSE_2026-11-28.md`; bots seem to have 100 HP)**. In solo, the bots appear in blue.

Keys tested in the editor with 2 players, on the server then on the client: C crouches (the other player sees it, capsule lowered), "&" / "é" switch to the rifle / pistol, the wheel alternates; in 1 second, Shift + movement covers about 1.3 times the distance of walking (position read on the server side, so accepted by the server; the target ratio is 1.5). The right-click zoom could not be tried: the test tool cannot hold that button (since then, the "toggle" mode makes it testable: the camera moves behind the rifle's sight). R: 37 bullets out of 40 after three shots, 40 after the reload, on the server; magazine also refilled for the client. No script error.

Step 1 tested in the editor with 2 players (client window): Graphics tab, "Low" switches Lumen off (both variables go to 0, quality 0), "Epic" turns it back on; "TAA" sets `r.AntiAliasingMethod` to 2, "TSR" sets it back to 4; the status message and the active button follow; the field-of-view slider widens the view. Menu, score and chat in the new style. No script error.

Fix found on re-check: two "HasAuthority" branches also sent the client case to the same node (projectile damage applied on the clients, bot spawn requested on the clients). The client case now does nothing.

## Seamless match restart (3 Dec 2026, SUIVI section 76)

The match restart is still `BP_RixeMatchRules`' server travel to the same map, but it is now **seamless**: `ARixeGameState` sets the game mode's `bUseSeamlessTravel` from `rixe.match.SeamlessRestart` (default 1) when a match starts. Clients stay connected (no new join, no drop and retry over EOS P2P). `BP_ShooterGameMode` derives from `AGameModeBase`, so every player still gets a new controller, player state and pawn; `ARixePlayerState::CopyProperties` carries the verified EOS id over and clears `bTeamAssigned` on the replaced controller, which the engine keeps alive until a remote client has swapped (without this, a player was balanced against their own past self and both could end in one team). `TransitionMap` is empty (engine default transition world). `rixe.match.SeamlessRestart=0` restores the reconnecting restart described below.

## Packaged listen-host match restart (fixed 1 Dec 2026, SUIVI section 26)

After a victory the host runs `servertravel`; the client reconnects during the travel pause and host map load. The client used to give up after `IpNetDriver.ResolutionConnectionTimeout` (engine default 20 s) and fall back to a standalone map. `Config/DefaultEngine.ini` now sets it to 60 s, and `BP_RixeMatchRules` appends `?listen` to the restart travel on a listen server. The `NetMode = Standalone` line printed by World Partition during the host's map load is normal: the host listens on port 7777 again right after. Verified on packaged build `65fe6a1` over loopback for both command-line `?listen` hosting and the in-game **Héberger** button (two restarts each, client reconnected every time). `Tools/packaged_listen_restart_test.py` repeats the command-line check. Not verified: separate machines, Internet, late join.

## Note

The texts "Roaming while Searching" / "Idling while Searching" that showed above the bots came from "Debug Text" tasks of the template's state trees (`ST_Shooter`, `ST_Shooter_ShootAtTarget`), visible in the editor and in packaged Development builds. All 10 tasks were removed on 11 December 2026 (`SUIVI_PHASES_RIXE.md` entry 91).

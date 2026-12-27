# RIXE arsenal, series 1: ten original weapon models (11 December 2026)

Owner request of 11 Dec 2026: build the weapons listed in the spec, at most 10 for now, with Blender.
Source of the list: spec section 71.3 (first series of 8, then the first two of the next series).

This file is the production sheet required by spec 71.4. It does **not** prove that the weapons are playable:
see "Status" below.

## Integration on the development branch

The Arsenal header cycles local session models for three existing gameplay profiles. AR offers DUET, KESTREL, ORMEAU, CARREAU and FLAMBERGE. SMG offers MOUCHE and VAPEUR. Pistol offers VEX3, KORA and BASTION. Each selector includes STANDARD to restore the previous mesh. The visual choice does not replicate to peers or change the loadout, ammo, fire intervals, damage or hit detection. These are cosmetic options, not independent weapons with reference-specific gameplay.

BodyMat and AccentMat are resolved by slot name because the FBX and stock meshes order their slots differently. Since 16 Dec 2026 every weapon uses `M_RixeWeapon`, with a grain texture baked by `Tools/art/bake_weapon_grain.py`. Since 25 Dec 2026 the coloured strips of the weapon bodies are framed enamel inlays, the standard skin has a field finish, and each of the six other finishes has its own wear and grain (work started in PR 319). The rear sights of KORA, MOUCHE and VAPEUR, solid blocks until then, are open notches. Dedicated animation sets, a full attachment fit check and DUET-specific gameplay remain outstanding.

## Rule applied (spec 71.1)

The third-party weapons named in 71.3 are **gameplay references only**. Every model here is an original RIXE
design generated from code (`Tools/rixe_blender_weapons.py`), with RIXE names. No model, texture, blueprint,
screenshot or file from Black Ops II/III, XDefiant or Apex Legends was used, and no distinctive fictional design was
reproduced. The reference names do not appear in any asset name or in the game.

## The ten weapons

| RIXE name | Class | Gameplay reference (71.3) | Original design | Tris | Separate parts in the .blend |
|---|---|---|---|---|---|
| VEX-3 | Pistol (burst) | B23R (BO2) | long frame, slide with four side cuts, under-rail | 24,038 | Slide, Frame, Grip, Mag, Trigger, Selector |
| KORA | Pistol (burst) | RK5 (BO3) | compact, bevelled metal slide, top compensator window | 20,892 | Slide, Frame, Grip, Mag, Trigger |
| BASTION | Heavy pistol | D50 (XDefiant) | massive slide with top rib, six side cuts, exposed hammer | 25,888 | Slide, Frame, Grip, Mag, Hammer, Trigger |
| DUET | Assault rifle (2-round burst) | AN-94 (BO2) | compact body, vented handguard, skeleton stock, curved magazine | 39,198 | Receiver, Handguard, Barrel, Muzzle, Stock, Mag, Bolt, ChargingHandle |
| KESTREL | Assault rifle | KN-44 (BO3) | flat top, octagonal ringed handguard, solid stock with lightening cuts | 41,040 | Receiver, Handguard, Barrel, Muzzle, Stock, Mag, Bolt, ChargingHandle |
| ORMEAU | Modular assault rifle | ACR 6.8 (XDefiant) | tall receiver, box handguard with side rails, stock on a tube, full-length top rail, no iron sights (optic expected) | 40,176 | Receiver, Handguard, Rail, Barrel, Muzzle, Stock, Mag, Bolt |
| CARREAU | Carbine | R-301 Carbine (Apex) | angular body with side window, straight magazine, cut-out stock with accent butt plate | 37,568 | Receiver, Handguard, Barrel, Muzzle, Stock, Mag, Bolt |
| FLAMBERGE | Heavy assault rifle | VK-47 Flatline (Apex) | thick body, two-row vented shroud, wide strongly curved magazine, large brake | 37,090 | Receiver, Shroud, Barrel, Muzzle, Stock, Mag, Bolt, ChargingHandle |
| MOUCHE | Compact SMG | MSMC (BO2) | magazine in the grip, wire folding stock, slotted barrel sleeve | 21,260 | Receiver, Shroud, Grip, Mag, Stock, Bolt |
| VAPEUR | SMG | VMP (BO3) | tubular body with top slots, front-mounted magazine, integrated fore-grip, folding stock | 33,164 | Receiver, Barrel, Muzzle, Mag, ForeGrip, Stock, Bolt |

Triangle counts are the Unreal LOD0 (Ultra) counts after the import of 25 Dec 2026; the other levels are below.

## Model per graphics preset (16 December 2026)

The graphics preset picks the model of every weapon and attachment (`r.StaticMesh.MinLodQualityLevel`). Triangles
after import in Unreal:

| Asset | Ultra | High, Very high | Balanced | Performance | Ultra performance |
|---|---|---|---|---|---|
| `SM_Att_Comp` | 5,352 | 2,800 | 1,400 | 424 | 204 |
| `SM_Att_ExtMag` | 3,056 | 1,520 | 752 | 280 | 182 |
| `SM_Att_Laser` | 3,054 | 1,698 | 890 | 522 | 332 |
| `SM_Att_RedDot` | 3,572 | 2,104 | 1,208 | 520 | 304 |
| `SM_Att_Scope2x` | 5,188 | 2,868 | 1,764 | 724 | 538 |
| `SM_Att_Supp` | 12,748 | 6,148 | 3,288 | 948 | 474 |
| `SM_Att_VGrip` | 7,352 | 3,720 | 1,316 | 440 | 250 |
| `SM_Wpn_AR` | 70,994 | 37,944 | 17,192 | 7,420 | 3,656 |
| `SM_Wpn_AR_Irons` | 3,080 | 1,792 | 824 | 344 | 270 |
| `SM_Wpn_BASTION` | 25,888 | 13,814 | 5,568 | 1,980 | 922 |
| `SM_Wpn_CARREAU` | 37,568 | 20,402 | 8,516 | 3,448 | 1,684 |
| `SM_Wpn_DMR` | 70,826 | 37,796 | 17,828 | 7,452 | 3,526 |
| `SM_Wpn_DUET` | 39,198 | 21,418 | 9,186 | 3,942 | 1,902 |
| `SM_Wpn_FLAMBERGE` | 37,090 | 20,124 | 8,526 | 3,946 | 1,900 |
| `SM_Wpn_KESTREL` | 41,040 | 21,314 | 8,676 | 3,848 | 1,862 |
| `SM_Wpn_KORA` | 20,892 | 10,908 | 4,328 | 1,388 | 714 |
| `SM_Wpn_LMG` | 59,080 | 31,952 | 14,310 | 6,794 | 3,254 |
| `SM_Wpn_LMG_Irons` | 3,544 | 2,076 | 960 | 480 | 332 |
| `SM_Wpn_MOUCHE` | 21,260 | 11,208 | 4,320 | 1,832 | 1,048 |
| `SM_Wpn_ORMEAU` | 40,176 | 21,656 | 9,028 | 3,772 | 2,340 |
| `SM_Wpn_Pistol` | 26,332 | 14,378 | 6,152 | 2,980 | 1,414 |
| `SM_Wpn_Revolver` | 31,176 | 17,210 | 7,756 | 3,144 | 1,538 |
| `SM_Wpn_SMG` | 73,330 | 39,564 | 17,976 | 6,548 | 3,186 |
| `SM_Wpn_SMG_Irons` | 3,080 | 1,792 | 824 | 344 | 318 |
| `SM_Wpn_Shotgun` | 37,686 | 21,308 | 9,980 | 3,980 | 1,894 |
| `SM_Wpn_Sniper` | 52,020 | 28,706 | 13,370 | 6,086 | 2,914 |
| `SM_Wpn_VAPEUR` | 33,164 | 17,866 | 7,564 | 3,036 | 1,682 |
| `SM_Wpn_VEX3` | 24,038 | 12,742 | 5,102 | 1,762 | 858 |

## Pipeline (spec 71.2)

1. `blender --background --factory-startup --python Tools/rixe_blender_weapons.py -- <out> [ids]`
   (Blender 5.3.1, free). Each weapon is built from named parts: side profiles extruded, boxes, cylinders and
   boolean cuts, with bevel and weighted-normal modifiers. Outputs per weapon:
   `<ID>.blend` (moving parts kept as separate objects for later rigging), `SM_Wpn_<ID>.fbx`
   (one mesh, smart-projected UVs, `SOCKET_*` empties), `preview_<ID>.png`, and `meta.json`.
2. `UnrealEditor-Cmd fps.uproject -run=pythonscript -script="Tools/rixe_import_weapons.py <out>"` imports them to
   `/Game/Rixe/Weapons/Meshes/Series1/SM_Wpn_<ID>`, assigns the existing weapon materials to the
   `BodyMat` / `DetailMat` / `AccentMat` / `GlassMat` slots (the same slots as `SM_Wpn_AR`, so the skin
   material instances apply), adds a box collision and generates lightmap UVs.

Since 16 Dec 2026 these ten models, the eight base weapons and the attachments go through one kit, which replaces
steps 1 and 2 for the shipped assets:

1. `blender --background --factory-startup --python Tools/rixe_base_weapons.py -- <out> [--preview] [ids]`
   (shared parts in `Tools/rixe_gunkit.py`) writes five models per weapon.
2. `blender --background --factory-startup --python Tools/art/bake_weapon_grain.py -- <out>/T_RixeWeaponGrain.png`
3. `UnrealEditor-Cmd fps.uproject -ExecutePythonScript=<absolute path>/rixe_import_base_weapons.py RIXEWPN=<out>`
   fills the existing assets. Paths, slots and sockets do not change. The script path must be absolute and without
   spaces: a relative path is looked for in the engine folder, nothing is imported and the editor still exits 0.
   Require one `RIXE_BASE OK` line per mesh (28).

Conventions are those of `Tools/rixe_weapons.py`: centimetres, X lateral, Y forward, Z up, right-hand grip at the
origin; long guns have the bore axis at z = 9.9, pistols around z = 9.5. The FBX is mirrored on Y at export
because Unreal's FBX import flips Y; the imported bounds match the Blender coordinates exactly.

Sockets in each static mesh: `Muzzle` (all), `Sight` (optic mount, long guns), `Under` (under-barrel mount,
long guns except MOUCHE). ADS data (`sight`, `eye`, `fov`) for each weapon is in the generator, in the same form
as `Tools/weapons_meta.json`.

The `.blend`, FBX and preview files are build outputs: they are regenerated from the script and are not
committed.

## Status (spec 71.4 and 71.6)

Done and checked on 11 Dec 2026:
- 10 models generated in Blender, rendered previews checked by eye.
- 10 static meshes imported headless in Unreal 5.8; the import log shows bounds, triangle counts, the three
  material slots and the sockets for each (muzzle at +Y, as for the existing weapons).

**Not done / not verified:**
- **Gameplay stats.** Spec 71.1 requires the reference stats to be documented from the source game (game,
  version/patch, rate of fire, damage, reload, recoil, spread, magazine, ADS time, range, falloff, projectile
  speed) and forbids inventing them. They are not documented yet, so no weapon Blueprint, loadout entry or
  balance value was created: the meshes are not playable.
- PBR textures (Krita / Material Maker), rigging and animations (reload, inspect).
- Performance on Depot and at Ultra. On Arena, 10 v 10, the new models have no measurable cost at Balanced and High
  (25 Dec 2026, one PC, section 248 of the follow-up record). The first-person view was checked in pictures of a packaged build on 25 Dec 2026 (hip and sight, on Arena
  and Depot); there is no close inspection view in the game, and clipping was only looked at in those pictures.
- Spec 71.4 asks for one reference prototype before a series; the owner asked for up to ten on 11 Dec 2026.

Next verifiable action: the owner picks the prototype to finish first; document its reference stats; then
create its `BP_Rixe_*` child of `BP_ShooterWeaponBase` and test it in PIE.

## DUET: reference stats (spec 71.1), chosen by the owner on 11 Dec 2026

Source: Call of Duty Wiki, page "AN-94", section "Call of Duty: Black Ops II", infobox and Multiplayer text,
read on 11 Dec 2026 (wikitext at `https://callofduty.fandom.com/wiki/AN-94?action=raw`). Community wiki, not
an official Treyarch sheet; the page names no patch, so the values are those of the final BO2 multiplayer
version as documented there. Configuration: base weapon, no attachment, multiplayer, core (not Hardcore).

| Parameter | BO2 reference (as written) | Existing RIXE field |
|---|---|---|
| Damage | 40 below 29 m, 33 from 29 to 56 m, 24 beyond 56 m (step bands) | `RixeDamage`, `RixeRange`, `RixeMinDmgMul` (one falloff only) |
| Shots to kill (100 HP) | 3 / 4 / 5; "three if one bullet is a headshot" at 33, "four if one hits the head" at 24 | player `Max HP` = 100 |
| Head multiplier | not stated; the shots-to-kill text implies at least 1.17 | `RixeHeadMul` |
| Fire mode | automatic; select-fire attachment gives a 2-round burst | `Full Auto` |
| Rate of fire | first 2 rounds of each trigger pull at 937 RPM, then 625 RPM; select-fire burst 937 RPM in burst, 750 RPM overall | `Refire Rate` (one fixed interval) |
| Magazine | 30 (40 with Extended Clip) | `Mag Size` / `RixeBaseMag` |
| Ammo | start 30+90, max 30+240 | none (reserve not modelled) |
| Reload | infobox: 2.39 s, 3.12 s empty; text: animation 2.47 s, 3.1 s empty, reload cancel after 1.35 s | `RixeReloadTime` (one value) |
| ADS time | 250 ms | `RixeAdsTime` |
| Mobility | 95 % of base speed, 40 % when strafing | `RixeMoveMul` |
| Recoil | 50 left / 50 right, up 30 or 47.5, no down; centre speed 1500 (1600 in burst); first shot of a burst -5 % | `Firing Recoil` (engine units differ) |
| Hip-fire spread | "average" | `RixeSpreadDeg` |
| Penetration | intermediate / medium | none yet (spec 55) |
| Projectile speed, sprint-out | not stated | `RixeProjSpeed`, `RixeSprintOutTime` |

### Gaps that need an owner decision before coding (spec 71.1: no invented or modified stats)

1. **Damage bands and hyperburst are not supported** by `BP_ShooterWeaponBase` (single falloff, single refire
   interval). Respecting the reference means extending that owner system (step bands; per-trigger-pull fast
   first two rounds), server side, with a multi-client test.
2. **Head multiplier** is not documented in the source: pick a value (for example the minimum consistent with the
   text, 1.17, or the RIXE AR value 1.4) or find another source.
3. **Recoil, spread, centre speed** are BO2 engine units: they cannot be copied as is. A conversion rule is
   needed, or a qualitative match ("very low on the first two shots, low-medium after") tested by feel.
4. **Reload**: infobox (2.39 / 3.12 s) or animation length (2.47 / 3.1 s); tactical vs empty reload is one
   value today.
5. **Reserve ammo** (30+90 / 30+240) does not exist in RIXE.
6. **Projectile speed and sprint-out**: not in the source; keep the RIXE AR values (38,000 cm/s, 0.25 s)?

### Owner decisions of 11 Dec 2026 (answers to the gaps above)

1. Extend the weapon system to respect the reference exactly: step damage bands (40 / 33 / 24 at 29 m and
   56 m) and per-trigger-pull fast first two rounds (937 RPM, then 625 RPM), server side, reusable by later
   weapons; multi-client test.
2. Head multiplier: **1.2**.
3. Recoil and spread: **qualitative profile** (first two shots very low recoil, then low-medium, symmetric
   horizontal), tuned and checked in game.
4. Reload: **2.39 s tactical, 3.12 s empty** (adds the tactical / empty distinction).
5. and 6. not decided: reserve ammo stays unmodelled; projectile speed and sprint-out keep the RIXE AR values
   until the owner says otherwise (recorded as deviations).

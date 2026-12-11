# RIXE arsenal, series 1: ten original weapon models (11 December 2026)

Owner request of 11 Dec 2026: build the weapons listed in the spec, at most 10 for now, with Blender.
Source of the list: spec section 71.3 (first series of 8, then the first two of the next series).

This file is the production sheet required by spec 71.4. It does **not** prove that the weapons are playable:
see "Status" below.

## Rule applied (spec 71.1)

The third-party weapons named in 71.3 are **gameplay references only**. Every model here is an original RIXE
design generated from code (`Tools/rixe_blender_weapons.py`), with RIXE names. No model, texture, blueprint,
screenshot or file from Black Ops II/III, XDefiant or Apex Legends was used, and no distinctive fictional design was
reproduced. The reference names do not appear in any asset name or in the game.

## The ten weapons

| RIXE name | Class | Gameplay reference (71.3) | Original design | Tris | Separate parts in the .blend |
|---|---|---|---|---|---|
| VEX-3 | Pistol (burst) | B23R (BO2) | long frame, slide with four side cuts, under-rail | 4,622 | Slide, Frame, Grip, Mag, Trigger, Selector |
| KORA | Pistol (burst) | RK5 (BO3) | compact, bevelled metal slide, top compensator window | 3,468 | Slide, Frame, Grip, Mag, Trigger |
| BASTION | Heavy pistol | D50 (XDefiant) | massive slide with top rib, six side cuts, exposed hammer | 5,150 | Slide, Frame, Grip, Mag, Hammer, Trigger |
| DUET | Assault rifle (2-round burst) | AN-94 (BO2) | compact body, vented handguard, skeleton stock, curved magazine | 10,698 | Receiver, Handguard, Barrel, Muzzle, Stock, Mag, Bolt, ChargingHandle |
| KESTREL | Assault rifle | KN-44 (BO3) | flat top, octagonal ringed handguard, solid stock with lightening cuts | 8,907 | Receiver, Handguard, Barrel, Muzzle, Stock, Mag, Bolt, ChargingHandle |
| ORMEAU | Modular assault rifle | ACR 6.8 (XDefiant) | tall receiver, box handguard with side rails, stock on a tube, full-length top rail, no iron sights (optic expected) | 9,788 | Receiver, Handguard, Rail, Barrel, Muzzle, Stock, Mag, Bolt |
| CARREAU | Carbine | R-301 Carbine (Apex) | angular body with side window, straight magazine, cut-out stock with accent butt plate | 9,936 | Receiver, Handguard, Barrel, Muzzle, Stock, Mag, Bolt |
| FLAMBERGE | Heavy assault rifle | VK-47 Flatline (Apex) | thick body, two-row vented shroud, wide strongly curved magazine, large brake | 9,282 | Receiver, Shroud, Barrel, Muzzle, Stock, Mag, Bolt, ChargingHandle |
| MOUCHE | Compact SMG | MSMC (BO2) | magazine in the grip, wire folding stock, slotted barrel sleeve | 4,980 | Receiver, Shroud, Grip, Mag, Stock, Bolt |
| VAPEUR | SMG | VMP (BO3) | tubular body with top slots, front-mounted magazine, integrated fore-grip, folding stock | 7,460 | Receiver, Barrel, Muzzle, Mag, ForeGrip, Stock, Bolt |

Triangle counts are the Unreal LOD0 counts after import.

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
- PBR textures (Krita / Material Maker), rigging and animations (reload, inspect), LODs.
- First-person view and close inspection in game, clipping, performance; not tested in a build.
- Spec 71.4 asks for one reference prototype before a series; the owner asked for up to ten on 11 Dec 2026.

Next verifiable action: the owner picks the prototype to finish first; document its reference stats; then
create its `BP_Rixe_*` child of `BP_ShooterWeaponBase` and test it in PIE.

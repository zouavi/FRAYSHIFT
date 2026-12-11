"""RIXE - generator of the greybox team deathmatch map Lvl_RixeDepot (owner request of 11 Dec 2026).

Runs inside the full Unreal editor: the -run=pythonscript commandlet has no navigation system to create the navmesh,
and -ExecutePythonScript closes the editor before the navmesh exists. Use the editor console, or:
    UnrealEditor fps.uproject -ExecCmds="py <path without spaces>/rixe_mapgen.py" -RenderOffscreen -nosplash
then close that editor once the log shows "RIXE mapgen: ... saved" (a quit from an -ExecCmds script is ignored).
It (re)creates /Game/Rixe/Maps/Lvl_RixeDepot from the layout below, so the map is reproducible from text and
reviewed as code. Only engine basic shapes and the RIXE materials are used: no Epic example or Fab content.

Design (spec section 3 "Cartes de lancement"): an original small, fast, close-range map, 40 x 30 m.
- Point symmetry around the centre: (x, y) for red is (-x, -y) for blue, so both teams get the same map.
- Each spawn is closed by a wall with three exits, so no lane looks straight into a spawn (spawn-kill risk); the
  wall is neutral with a team-coloured band on top, and every start faces its nearest exit.
- Theme: a small freight depot. Centre: two offset shipping containers forming an S-shaped passage that cuts every
  spawn-to-spawn sightline. Each team has a raised control booth (1.5 m, one ramp, open on its other sides) that
  overlooks the centre but is exposed to the yard and the far side, so it can always be taken back. The opposite
  side is a loading lane of pallets and low cover for crouch fights. Longest open sightline is about 20 m.
- 6 PlayerStarts per team tagged RED / BLUE (what BP_ShooterGameMode and BP_RixeBotDirector look for), each with
  free floor around it because bots spawn up to 1.8 m from a start.
Units: centimetres, Unreal axes (X forward for red, Y right, Z up).
"""
import math
import sys

import unreal

MAP_PATH = "/Game/Rixe/Maps/Lvl_RixeDepot"
CUBE = "/Engine/BasicShapes/Cube.Cube"  # 100 cm cube, pivot at its centre
MAT = {
    "floor": "/Game/Rixe/Materials/MI_Rixe_Floor.MI_Rixe_Floor",
    "wall": "/Game/Rixe/Materials/MI_Rixe_Wall.MI_Rixe_Wall",
    "cover": "/Game/Rixe/Materials/MI_Rixe_Gold.MI_Rixe_Gold",
    "red": "/Game/Rixe/Materials/MI_Rixe_Red.MI_Rixe_Red",
    "blue": "/Game/Rixe/Materials/MI_Rixe_Blue.MI_Rixe_Blue",
}
MATCH_RULES = "/Game/Rixe/Blueprints/BP_RixeMatchRules.BP_RixeMatchRules_C"
BOT_DIRECTOR = "/Game/Rixe/Blueprints/BP_RixeBotDirector.BP_RixeBotDirector_C"

HALF_X, HALF_Y = 2000.0, 1500.0
WALL_H = 500.0
LOW = 110.0   # crouch cover
MID = 160.0   # standing cover
TALL = 300.0  # blocks sight and jumps

# Boxes: (label, centre x, centre y, size x, size y, height, material[, pitch[, base z]]) standing on z = base (default
# 0). A negative height
# is a floor slab (top at z = 0). A pitched box is a ramp whose low edge is on the floor. SHARED entries must be
# point-symmetric themselves; TEAM_SIDE entries are written for red and rotated 180 degrees for blue ("team"
# material becomes red / blue).

SHARED = [
    ("Floor", 0, 0, 2 * HALF_X + 200, 2 * HALF_Y + 200, -40, "floor"),
    ("Wall_South", 0, -HALF_Y - 50, 2 * HALF_X + 200, 100, WALL_H, "wall"),
    ("Wall_North", 0, HALF_Y + 50, 2 * HALF_X + 200, 100, WALL_H, "wall"),
    ("Centre_Crate_N", 0, 1050, 200, 200, MID, "cover"),
    ("Centre_Crate_S", 0, -1050, 200, 200, MID, "cover"),
]

TEAM_SIDE = [
    ("Wall_Back", -HALF_X - 50, 0, 100, 2 * HALF_Y + 200, WALL_H, "wall"),
    # Centre container (6 x 2.5 x 2.6 m); the other team's copy is offset the other way: an S-shaped passage.
    ("Container", -150, 280, 600, 250, 260, "cover"),
    # Spawn shield at x = -1500 with three 4 m exits (y = -1000, 0, +1000).
    # Neutral wall with a team-coloured band on top: the team reads from afar without a wall of solid colour.
    ("Spawn_Shield_A", -1500, -1350, 100, 300, TALL, "wall"),
    ("Spawn_Shield_B", -1500, -500, 100, 600, TALL, "wall"),
    ("Spawn_Shield_C", -1500, 500, 100, 600, TALL, "wall"),
    ("Spawn_Shield_D", -1500, 1350, 100, 300, TALL, "wall"),
    ("Spawn_Band_A", -1500, -1350, 110, 300, 40, "team", 0.0, TALL),
    ("Spawn_Band_B", -1500, -500, 110, 600, 40, "team", 0.0, TALL),
    ("Spawn_Band_C", -1500, 500, 110, 600, 40, "team", 0.0, TALL),
    ("Spawn_Band_D", -1500, 1350, 110, 300, 40, "team", 0.0, TALL),
    # Control booth: 4 x 4 m deck 1.5 m high (x -900..-500), ramp from the spawn side (rises 1.5 m over 4.8 m),
    # chest-high rail facing the centre, a post that hides the deck from the loading lane.
    ("Booth_Deck", -700, 1000, 400, 400, 150, "wall"),
    ("Booth_Ramp", -1139, 1000, 500, 200, 20, "wall", 17.46),
    ("Booth_Rail", -520, 1000, 40, 300, 150 + 100, "cover"),
    ("Booth_Post", -700, 700, 120, 120, TALL, "wall"),
    # Yard between the spawn and the centre: standing and crouch cover.
    ("Yard_Crate_1", -1050, 250, 180, 180, MID, "cover"),
    ("Yard_Crate_2", -700, -350, 240, 140, LOW, "cover"),
    ("Yard_Pillar", -1100, -650, 150, 150, TALL, "wall"),
    # Loading lane: pallets in a staggered line.
    ("Lane_Pallet_1", -1200, -1150, 220, 140, LOW, "cover"),
    ("Lane_Pallet_2", -550, -1250, 160, 220, MID, "cover"),
]

# Six starts per team behind the spawn shield (x in [-2000, -1550]), each facing its nearest exit.
SPAWNS = [(-1800, -1100), (-1800, -400), (-1800, 400), (-1800, 1100), (-1700, -750), (-1700, 750)]
EXITS = [(-1500, -1000), (-1500, 0), (-1500, 1000)]


def facing_exit(x, y):
    ex, ey = min(EXITS, key=lambda e: (e[0] - x) ** 2 + (e[1] - y) ** 2)
    return math.degrees(math.atan2(ey - y, ex - x))


def rotate(entry):
    """The other team's copy: 180 degrees around the centre. Axis-aligned sizes are unchanged; a ramp's slope flips."""
    label, x, y, sx, sy, h, mat = entry[:7]
    pitch = entry[7] if len(entry) > 7 else 0.0
    base = entry[8] if len(entry) > 8 else 0.0
    return (label, -x, -y, sx, sy, h, mat, -pitch, base)


def load(path):
    obj = unreal.load_object(None, path)
    if obj is None:
        raise RuntimeError("missing asset " + path)
    return obj


def spawn(actors, cls, location, rotation=None):
    actor = actors.spawn_actor_from_class(cls, location, rotation or unreal.Rotator(0, 0, 0))
    if actor is None:
        raise RuntimeError("could not spawn " + str(cls))
    return actor


def add_box(actors, cube, entry, team):
    label, x, y, sx, sy, h, mat = entry[:7]
    pitch = entry[7] if len(entry) > 7 else 0.0
    base = entry[8] if len(entry) > 8 else 0.0
    material = MAT[team if mat == "team" else mat]
    if h < 0:  # floor slab: top at z = 0
        z, height = h / 2.0, -h
    elif pitch:  # ramp: low edge on the floor, high edge at length * sin(pitch)
        z, height = abs(math.sin(math.radians(pitch))) * sx / 2.0, h
    else:
        z, height = base + h / 2.0, h
    actor = spawn(actors, unreal.StaticMeshActor, unreal.Vector(x, y, z), unreal.Rotator(0, pitch, 0))  # (roll, pitch, yaw)
    comp = actor.static_mesh_component
    comp.set_static_mesh(cube)
    comp.set_material(0, load(material))
    actor.set_actor_scale3d(unreal.Vector(sx / 100.0, sy / 100.0, height / 100.0))
    actor.set_actor_label(("%s_%s" % (label, team.capitalize())) if team else label)
    actor.set_folder_path("Geometry")
    return actor


def build():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        unreal.EditorAssetLibrary.delete_asset(MAP_PATH)
    if not levels.new_level(MAP_PATH):
        raise RuntimeError("new_level failed for " + MAP_PATH)
    cube = load(CUBE)

    for entry in SHARED:
        add_box(actors, cube, entry, "")
    for entry in TEAM_SIDE:
        add_box(actors, cube, entry, "red")
        add_box(actors, cube, rotate(entry), "blue")

    # Team starts: RED faces +x, BLUE (rotated copy) faces -x.
    for i, (x, y) in enumerate(SPAWNS):
        yaw = facing_exit(x, y)
        for team, px, py, yaw in (("RED", x, y, yaw), ("BLUE", -x, -y, yaw + 180.0)):
            start = spawn(actors, unreal.PlayerStart, unreal.Vector(px, py, 100), unreal.Rotator(0, 0, yaw))
            start.set_editor_property("tags", [team])
            start.set_actor_label("PlayerStart_%s_%d" % (team, i + 1))
            start.set_folder_path("Spawns")

    # Gameplay actors the match needs (same ones as the pilot map).
    for path, label in ((MATCH_RULES, "MatchRules"), (BOT_DIRECTOR, "BotDirector")):
        actor = spawn(actors, unreal.load_class(None, path), unreal.Vector(0, 0, 600))
        actor.set_actor_label(label)
        actor.set_folder_path("Gameplay")

    # Lighting: all movable (the project disables static lighting; Lumen GI).
    sun = spawn(actors, unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(0, -48, 35))
    sun.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("intensity", 8.0)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sky = spawn(actors, unreal.SkyLight, unreal.Vector(0, 0, 800))
    sky.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property("real_time_capture", True)
    atmosphere = spawn(actors, unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    fog = spawn(actors, unreal.ExponentialHeightFog, unreal.Vector(0, 0, -100))
    fog.get_editor_property("component").set_editor_property("fog_density", 0.01)
    for a in (sun, sky, atmosphere, fog):
        a.set_folder_path("Lighting")

    # Bot navigation: bounds over the play area; the navmesh is built at load time (no baked data to keep in sync).
    nav_bounds = spawn(actors, unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 300))
    nav_bounds.set_actor_scale3d(unreal.Vector((HALF_X + 200) / 100.0, (HALF_Y + 200) / 100.0, 6.0))
    nav_bounds.set_folder_path("Navigation")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("kill_z", -1000.0)
    unreal.NavigationSystemV1.get_navigation_system(world)


def finish():
    """After the editor has created the navmesh actor for the new bounds (a few frames later): make it build at load
    time, then save. Returns True when done."""
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    navmeshes = [a for a in actors.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh)]
    if not navmeshes:
        return False
    for navmesh in navmeshes:
        navmesh.set_editor_property("runtime_generation", unreal.RuntimeGenerationType.DYNAMIC)
        navmesh.set_folder_path("Navigation")
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level():
        return False  # the editor may still be busy with the new navmesh: try again next frame
    unreal.log("RIXE mapgen: %s saved (%d boxes, %d starts, %d navmesh)" % (
        MAP_PATH, len(SHARED) + 2 * len(TEAM_SIDE), 2 * len(SPAWNS), len(navmeshes)))
    return True


_state = {"ticks": 0, "handle": None}


def _tick(delta):
    _state["ticks"] += 1
    done = False
    try:
        done = finish()
        if not done and _state["ticks"] > 2000:
            unreal.log_error("RIXE mapgen: no navmesh or no save after 2000 frames; map not saved")
            done = True
    except Exception as e:  # noqa: BLE001 - report and stop
        unreal.log_error("RIXE mapgen: " + str(e))
        done = True
    if done:
        unreal.unregister_slate_post_tick_callback(_state["handle"])
        if "--quit" in sys.argv:
            unreal.SystemLibrary.quit_editor()


build()
_state["handle"] = unreal.register_slate_post_tick_callback(_tick)

"""RIXE - generator of the team deathmatch map Lvl_RixeDepot (owner requests of 11 Dec 2026).

Run on the checked-in level in an isolated checkout of the project after Tools/rixe_hall_import.py:
    UnrealEditor fps.uproject -ExecCmds="py <path without spaces>/rixe_mapgen.py" -RenderOffscreen -nosplash
Wait for the mapgen saved message. Unreal unlocks navigation after the level has loaded.
The level supplies the collision, navigation, spawn points, team markers and rule actors. Refresh only the hall
and its lights. The layout below describes the original collision and is checked by Tools/test_depot_hall.py.
Gameplay and looks are separate. The boxes below (SHARED, TEAM_SIDE) are the only collision: they block players, bots,
shots and navigation, and are hidden. The railway hall (SHARED_SKIN, TEAM_SKIN) is drawn over the same envelopes without
any collision, so a graphics change can never move a cover or open a sightline. Only the team-coloured marks stay visible.

Design (spec section 3 "Cartes de lancement"): an original small, fast, close-range map, 40 x 30 m play area.
- Point symmetry around the centre: (x, y) for red is (-x, -y) for blue, so both teams get the same map.
- Each spawn is closed by a brick wall with three 4 m exits (team-coloured band on top), every start faces its
  nearest exit, so no lane looks straight into a spawn (spawn-kill risk).
- Theme: a railway hall at the end of the afternoon (brick walls, green steel, glazed roof, orange gantry). Centre: two
  offset locomotives forming an S-shaped passage that cuts every spawn-to-spawn sightline. Each team has a raised,
  roofed platform (1.5 m, one ramp) that overlooks the centre but is exposed to the yard and the far side, so it can
  always be taken back. The opposite side is a loading lane of pallets. Longest open sightline is about 20 m.
- 6 PlayerStarts per team tagged RED / BLUE (what BP_ShooterGameMode and BP_RixeBotDirector look for), each with
  free floor around it because bots spawn up to 1.8 m from a start.
Units: centimetres, Unreal axes (X forward for red, Y right, Z up).
"""
import math
import time

import unreal

MAP_PATH = "/Game/Rixe/Maps/Lvl_RixeDepot"
MAT_DIR = "/Game/Rixe/Maps/Depot"
HALL = MAT_DIR + "/Hall/"
CUBE = "/Engine/BasicShapes/Cube.Cube"              # 100 cm, pivot at its centre
SPHERE = "/Engine/BasicShapes/Sphere.Sphere"          # 100 cm diameter, pivot at its centre
CYLINDER = "/Engine/BasicShapes/Cylinder.Cylinder"  # 100 cm diameter and height, pivot at its centre

HALF_X, HALF_Y = 2000.0, 1500.0
WALL_H = 500.0
LOW = 110.0   # crouch cover
MID = 160.0   # standing cover
TALL = 300.0  # blocks sight and jumps

# ---------------------------------------------------------------------------------------------------------------
# Layout helpers. A part is a dict: label, centre x/y, base z (bottom), size x/y/z, material, pitch, yaw, mesh.
# Pitched parts are ramps: their low edge rests at the base z. "team" parts are drawn in red / blue, the others are hidden.


def part(label, x, y, sx, sy, sz, mat="", z=0.0, pitch=0.0, yaw=0.0, mesh=CUBE):
    return {"label": label, "x": x, "y": y, "z": z, "sx": sx, "sy": sy, "sz": sz, "mat": mat,
            "pitch": pitch, "yaw": yaw, "mesh": mesh}


def skin(name, x, y, z=0.0, yaw=0.0):
    """Placed copy of SM_Hall_<name> (origins are described in Tools/rixe_hall_models.py)."""
    return {"label": name, "x": x, "y": y, "z": z, "yaw": yaw}


def container(label, x, y):
    """6 x 2.44 x 2.6 m container along x: body, ribs on both long sides, corner posts, end doors with bars."""
    parts = [part(label, x, y, 600, 244, 259)]
    for i in range(11):
        rx = x - 250 + i * 50
        for side in (-1, 1):
            parts.append(part(label + "_Rib", rx, y + side * 125, 10, 8, 245, z=7))
    for cx in (-1, 1):
        for cy in (-1, 1):
            parts.append(part(label + "_Post", x + cx * 293, y + cy * 115, 16, 16, 262))
        for by in (-70, -25, 25, 70):
            parts.append(part(label + "_Bar", x + cx * 302, y + by, 5, 5, 240, z=10, mesh=CYLINDER))
    parts.append(part(label + "_Roof", x, y, 604, 248, 6, z=259))
    return parts


def crate(label, x, y, size, height):
    """Wooden crate with darker rims top and bottom."""
    return [part(label, x, y, size, size, height),
            part(label + "_RimLow", x, y, size + 6, size + 6, 12),
            part(label + "_RimTop", x, y, size + 6, size + 6, 12, z=height - 12)]


def pallet_load(label, x, y, sx, sy, height):
    """Shrink-wrapped load on a slatted pallet."""
    parts = [part(label + "_Pallet", x, y, sx, sy, 14)]
    for i in range(3):
        parts.append(part(label + "_Slat", x, y - sy / 2 + 10 + i * (sy - 20) / 2, sx + 4, 10, 4, z=14))
    parts.append(part(label, x, y, sx - 12, sy - 12, height - 18, z=18))
    return parts


def lamp(label, x, y, arm_dir):
    """4.5 m lamp post with an arm pointing +y (arm_dir = 1) or -y (-1); returns parts and the light position."""
    parts = [part(label + "_Pole", x, y, 18, 18, 450, mesh=CYLINDER),
             part(label + "_Arm", x, y + arm_dir * 60, 10, 120, 10, z=440),
             part(label + "_Head", x, y + arm_dir * 115, 40, 60, 12, z=430)]
    return parts, (x, y + arm_dir * 115, 410)


def barrel(label, x, y):
    return [part(label, x, y, 60, 60, 90, mesh=CYLINDER),
            part(label + "_Hoop", x, y, 63, 63, 5, z=60, mesh=CYLINDER)]


# ---------------------------------------------------------------------------------------------------------------
# Layout. SHARED parts must be point-symmetric themselves; TEAM_SIDE parts are written for red and rotated
# 180 degrees for blue.

SHARED = [
    part("Floor", 0, 0, 2 * HALF_X + 200, 2 * HALF_Y + 200, 40, z=-40),
    part("Wall_South", 0, -HALF_Y - 50, 2 * HALF_X + 200, 100, WALL_H),
    part("Wall_North", 0, HALF_Y + 50, 2 * HALF_X + 200, 100, WALL_H),
    part("Wall_South_Cap", 0, -HALF_Y - 50, 2 * HALF_X + 220, 120, 12, z=WALL_H),
    part("Wall_North_Cap", 0, HALF_Y + 50, 2 * HALF_X + 220, 120, 12, z=WALL_H),
    part("Mark_Centre", 0, 0, 12, 2 * HALF_Y, 1),
]
SHARED += crate("Centre_Crate_N", 0, 1050, 200, MID)
SHARED += crate("Centre_Crate_S", 0, -1050, 200, MID)

TEAM_SIDE = [
    part("Wall_Back", -HALF_X - 50, 0, 100, 2 * HALF_Y + 200, WALL_H),
    part("Wall_Back_Cap", -HALF_X - 50, 0, 120, 2 * HALF_Y + 220, 12, z=WALL_H),
    part("Lane_Asphalt", -900, -1200, 1300, 560, 1),
    part("Lane_Line", -900, -915, 1300, 10, 2),
    # Spawn floor line (where the spawn area ends).
    part("Spawn_Line", -1430, 0, 10, 2 * HALF_Y, 2, "team"),
    # Booth: deck, ramp, rail, roof on four columns, pillar beside it.
    part("Booth_Deck", -700, 1000, 400, 400, 150),
    part("Booth_Edge", -700, 1000, 410, 410, 8, z=150),
    part("Booth_Ramp", -1139, 1000, 500, 200, 20, pitch=17.46),
    part("Booth_Rail", -520, 1000, 40, 300, 250),
    part("Booth_Post", -700, 700, 120, 120, TALL),
    part("Booth_Roof", -700, 1000, 460, 460, 15, z=420),
]
for px in (-885, -515):
    for py in (815, 1185):
        TEAM_SIDE.append(part("Booth_Column", px, py, 14, 14, 270, z=150))

# Spawn shield: concrete with a steel cap and the team band, three 4 m exits (y = -1000, 0, +1000).
for name, y, length in (("A", -1350, 300), ("B", -500, 600), ("C", 500, 600), ("D", 1350, 300)):
    TEAM_SIDE += [
        part("Spawn_Shield_" + name, -1500, y, 100, length, TALL),
        part("Spawn_Band_" + name, -1500, y, 106, length, 40, "team", z=TALL - 60),
        part("Spawn_Cap_" + name, -1500, y, 112, length + 8, 10, z=TALL),
    ]

# The other team's container is offset the other way: an S-shaped passage.
TEAM_SIDE += container("Container", -150, 280)
# Yard between the spawn and the centre.
TEAM_SIDE += crate("Yard_Crate_1", -1050, 250, 180, MID)
TEAM_SIDE += crate("Yard_Crate_2", -700, -350, 140, LOW)
TEAM_SIDE.append(part("Yard_Crate_2b", -700, -280, 100, 80, LOW))
TEAM_SIDE += [part("Yard_Pillar", -1100, -650, 150, 150, TALL),
              part("Yard_Pillar_Band", -1100, -650, 156, 156, 40),
              part("Yard_Pillar_Band2", -1100, -650, 156, 156, 12, z=40)]
# Loading lane loads.
TEAM_SIDE += pallet_load("Lane_Load_1", -1200, -1150, 220, 140, LOW)
TEAM_SIDE += pallet_load("Lane_Load_2", -550, -1250, 160, 220, MID)
# Barrels in the spawn corners (clear of the starts' 1.8 m bot radius).
TEAM_SIDE += barrel("Barrel_1", -1940, -1430) + barrel("Barrel_2", -1870, -1440)
TEAM_SIDE += barrel("Barrel_3", -1940, 1430)
# Buttresses along the long walls.
for bx in (-1700, -1200, -700, -250):
    TEAM_SIDE.append(part("Buttress_S", bx, -HALF_Y + 20, 60, 40, WALL_H))
    TEAM_SIDE.append(part("Buttress_N", bx, HALF_Y - 20, 60, 40, WALL_H))
# Keep the original off-map collision as well, hidden behind the new skyline.
TEAM_SIDE += [
    part("Far_Warehouse", -900, -2500, 2600, 1400, 1100),
    part("Far_Warehouse_Roof", -900, -2500, 2660, 1460, 30, z=1100),
    part("Far_Crane_Leg_1", -2700, 900, 60, 60, 1500),
    part("Far_Crane_Leg_2", -2700, -900, 60, 60, 1500),
    part("Far_Crane_Beam", -2700, 0, 80, 2400, 90, z=1500),
    part("Far_Crane_Cab", -2700, 300, 160, 160, 140, z=1360),
]

LAMPS = []
for label, x, y, arm in (("Lamp_1", -1300, -1440, 1), ("Lamp_2", -300, 1440, -1)):
    lamp_parts, light = lamp(label, x, y, arm)
    TEAM_SIDE += lamp_parts
    LAMPS.append(light)

# ---------------------------------------------------------------------------------------------------------------
# The railway hall, drawn over the boxes above. Same rule: shared, or written for red and rotated for blue.

SHARED_SKIN = [skin("Floor", 0, 0), skin("Crane", 0, 0), skin("Roof500", 0, 0),
               skin("Crate200", 0, 1050), skin("Crate200", 0, -1050)]
TEAM_SKIN = [
    skin("Arcade", -HALF_X, 0), skin("Town", -HALF_X, 0), skin("Wall500", 0, HALF_Y),
    skin("Engine", -150, 280), skin("Crate180", -1050, 250), skin("Crate140", -700, -350), skin("Cabinet", -700, -280),
    skin("Pier150", -1100, -650), skin("Pier120", -700, 700),
    skin("Booth", -700, 1000), skin("Parapet", -520, 1000), skin("Shelter", -700, 1000),
    skin("Ramp", -1139, 1000, 250 * math.sin(math.radians(17.46))),
    skin("Shield300", -1500, -1350), skin("Shield600", -1500, -500), skin("Shield600", -1500, 500),
    skin("Shield300", -1500, 1350),
    skin("Load220", -1200, -1150), skin("Load160", -550, -1250),
    skin("BarrelGreen", -1940, -1430), skin("BarrelOrange", -1870, -1440), skin("BarrelGreen", -1940, 1430),
    skin("StreetLamp", -1300, -1440), skin("StreetLamp", -300, 1440, yaw=180),
]
# Long walls: one window bay between two columns, one roof bay between two trusses.
for x0, x1 in ((-2000, -1700), (-1700, -1200), (-1200, -700), (-700, -250)):
    bay = "%d" % (x1 - x0)
    TEAM_SKIN += [skin("Wall" + bay, (x0 + x1) / 2, HALF_Y), skin("Wall" + bay, (x0 + x1) / 2, -HALF_Y, yaw=180),
                  skin("Roof" + bay, (x0 + x1) / 2, 0), skin("Truss", x1, 0)]
    if x1 != -250:  # the gantry legs stand there
        TEAM_SKIN += [skin("Column", x1, HALF_Y - 20), skin("Column", x1, -HALF_Y + 20, yaw=180)]
TEAM_SKIN += [skin("Track", x, 280) for x in (-720, -240, 240, 720)]
TEAM_SKIN += [skin("Drain", -1300 + 200 * i, -915) for i in range(7)]
# Plank canopies with their hanging lamps, on the bays without a lamp post.
for x, side in ((-950, -1), (-1450, 1)):
    TEAM_SKIN.append(skin("Canopy", x, side * HALF_Y, yaw=0 if side > 0 else 180))
    TEAM_SKIN += [skin("Pendant", x + dx, side * (HALF_Y - 190), 430) for dx in (-185, 0, 185)]
    LAMPS.append((x, side * (HALF_Y - 190), 350))
TEAM_SKIN.append(skin("Pendant", -700, 1000, 412))
LAMPS.append((-700, 1000, 335))

# Six starts per team behind the spawn shield (x in [-2000, -1550]), each facing its nearest exit.
SPAWNS = [(-1800, -1100), (-1800, -400), (-1800, 400), (-1800, 1100), (-1700, -750), (-1700, 750)]
EXITS = [(-1500, -1000), (-1500, 0), (-1500, 1000)]


def facing_exit(x, y):
    ex, ey = min(EXITS, key=lambda e: (e[0] - x) ** 2 + (e[1] - y) ** 2)
    return math.degrees(math.atan2(ey - y, ex - x))


def rotate(p):
    """The other team's copy: 180 degrees around the centre (a ramp keeps its pitch, its yaw turns)."""
    q = dict(p)
    q["x"], q["y"], q["yaw"] = -p["x"], -p["y"], p["yaw"] + 180.0
    return q


# ---------------------------------------------------------------------------------------------------------------

def load(path):
    obj = unreal.load_object(None, path if "." in path else path + "." + path.rsplit("/", 1)[-1])
    if obj is None:
        raise RuntimeError("missing asset " + path)
    return obj


def spawn(actors, cls, location, rotation=None):
    actor = actors.spawn_actor_from_class(cls, location, rotation or unreal.Rotator(0, 0, 0))
    if actor is None:
        raise RuntimeError("could not spawn " + str(cls))
    return actor


# Flat on the ground or far behind the walls: their shadow is never seen, and on such large pieces it overflows the
# virtual shadow map queue.
NO_SHADOW = {"Floor", "Track", "Drain", "Town"}


def add_skin(actors, p):
    actor = spawn(actors, unreal.StaticMeshActor, unreal.Vector(p["x"], p["y"], p["z"]), unreal.Rotator(0, 0, p["yaw"]))
    comp = actor.static_mesh_component
    comp.set_static_mesh(load(HALL + "SM_Hall_" + p["label"]))
    comp.set_editor_property("can_ever_affect_navigation", False)
    comp.set_editor_property("cast_shadow", p["label"] not in NO_SHADOW)
    actor.set_editor_property("tags", ["DepotVisual"])
    comp.set_collision_profile_name("NoCollision")
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    actor.set_actor_enable_collision(False)
    actor.set_actor_label("Hall_" + p["label"])
    actor.set_folder_path("Hall")
    return actor


def add_sky(actors):
    """Painted clouds over the physical sky, on a 1 km sphere."""
    actor = spawn(actors, unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
    comp = actor.static_mesh_component
    comp.set_static_mesh(load(SPHERE))
    comp.set_material(0, load(HALL + "M_HallSky"))
    for name in ("cast_shadow", "can_ever_affect_navigation", "affect_distance_field_lighting", "visible_in_ray_tracing"):
        comp.set_editor_property(name, False)
    actor.set_actor_scale3d(unreal.Vector(2000, 2000, 2000))
    actor.set_editor_property("tags", ["DepotVisual"])
    comp.set_collision_profile_name("NoCollision")
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    actor.set_actor_enable_collision(False)
    actor.set_actor_label("Hall_Sky")
    actor.set_folder_path("Lighting")


def add_light(actors, x, y, z):
    light = spawn(actors, unreal.PointLight, unreal.Vector(x, y, z))
    comp = light.point_light_component
    comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    comp.set_editor_property("intensity", 75.0)
    comp.set_editor_property("attenuation_radius", 435.0)
    comp.set_editor_property("light_color", unreal.Color(r=255, g=205, b=150, a=255))  # warm white
    comp.set_editor_property("cast_shadows", False)
    light.set_folder_path("Lighting")


def check_model(label):
    """Fail before replacing the map if a level, a slot, or a quality override is missing."""
    mesh = load(HALL + "SM_Hall_" + label)
    if mesh.get_num_lods() != 3 or min(mesh.get_num_triangles(i) for i in range(3)) <= 0:
        raise RuntimeError("invalid LODs on " + label)
    q = unreal.PerQualityLevels
    lods, default = mesh.get_min_lod_for_quality_levels()
    actual = [lods.get(level, default) for level in (q.LOW, q.MEDIUM, q.HIGH, q.EPIC, q.CINEMATIC)]
    if actual != [2, 2, 1, 0, 0]:
        raise RuntimeError("incorrect quality mapping on %s: %s" % (label, actual))
    tools = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for lod in range(3):
        for index in range(mesh.get_num_sections(lod)):
            slot = tools.get_lod_material_slot(mesh, lod, index)
            if slot < 0 or mesh.get_material(slot) is None:
                raise RuntimeError("empty material on %s LOD %d" % (label, lod))
    if label in ("Engine", "Floor", "Crane", "Ramp"):
        b = mesh.get_bounding_box()
        target = {"Engine": 609, "Floor": 4200, "Crane": 640, "Ramp": 482}[label]
        if abs(b.max.x - b.min.x - target) > 5:
            raise RuntimeError("unexpected scale or axes on " + label)


def build():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for label in sorted({part["label"] for part in SHARED_SKIN + TEAM_SKIN}):
        check_model(label)
    load(HALL + "M_HallSky")
    if not levels.load_level(MAP_PATH):
        raise RuntimeError("Depot gameplay level missing")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

    def find(cls):
        return unreal.GameplayStatics.get_all_actors_of_class(world, cls)

    geometry = [a for a in find(unreal.StaticMeshActor) if str(a.get_folder_path()).startswith("Geometry/")]
    starts = find(unreal.PlayerStart)
    nav = find(unreal.RecastNavMesh)
    unreal.log("RIXE mapgen: source %d parts, %d starts, %d navmesh" % (len(geometry), len(starts), len(nav)))
    if len(geometry) != len(SHARED) + 2 * len(TEAM_SIDE) or len(starts) != 2 * len(SPAWNS) or not nav:
        raise RuntimeError("unexpected Depot gameplay layout")
    # Keep every original primitive, transform, collision channel and navigation setting intact.
    for actor in geometry:
        comp = actor.static_mesh_component
        if not actor.get_actor_label().startswith(("Spawn_Band_", "Spawn_Line_")):
            comp.modify()
            comp.set_visibility(False)
            comp.set_editor_property("cast_shadow", False)
    for actor in find(unreal.StaticMeshActor):
        if actor.actor_has_tag("DepotVisual"):
            actors.destroy_actor(actor)
    for light in find(unreal.PointLight):
        if str(light.get_folder_path()) == "Lighting":
            actors.destroy_actor(light)
    for p in SHARED_SKIN:
        add_skin(actors, p)
    for p in TEAM_SKIN:
        add_skin(actors, p)
        add_skin(actors, rotate(p))
    add_sky(actors)
    for (x, y, z) in LAMPS:
        add_light(actors, x, y, z)
        add_light(actors, -x, -y, z)

    sun, = find(unreal.DirectionalLight)
    sky, = find(unreal.SkyLight)
    fog, = find(unreal.ExponentialHeightFog)
    sun.set_actor_rotation(unreal.Rotator(0, -36, 155), False)
    sun.light_component.set_editor_property("light_color", unreal.Color(r=255, g=231, b=207, a=255))
    sky.light_component.set_editor_property("intensity", 2.15)
    sky.light_component.set_editor_property("light_color", unreal.Color(r=201, g=226, b=255, a=255))
    fog_comp = fog.get_editor_property("component")
    fog_comp.set_editor_property("fog_density", 0.012)
    # Measured on a GTX 1070, High: volumetric fog alone cost 1.85 ms here for a barely visible haze.
    fog_comp.set_editor_property("enable_volumetric_fog", False)
    visuals = [a for a in find(unreal.StaticMeshActor) if a.actor_has_tag("DepotVisual")]
    expected = len(SHARED_SKIN) + 2 * len(TEAM_SKIN) + 1
    solid = [a.get_actor_label() for a in visuals
             if a.static_mesh_component.get_collision_enabled() != unreal.CollisionEnabled.NO_COLLISION]
    markers = [a.get_actor_label() for a in geometry if a.static_mesh_component.is_visible()]
    unreal.log("RIXE mapgen: %d visuals, %d solid, %d markers" % (len(visuals), len(solid), len(markers)))
    if len(visuals) != expected or solid:
        raise RuntimeError("expected %d visuals, found %d, solid %s" % (expected, len(visuals), solid[:4]))
    if len(markers) != 10:
        raise RuntimeError("expected eight spawn bands and two team lines, got %s" % markers[:12])
    # UE 5.8 holds the navigation build lock during asynchronous map loading.
    # A Recast actor can exist with no paths, leaving both teams stuck at spawn.
    deadline = time.monotonic() + 120.0

    def finish(_delta):
        current = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        if current != world or time.monotonic() >= deadline:
            unreal.unregister_slate_post_tick_callback(handle)
            raise RuntimeError("Depot world changed or navigation timed out, map not saved")
        if unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):
            return
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.execute_console_command(world, "RebuildNavigation")
        for start in starts:
            path = unreal.NavigationSystemV1.find_path_to_location_synchronously(
                world, start.get_actor_location(), unreal.Vector(0, 0, 20))
            if not path or not path.is_valid() or path.is_partial():
                raise RuntimeError("No complete path to Depot centre from " + start.get_actor_label())
        if not levels.save_current_level():
            raise RuntimeError("could not save Depot")
        unreal.log("RIXE mapgen: %s saved (%d parts, %d starts, %d lamps, %d navmesh)" % (
            MAP_PATH, len(geometry), len(starts), len(LAMPS) * 2, len(nav)))

    handle = unreal.register_slate_post_tick_callback(finish)


build()

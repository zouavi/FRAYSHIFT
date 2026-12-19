"""Estuaire. Run in a fresh full editor with py D:/RixeEstuaire/Tools/rixe_estuaire.py.
Original layout for RIXE. Editor helpers adapted from rixe_mapgen.py at 3a2eeb6.
Engine basic shapes, project surface material and existing match Blueprints only.
"""
import math

try:
    import unreal
except ImportError:
    unreal = None

MAP_PATH = "/Game/Rixe/Maps/Lvl_RixeEstuaire"
MAT_DIR = "/Game/Rixe/Maps/Estuaire"
PARENT_MATERIAL = "/Game/Rixe/Materials/M_RixeSurface.M_RixeSurface"
CUBE = "/Engine/BasicShapes/Cube.Cube"              # 100 cm, pivot at its centre
CYLINDER = "/Engine/BasicShapes/Cylinder.Cylinder"  # 100 cm diameter and height, pivot at its centre
MATCH_RULES = "/Game/Rixe/Blueprints/BP_RixeMatchRules.BP_RixeMatchRules_C"
BOT_DIRECTOR = "/Game/Rixe/Blueprints/BP_RixeBotDirector.BP_RixeBotDirector_C"


HALF_X, HALF_Y = 3200, 2200
PALETTE = {
    "salt": ((0.43, 0.42, 0.35), 0.84, 0, 0),
    "wet": ((0.14, 0.19, 0.21), 0.28, 0, 0),
    "iron": ((0.11, 0.15, 0.18), 0.42, 0.45, 0),
    "teal": ((0.024, 0.39, 0.34), 0.31, 0.35, 0),
    "brass": ((0.72, 0.35, 0.06), 0.32, 0.55, 0),
    "red": ((0.68, 0.07, 0.04), 0.56, 0, 0),
    "blue": ((0.04, 0.17, 0.74), 0.56, 0, 0),
}
SPAWNS = [(team, side * 2800, y, 90 if y > 0 else -90)
          for side, team in ((-1, "RED"), (1, "BLUE"))
          for y in (-1000, -600, -200, 200, 600, 1000)]


def part(label, x, y, sx, sy, sz, mat, z=0.0, pitch=0.0, yaw=0.0, mesh=CUBE):
    return {"label": label, "x": x, "y": y, "z": z, "sx": sx, "sy": sy, "sz": sz, "mat": mat,
            "pitch": pitch, "yaw": yaw, "mesh": mesh}



def layout():
    # Centimetres. X runs between teams. The sea lies to the south (+Y).
    parts = []

    def box(*args, **kwargs):
        parts.append(part(*args, **kwargs))

    box("Hall_Floor", 0, -650, 6400, 3100, 80, "salt", -80)
    box("Quay_Floor", 0, 1550, 6400, 1300, 80, "wet", -80)
    box("Gallery_Back", 0, -2220, 6480, 40, 1050, "iron")
    box("Quay_Parapet", 0, 2220, 6480, 40, 125, "salt")
    box("Atlantic_Surface", 0, 52500, 160000, 100500, 40, "wet", -240)
    box("Quay_Stop", 0, 2230, 6480, 30, 900, "salt", 125)
    box("Quay_Cap", 0, 2196, 6400, 8, 12, "brass", 110)
    for z in (25, 52, 76):
        box("Quay_Tide", 0, 2199, 6400, 2, 4, "wet", z)
    for side in (-1, 1):
        box("Lock_Gate", side*780, 2390, 1100, 100, 540, "teal", -185, yaw=side*13)
        box("Lock_Tower", side*1400, 2560, 240, 350, 850, "salt", -250)
        box("Lock_Cap", side*1400, 2560, 270, 380, 35, "iron", 600)
    box("Hall_SeaWall", 0, 900, 3300, 80, 670, "salt")
    box("Gallery_Deck", 0, -1850, 1800, 700, 300, "iron")
    box("Gallery_Bridge", 0, -1240, 1200, 520, 300, "iron")
    box("Gallery_Rail", 0, -995, 1200, 12, 9, "brass", 386)
    box("Gallery_Bend", 0, -1980, 400, 440, 400, "iron", 300)
    box("Gallery_Canopy", 0, -1850, 3800, 700, 50, "iron", 700)
    box("Hall_Roof", 0, -300, 3900, 2400, 60, "salt", 1100)
    for x in range(-1600, 1601, 400):
        box("Hall_Mullion", x, 900, 36, 80, 430, "iron", 670)
    for side, team in ((-1, "red"), (1, "blue")):
        box("Spawn_End", side*3220, 0, 40, 4400, 750, "salt")
        box("Spawn_Shield", side*2400, 0, 80, 2720, 720, team)
        box("Gallery_Screen", side*1225, -1450, 1250, 100, 700, "iron")
        # The upper face endpoints meet floor and deck exactly after rotation.
        theta = math.atan2(300, 900)
        box("Gallery_Ramp", side*(1350-20*math.sin(theta)), -1850,
            math.hypot(900, 300), 700, 40, "iron", -20*math.cos(theta),
            math.degrees(theta), 180 if side > 0 else 0)
        box("Hall_Pier", side*1150, -240, 280, 350, 1100, "salt")
        box("Hall_Pump", side*780, 410, 240, 230, 120, "teal")
        box("Quay_Winch", side*1020, 1600, 400, 300, 310, "iron")
    box("Turbine_Base", 0, 0, 790, 790, 120, "iron", mesh=CYLINDER)
    box("Turbine_Casing", 0, 0, 690, 690, 480, "teal", 120, mesh=CYLINDER)
    box("Turbine_Crown", 0, 0, 740, 740, 45, "brass", 600, mesh=CYLINDER)
    box("Turbine_Axle", 0, 0, 270, 270, 455, "iron", 645, mesh=CYLINDER)
    for z in (135, 495):
        box("Turbine_Band", 0, 0, 715, 715, 24, "iron", z, mesh=CYLINDER)
    for i in range(16):
        a = i*math.pi/8
        box("Turbine_Rib", 349*math.cos(a), 349*math.sin(a), 32, 26, 336,
            "teal", 159, yaw=math.degrees(a))
    for side in (-1, 1):
        box("Gallery_Sas", side*710, -1850, 90, 700, 100, "brass", 600)
        box("Hall_Baffle", side*1410, 520, 480, 90, 660, "salt")
        box("Hall_Clerestory", side*1000, 900, 2000, 50, 24, "iron", 920)
    for x in range(-1800, 1801, 600):
        box("Hall_Truss", x, -300, 40, 2400, 85, "iron", 1015)
    parts.extend(hall_details())
    return parts


def hall_details():
    # Original Estuaire fittings, using only existing primitives and materials.
    parts = [
        part("Gallery_Kick", 0, -995, 1200, 24, 16, "iron", 300),
        part("Gallery_Mid", 0, -995, 1200, 7, 5, "iron", 347),
        part("Hall_Sill", 0, 900, 3300, 104, 22, "iron", 651),
        part("Hall_Louvre", 0, 900, 3300, 120, 11, "iron", 795),
        part("Turbine_Collar", 0, 0, 435, 435, 38, "iron", 645, mesh=CYLINDER),
        part("Turbine_Seal", 0, 0, 325, 325, 18, "brass", 683, mesh=CYLINDER),
    ]
    for x in range(-590, 591, 236):
        parts.append(part("Gallery_Post", x, -995, 9, 9, 70, "iron", 316))
    for side in (-1, 1):
        parts.extend([
            part("Hall_Dado", side*822, 856, 1640, 10, 112, "wet", 0),
            part("Hall_Inlay", side*822, 855, 1640, 12, 7, "brass", 112),
            part("Hall_PumpCap", side*780, 410, 242, 232, 10, "iron", 120),
            part("Hall_PumpMotor", side*780, 410, 156, 156, 54, "teal", 130, mesh=CYLINDER),
            part("Hall_PumpRing", side*780, 410, 166, 166, 9, "brass", 184, mesh=CYLINDER),
            part("Hall_PumpHub", side*780, 410, 96, 96, 24, "iron", 193, mesh=CYLINDER),
            part("Hall_PierFoot", side*1150, -240, 284, 354, 114, "wet"),
            part("Hall_PierTrim", side*1150, -240, 286, 356, 7, "brass", 114),
        ])
    return parts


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


def make_materials():
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mel = unreal.MaterialEditingLibrary
    parent = load(PARENT_MATERIAL)
    out = {}
    for name, (colour, rough, metal, emissive) in PALETTE.items():
        asset_name = "MI_Estuaire_" + "".join(w.capitalize() for w in name.split("_"))
        path = MAT_DIR + "/" + asset_name
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            mi = load(path + "." + asset_name)
        else:
            mi = tools.create_asset(asset_name, MAT_DIR, unreal.MaterialInstanceConstant,
                                    unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, parent)
        c = unreal.LinearColor(colour[0], colour[1], colour[2], 1.0)
        mel.set_material_instance_vector_parameter_value(mi, "BaseColor", c)
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", metal)
        mel.set_material_instance_vector_parameter_value(mi, "Emissive", c if emissive else unreal.LinearColor(0, 0, 0, 1))
        mel.set_material_instance_scalar_parameter_value(mi, "EmissiveStrength", emissive)
        mel.update_material_instance(mi)
        unreal.EditorAssetLibrary.save_loaded_asset(mi, False)
        out[name] = mi
    return out


def add_part(actors, meshes, mats, p, team):
    mat = team if p["mat"] == "team" else p["mat"]
    z = p["z"] + p["sz"] / 2.0
    if p["pitch"]:  # ramp: low edge on the base, high edge at length * sin(pitch)
        z = p["z"] + abs(math.sin(math.radians(p["pitch"]))) * p["sx"] / 2.0
    actor = spawn(actors, unreal.StaticMeshActor, unreal.Vector(p["x"], p["y"], z),
                  unreal.Rotator(0, p["pitch"], p["yaw"]))  # (roll, pitch, yaw)
    comp = actor.static_mesh_component
    comp.set_static_mesh(meshes[p["mesh"]])
    comp.set_material(0, mats[mat])
    actor.set_actor_scale3d(unreal.Vector(p["sx"] / 100.0, p["sy"] / 100.0, p["sz"] / 100.0))
    actor.set_actor_label(("%s_%s" % (p["label"], team.capitalize())) if team else p["label"])
    actor.set_folder_path("Geometry/" + p["label"].split("_")[0])
    return actor



DECOR = {"Hall_Dado", "Hall_Inlay", "Hall_PierFoot", "Hall_PierTrim"}


def add_geometry(actors, meshes, mats, parts, offset=0):
    for i, p in enumerate(parts, offset):
        actor = add_part(actors, meshes, mats, p, "")
        actor.set_actor_label(p["label"] + "_" + str(i))
        comp = actor.static_mesh_component
        if p["label"] == "Quay_Stop":
            comp.set_visibility(False)
            comp.set_editor_property("cast_shadow", False)
            comp.set_collision_profile_name("InvisibleWall")
        elif p["label"] in DECOR or p["label"].startswith(("Lock_", "Atlantic_", "Turbine_Rib", "Quay_Tide", "Quay_Cap")):
            comp.set_collision_profile_name("NoCollision")
        else:
            comp.set_collision_profile_name("BlockAll")


def preview_hall():
    """Upgrade the original level in memory only, before running PIE."""
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if world.get_path_name().split(".")[0] != MAP_PATH:
        raise RuntimeError("Open Estuaire first")
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    existing = actors.get_all_level_actors()
    rails = [a for a in existing if a.get_actor_label().startswith("Gallery_Rail_")]
    if len(rails) != 1 or any(a.get_actor_label().startswith("Gallery_Kick_") for a in existing):
        raise RuntimeError("Expected the original Estuaire gallery")
    meshes = {CUBE: load(CUBE), CYLINDER: load(CYLINDER)}
    mats = {}
    for key in PALETTE:
        name = "MI_Estuaire_" + key.capitalize()
        mats[key] = load(MAT_DIR + "/" + name + "." + name)
    rail = next(p for p in layout() if p["label"] == "Gallery_Rail")
    rails[0].set_actor_scale3d(unreal.Vector(rail["sx"]/100, rail["sy"]/100, rail["sz"]/100))
    rails[0].set_actor_location(unreal.Vector(rail["x"], rail["y"], rail["z"]+rail["sz"]/2), False, True)
    details = hall_details()
    add_geometry(actors, meshes, mats, details, len(layout()) - len(details))
    unreal.log("Estuaire hall preview ready")


def build():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH) or not levels.new_level(MAP_PATH):
        raise RuntimeError("Expected a new Estuaire level")
    mats = make_materials()
    meshes = {CUBE: load(CUBE), CYLINDER: load(CYLINDER)}
    parts = layout()
    add_geometry(actors, meshes, mats, parts)
    for i, (team, x, y, yaw) in enumerate(SPAWNS):
        start = spawn(actors, unreal.PlayerStart, unreal.Vector(x, y, 100), unreal.Rotator(0, 0, yaw))
        start.set_editor_property("tags", [team])
        start.set_actor_label("PlayerStart_%s_%d" % (team, i % 6 + 1))
        start.set_folder_path("Spawns")

    # Gameplay actors the match needs (same ones as the pilot map).
    for path, label in ((MATCH_RULES, "MatchRules"), (BOT_DIRECTOR, "BotDirector")):
        actor = spawn(actors, unreal.load_class(None, path), unreal.Vector(0, 0, 600))
        actor.set_actor_label(label)
        actor.set_folder_path("Gameplay")

    # Late-afternoon light: low warm sun, sky light, fixed sky capture. All movable (Lumen GI, no static lighting).
    sun = spawn(actors, unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(0, -35, -75))
    sun.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("intensity", 8.0)
    sun.light_component.set_editor_property("light_color", unreal.Color(r=255, g=232, b=205, a=255))  # warm
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sky = spawn(actors, unreal.SkyLight, unreal.Vector(0, 0, 800))
    sky.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property("real_time_capture", False)
    spawn(actors, unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    # Bot navigation: bounds over the play area; the editor adds the navmesh a few frames later (see finish()).
    nav_bounds = spawn(actors, unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 300))
    nav_bounds.set_actor_scale3d(unreal.Vector((HALF_X + 200) / 100.0, (HALF_Y + 200) / 100.0, 6.0))
    nav_bounds.set_folder_path("Navigation")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("kill_z", -1000.0)
    unreal.NavigationSystemV1.get_navigation_system(world)
    _state["parts"] = len(parts)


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
    unreal.log("Estuaire saved with %d parts" % _state["parts"])
    return True


_state = {"ticks": 0, "handle": None, "parts": 0}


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


if unreal is not None and globals().get("PREVIEW_HALL"):
    preview_hall()
elif unreal is not None:
    build()
    _state["handle"] = unreal.register_slate_post_tick_callback(_tick)

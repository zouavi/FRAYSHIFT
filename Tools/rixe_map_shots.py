"""RIXE - fixed-camera screenshots of the playable maps, one series per graphics preset (issue 293 before/after evidence).

Runs a play session inside the full editor, so runtime art direction and presets are the real ones:
    UnrealEditor fps.uproject -ExecCmds="py <path>/rixe_map_shots.py" -RenderOffscreen -nosplash
        -RIXESHOTS=<output folder> [-RIXEMAPS=arena,depot,range,estuaire] [-RIXEPRESETS=balanced,high] [-RIXECAMS=yard,lane]
Two still mannequins stand in each map, one in the sun and one in the shade, to judge how well a player stands out.
Nothing is saved. Stop the editor once the log shows "RIXE shots: done".
"""
import os

import unreal

# map -> (path, mannequins (x, y, z, yaw), cameras: name -> (eye position, point looked at))
MAPS = {
    "arena": ("/Game/Variant_Shooter/Lvl_ArenaShooter", ((-650, 450, 0, -135), (450, -700, 0, 135)), {
        "south": ((-800, -1050, 170), (300, 300, 260)),
        "north": ((-534, 1506, 170), (500, -100, 260)),
        "east": ((1150, -1450, 170), (900, 800, 260)),
        "west": ((-1080, 1300, 170), (-950, -1200, 260)),
        "top": ((-900, 0, 570), (1450, 250, 480)),
        "centre": ((-560, -820, 170), (250, 900, 230)),
        "target": ((420, -760, 170), (647, -1043, 110)),
    }),
    "depot": ("/Game/Rixe/Maps/Lvl_RixeDepot", ((-350, 1250, 0, 180), (-600, -650, 0, 180)), {
        "yard": ((-1380, -820, 170), (200, 300, 190)),
        "hall": ((-1400, 1330, 170), (600, 250, 250)),
        "lane": ((-1380, -1300, 170), (400, -1000, 200)),
        "booth": ((-830, 900, 322), (700, -350, 200)),
        "passage": ((-480, -20, 170), (500, 60, 190)),
        "spawn": ((-1900, -150, 170), (-900, 100, 190)),
        "end": ((300, 700, 170), (-2000, -250, 330)),
    }),
    "range": ("/Game/Rixe/Maps/Lvl_RixeRange", ((-2000, 900, 0, 180), (-2000, -900, 0, 180)), {
        "line": ((-3330, 0, 170), (1600, 0, 170)),
        "left": ((-3400, 1200, 170), (100, -700, 200)),
        "stand": ((-2800, -200, 170), (-2400, 0, 120)),
        "sign": ((-2950, -800, 170), (-2300, -1250, 250)),
        "far": ((-300, 1300, 170), (3500, -400, 230)),
        "fallen": ((-2800, -200, 170), (-2400, 0, 120)),
    }),
    "estuaire": ("/Game/Rixe/Maps/Lvl_RixeEstuaire", ((-600, 1350, 0, 180), (-700, -650, 0, 180)), {
        "gallery": ((-430, -1650, 465), (-181, -721, 347)),
        "hall": ((-1750, -820, 170), (900, -250, 330)),
        "doors": ((-1050, -150, 170), (500, 900, 420)),
        "quay": ((-2150, 1250, 170), (900, 1650, 260)),
        "lock": ((-250, 1150, 170), (300, 2500, 330)),
        "deck": ((-1250, -2000, 470), (1000, -1500, 470)),
        "spawn": ((-2950, -650, 170), (-1000, -350, 420)),
        "bridge": ((-1150, -1000, 170), (700, -1250, 330)),
    }),
}
MANNEQUIN = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
CMD = unreal.SystemLibrary.get_command_line()


def option(name, default):
    return CMD.split(name + "=")[1].split()[0].strip('"') if name + "=" in CMD else default


OUT = option("-RIXESHOTS", "")
PRESETS = option("-RIXEPRESETS", "balanced,high").split(",")
NAMES = [n for n in option("-RIXECAMS", "").split(",") if n]
WARMUP, SETTLE, CAM_SETTLE = 12.0, 8.0, 3.0
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
state = {"t": 0.0, "handle": None, "steps": None, "busy": False}


def run(world, command):
    unreal.SystemLibrary.execute_console_command(world, command)


def shoot_map(tag):
    """Generator: each yield is the number of seconds to wait."""
    path, people, cams = MAPS[tag]
    levels.load_level(path)
    # Never saved: the play session copies these actors.
    placed = actors.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 300))
    placed.camera_component.set_editor_property("constrain_aspect_ratio", False)
    mesh = unreal.load_asset(MANNEQUIN)
    for x, y, z, yaw in people:
        body = actors.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(x, y, z), unreal.Rotator(yaw=yaw - 90))
        body.skeletal_mesh_component.set_skinned_asset_and_update(mesh)
    yield 5.0
    levels.editor_request_begin_play()
    while not editor.get_game_world():
        yield 1.0
    yield WARMUP
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    cam = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.CameraActor)[0]
    for preset in PRESETS:
        run(world, "rixe.gfx.Preset " + preset)
        yield SETTLE
        for name in [n for n in cams if not NAMES or n in NAMES]:
            eye, target = (unreal.Vector(*v) for v in cams[name])
            cam.set_actor_location_and_rotation(eye, unreal.MathLibrary.find_look_at_rotation(eye, target), False, True)
            player.set_view_target_with_blend(cam, 0.0)
            yield CAM_SETTLE
            player.set_view_target_with_blend(cam, 0.0)  # a respawn may have taken the view back
            if name == "fallen":  # the target nearest to the point looked at, knocked down (it rises after 2.5 s)
                near = min((a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
                            if a.get_class().get_name() == "BP_RixeTarget_C"),
                           key=lambda a: a.get_actor_location().distance(target))
                near.call_method("RixeTargetHit", (500.0, False))
            yield 0.5
            shot = os.path.join(OUT, "%s_%s_%s.png" % (tag, name, preset)).replace("\\", "/")
            run(world, 'HighResShot 1600x900 filename="%s"' % shot)
            yield 2.0
            unreal.log("RIXE shots: %s %s" % (shot, "ok" if os.path.exists(shot) else "MISSING"))
    run(world, "rixe.gfx.Preset balanced")
    yield 1.0
    levels.editor_request_end_play()
    yield 3.0


def steps():
    for tag in option("-RIXEMAPS", ",".join(MAPS)).split(","):
        yield from shoot_map(tag)


def tick(delta):
    # Loading a map ticks Slate again inside the running step.
    if state["busy"]:
        return
    state["t"] -= delta
    if state["t"] > 0:
        return
    state["busy"] = True
    try:
        state["t"] = next(state["steps"])
        state["busy"] = False
    except StopIteration:
        unreal.log("RIXE shots: done")
        unreal.unregister_slate_post_tick_callback(state["handle"])
    except Exception as e:  # noqa: BLE001 - report and stop
        unreal.log_error("RIXE shots: %s" % e)
        unreal.log("RIXE shots: done")
        unreal.unregister_slate_post_tick_callback(state["handle"])


os.makedirs(OUT, exist_ok=True)
state["steps"] = steps()
state["handle"] = unreal.register_slate_post_tick_callback(tick)

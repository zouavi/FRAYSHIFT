"""RIXE - fixed-camera screenshots of Lvl_RixeDepot, one series per graphics preset (issue 293 before/after evidence).

Runs a play session inside the full editor, so runtime art direction and presets are the real ones:
    UnrealEditor fps.uproject -ExecCmds="py <path>/rixe_map_shots.py" -RenderOffscreen -nosplash
        -RIXESHOTS=<output folder> [-RIXEPRESETS=balanced,ultra] [-RIXECAMS=yard,lane]
Close the editor once the log shows "RIXE shots: done".
"""
import os

import unreal

MAP = "/Game/Rixe/Maps/Lvl_RixeDepot"
# name -> (eye position, point looked at), 1.7 m eyes on the walkable floor
CAMS = {
    "yard": ((-1380, -820, 170), (200, 300, 190)),
    "hall": ((-1400, 1330, 170), (600, 250, 250)),
    "lane": ((-1380, -1300, 170), (400, -1000, 200)),
    "booth": ((-830, 900, 322), (700, -350, 200)),
    "passage": ((-480, -20, 170), (500, 60, 190)),
    "spawn": ((-1900, -150, 170), (-900, 100, 190)),
    "end": ((300, 700, 170), (-2000, -250, 330)),
}
CMD = unreal.SystemLibrary.get_command_line()


def option(name, default):
    return CMD.split(name + "=")[1].split()[0].strip('"') if name + "=" in CMD else default


OUT = option("-RIXESHOTS", "")
PRESETS = option("-RIXEPRESETS", "balanced,ultra").split(",")
NAMES = option("-RIXECAMS", ",".join(CAMS)).split(",")
WARMUP, SETTLE, CAM_SETTLE = 12.0, 8.0, 3.0
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
state = {"t": 0.0, "handle": None, "cam": None, "steps": None}


def run(world, command):
    unreal.SystemLibrary.execute_console_command(world, command)


def steps():
    """Generator: each yield is the number of seconds to wait."""
    levels.load_level(MAP)
    placed = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(
        unreal.CameraActor, unreal.Vector(0, 0, 300))  # never saved: the play session copies it
    placed.camera_component.set_editor_property("constrain_aspect_ratio", False)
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
        for name in NAMES:
            eye, target = (unreal.Vector(*v) for v in CAMS[name])
            cam.set_actor_location_and_rotation(eye, unreal.MathLibrary.find_look_at_rotation(eye, target), False, True)
            player.set_view_target_with_blend(cam, 0.0)
            yield CAM_SETTLE
            player.set_view_target_with_blend(cam, 0.0)  # a respawn may have taken the view back
            yield 0.5
            path = os.path.join(OUT, "%s_%s.png" % (preset, name)).replace("\\", "/")
            run(world, 'HighResShot 1600x900 filename="%s"' % path)
            yield 2.0
            unreal.log("RIXE shots: %s %s" % (path, "ok" if os.path.exists(path) else "MISSING"))
    run(world, "rixe.gfx.Preset balanced")
    yield 1.0
    levels.editor_request_end_play()
    yield 3.0


def tick(delta):
    state["t"] -= delta
    if state["t"] > 0:
        return
    try:
        state["t"] = next(state["steps"])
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

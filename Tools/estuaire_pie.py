"""Run from a fresh editor on Estuaire. Probes move in PIE only, never in production."""
import time
import unreal

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
game = unreal.GameplayStatics
nav = unreal.NavigationSystemV1
if not editor.get_editor_world().get_name().endswith("Lvl_RixeEstuaire") or levels.is_in_play_in_editor():
    raise RuntimeError("Open Estuaire alone outside PIE")
started = time.monotonic()
goals = [(0, -1240, 310), (0, -700, 10), (0, 1200, 10)]
pending, active, reached, paths = [], {}, set(), set()
seen, routes = {}, set()
last_sample = 0
ready = False


def plan(world):
    starts = game.get_all_actors_of_class(world, unreal.PlayerStart)
    for actor in starts:
        p = actor.get_actor_location()
        for goal in goals:
            source = unreal.Vector(p.x, p.y, 10)
            path = nav.find_path_to_location_synchronously(world, source, unreal.Vector(*goal))
            test = (int(p.x), int(p.y), goal)
            if path and path.is_valid() and not path.is_partial():
                paths.add(test)
                pending.append(test)
            else:
                unreal.log_warning("Estuaire missing route %s" % (test,))
    unreal.log("Estuaire PIE Recast %d/36 from %d starts" % (len(paths), len(starts)))


def move_probes(world, elapsed):
    # Unarmed AI characters exercise real path following without a combat tree changing destinations.
    for test, (pawn, deadline) in list(active.items()):
        p = pawn.get_actor_location()
        x, y, z = test[2]
        arrived = (p.x-x)**2 + (p.y-y)**2 < 140**2 and abs(p.z-z-88) < 40
        if arrived or elapsed >= deadline:
            if arrived:
                reached.add(test)
            else:
                unreal.log_warning("Estuaire stalled %s at %s" % (test, p))
            pawn.destroy_actor()
            del active[test]
    if len(active) >= 6 or not pending:
        return
    for test in pending:
        if any(a[:2] == test[:2] for a in active):
            continue
        x, y, goal = test
        pawn = unreal.AIBlueprintHelperLibrary.spawn_ai_from_class(
            world, unreal.Character, None, unreal.Vector(x,y,100), unreal.Rotator(), False)
        if not pawn:
            continue
        pawn.capsule_component.set_capsule_size(42, 96)
        pawn.get_controller().move_to_location(unreal.Vector(*goal), acceptance_radius=55, allow_partial_path=False)
        active[test] = pawn, elapsed+17
        pending.remove(test)
        break


def sample(world):
    for pawn in game.get_all_actors_of_class(world, unreal.Character):
        name = pawn.get_name()
        if not name.startswith("BP_ShooterNPC_C_"):
            continue
        p = pawn.get_actor_location()
        if abs(p.x) > 2450 and abs(p.y) < 1400:
            seen.setdefault(name, False)
        if name in seen and abs(p.x) < 2200:
            seen[name] = True
        if seen.get(name) and abs(p.x) < 250:
            routes.add("gallery" if p.y < -980 and p.z > 300 else "quay" if p.y > 940 else "hall")


def finish():
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.log("Estuaire PIE arrivals %d/36, game bots exited %d/%d, observed %s" %
               (len(reached), sum(seen.values()), len(seen), sorted(routes)))
    if len(paths) != 36 or len(reached) != 36 or len(routes) != 3:
        unreal.log_error("Estuaire incomplete coverage")
    levels.editor_request_end_play()


def tick(delta):
    global ready, last_sample
    elapsed = time.monotonic() - started
    if elapsed > 150 or (ready and elapsed > 55 and not active and not pending):
        finish()
        return
    if elapsed-last_sample < 0.2:
        return
    last_sample = elapsed
    world = editor.get_game_world()
    if not world or not world.get_name().endswith("Lvl_RixeEstuaire"):
        return
    try:
        sample(world)
        if not ready and elapsed > 8 and not nav.is_navigation_being_built(world):
            plan(world)
            ready = True
        if ready:
            move_probes(world, elapsed)
    except Exception:
        finish()
        raise


handle = unreal.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()

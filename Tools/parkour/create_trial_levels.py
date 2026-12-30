"""Author two NEW standalone original greyboxes when Unreal editor is free.
Run in isolated FSTrial30 editor, after explicit validation of the solo game-mode
adapter. Never overwrites existing levels; no content copied from VHOLUME.
Only engine primitives and existing licensed project material instances.
"""
from pathlib import Path
import math
import json
import unreal

DATA=Path(__file__).with_name("layouts.json")
LEVELS={"drift":"/Game/Rixe/Maps/Lvl_RixeTrialDrift","canopy":"/Game/Rixe/Maps/Lvl_RixeTrialCanopy"}
CUBE="/Engine/BasicShapes/Cube.Cube"

def v(x,y,z):
    return unreal.Vector(x*100,y*100,z*100)
def mat(name):
    result=unreal.load_asset("/Game/Rixe/Materials/MI_Rixe_"+name+".MI_Rixe_"+name)
    if not result: raise RuntimeError("Missing material "+name)
    return result
def spawn(subsystem,kind,location,yaw=0):
    actor=subsystem.spawn_actor_from_class(kind,location,unreal.Rotator(0,0,yaw))
    if not actor: raise RuntimeError("Spawn failed")
    return actor
def box(actors,cube,material,label,center,size,yaw=0,collides=True,runnable=False):
    a=spawn(actors,unreal.StaticMeshActor,v(*center),yaw)
    a.set_actor_label(label)
    a.set_folder_path("Parkour/Geometry" if collides else "Parkour/Decor")
    c=a.static_mesh_component
    c.set_static_mesh(cube);c.set_material(0,material)
    a.set_actor_scale3d(unreal.Vector(*size))
    c.set_collision_profile_name("BlockAll" if collides else "NoCollision")
    if runnable: a.set_editor_property("tags",["RixeTrialWallRun"])
    return a
def edge_pair(a,b):
    def axis(c1,w1,c2,w2):
        a0,a1=c1-w1/2,c1+w1/2;b0,b1=c2-w2/2,c2+w2/2
        if a1<b0:return a1,b0
        if b1<a0:return a0,b1
        common=(max(a0,b0)+min(a1,b1))/2
        return common,common
    ax,bx=axis(a["cx"],a["width"],b["cx"],b["width"])
    ay,by=axis(a["cy"],a["depth"],b["cy"],b["depth"])
    return (ax,ay),(bx,by)
def build(m):
    levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    path=LEVELS[m["id"]]
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        raise RuntimeError("Refusing to overwrite "+path)
    if not levels.new_level(path): raise RuntimeError("New level failed")
    cube=unreal.load_asset(CUBE);assert cube
    material={key:mat(key) for key in ["Floor","Gold","Blue","Red","Wall"]}
    by={p["id"]:p for p in m["platforms"]}
    is_drift=m["id"]=="drift"
    accent=material["Blue" if is_drift else "Red"]
    for p in by.values():
        x,y,z=p["cx"],p["cy"],p["top"]
        # The sky-open platform decks, not a reskinned firing range.
        box(actors,cube,material["Floor"],"Deck_"+p["id"],(x,y,z-p["thickness"]/2),(p["width"],p["depth"],p["thickness"]))
        for side in (-1,1):
            box(actors,cube,accent,"Edge_"+p["id"],(x,y+side*(p["depth"]/2-.22),z+.025),(p["width"],.22,.05),collides=False)
        # Sparse original industrial support ribs below deck. Nonblocking decoration.
        for dx in (-p["width"]*.28,p["width"]*.28):
            box(actors,cube,material["Wall"],"Support_"+p["id"],(x+dx,y,z-4.5),(1.2,1.2,7),collides=False)
    for l in m["links"]:
        if l["kind"]!="walk": continue
        a,b=by[l["a"]],by[l["b"]]
        (ax,ay),(bx,byy)=edge_pair(a,b)
        length=math.hypot(bx-ax,byy-ay)
        if length>.005:
            yaw=math.degrees(math.atan2(byy-ay,bx-ax))
            box(actors,cube,material["Floor"],"WalkBridge_"+l["a"]+"_"+l["b"],((ax+bx)/2,(ay+byy)/2,min(a["top"],b["top"])-.2),(length+.5,3.8,.4),yaw=yaw)
    for w in m["walls"]:
        box(actors,cube,accent,"RunWall_"+w["id"],(w["cx"],w["cy"],w["base"]+w["height"]/2),
            (w["length"],w["thickness"],w["height"]) if w["axis"]=="x" else (w["thickness"],w["length"],w["height"]),runnable=True)
    # Optional slide ducts with real colliding roofs and wide open deck bypasses.
    # The clearance is provisional until the runtime capsule measurement is made.
    for d in m.get("ducts",[]):
        p=by[d["deck"]];x,y,z=p["cx"],p["cy"],p["top"]
        roof=.28; support=.3; clear=d["clearance"]
        box(actors,cube,accent,"SlideRoof_"+d["id"],(x,y,z+clear+roof/2),(d["length"],d["width"]+2*support,roof))
        for side in (-1,1):
            box(actors,cube,material["Wall"],"SlideSide_"+d["id"]+str(side),(x,y+side*(d["width"]/2+support/2),z+clear/2),(d["length"],support,clear))
        for end in (-1,1):
            box(actors,cube,material["Gold"],"SlideMarker_"+d["id"]+str(end),(x+end*(d["length"]/2+1),y,z+.015),(.4,d["width"],.03),collides=False)
    # Different skyline identity and readable finish marker; only floor and route meshes collide.
    fx,fy,fz=m["finish"]
    box(actors,cube,material["Gold"],"FinishIlluminatedMark",(fx,fy,by[m["end"]]["top"]+.03),(4,10,.06),collides=False)
    for offset in (-5.5,5.5):
        box(actors,cube,material["Gold"],"FinishPylon",(fx,fy+offset,fz+2),(.55,.55,6),collides=False)
    start=spawn(actors,unreal.PlayerStart,v(*m["spawn"]));start.set_actor_label("TrialStart");start.set_editor_property("tags",["BLUE","RED","RixeTrialStart"])
    sun=spawn(actors,unreal.DirectionalLight,v(0,0,20))
    sun.set_actor_rotation(unreal.Rotator(0,-38 if is_drift else -48,-70 if is_drift else 30),False)
    sun.light_component.set_editor_property("mobility",unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("intensity",6.0 if is_drift else 8.0)
    sun.light_component.set_editor_property("light_color",unreal.Color(r=245,g=232 if is_drift else 245,b=255,a=255))
    sun.light_component.set_editor_property("atmosphere_sun_light",True)
    sky=spawn(actors,unreal.SkyLight,v(0,0,10));sky.light_component.set_editor_property("mobility",unreal.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property("real_time_capture",False)
    spawn(actors,unreal.SkyAtmosphere,v(0,0,0))
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("kill_z",m["bounds"][4]*100)
    if not levels.save_current_level(): raise RuntimeError("Save failed "+path)
    unreal.log("Created original parkour greybox "+path)
if __name__=="__main__" or globals().get("RUN_RIXE_TRIAL_MAPGEN"):
    data=json.loads(DATA.read_text(encoding="utf-8"))
    # Preflight both paths before any creation.
    if any(unreal.EditorAssetLibrary.does_asset_exist(p) for p in LEVELS.values()):
        raise RuntimeError("Target level already exists: no map creation performed")
    for m in data["maps"]: build(m)

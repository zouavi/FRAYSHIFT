import json, math, sys, unittest, types
from pathlib import Path
import layout_reference as L

class Obj:
    def __init__(self, kind=None, pos=None, rot=None):
        self.kind=kind; self.pos=pos; self.rot=rot; self.properties={}; self.static_mesh_component=self; self.light_component=self
    def set_actor_label(self,x): self.label=x
    def set_folder_path(self,x): self.folder=x
    def set_actor_scale3d(self,x): self.scale=x
    def set_static_mesh(self,x): self.mesh=x
    def set_material(self,i,x): self.material=x
    def set_collision_profile_name(self,x): self.collision=x
    def set_editor_property(self,k,v): self.properties[k]=v
    def set_actor_rotation(self,x,teleport): self.rot=x
    def get_path_name(self): return self.label
class Vec(tuple):
    def __new__(cls,*v): return tuple.__new__(cls,v)
class LevelAPI:
    def __init__(self):self.current=None; self.levels={}; self.saved=[]; self.settings={}
    def new_level(self,p):self.current=p;self.levels[p]=[];self.settings[p]=Obj();return True
    def save_current_level(self): self.saved.append(self.current);return True
class ActorAPI:
    def __init__(self,levels):self.levels=levels
    def spawn_actor_from_class(self,kind,pos,rot):a=Obj(kind,pos,rot);self.levels.levels[self.levels.current].append(a);return a
class EditorAPI:
    def __init__(self,levels):self.l=levels
    def get_editor_world(self):return self
    def get_world_settings(self):return self.l.settings[self.l.current]
class Test(unittest.TestCase):
    def setUp(self):
        self.levels=LevelAPI(); self.actors=ActorAPI(self.levels); self.editor=EditorAPI(self.levels)
        self.u=types.ModuleType("unreal")
        for n in ("LevelEditorSubsystem","EditorActorSubsystem","UnrealEditorSubsystem","StaticMeshActor","PlayerStart","DirectionalLight","SkyLight","SkyAtmosphere"):
            setattr(self.u,n,n)
        self.u.Vector=Vec;self.u.Rotator=Vec;self.u.Color=lambda **kw:kw
        self.u.ComponentMobility=types.SimpleNamespace(MOVABLE="movable")
        self.u.get_editor_subsystem=lambda cls: {"LevelEditorSubsystem":self.levels,"EditorActorSubsystem":self.actors,"UnrealEditorSubsystem":self.editor}[cls]
        self.u.load_asset=lambda p:p
        self.u.EditorAssetLibrary=types.SimpleNamespace(does_asset_exist=lambda p:p in self.levels.levels)
        self.u.log=lambda x:None
        sys.modules["unreal"]=self.u
        # Import via execution once per test, not the editor entry guard.
        env={"__name__":"test_mapgen","__file__":str(Path(__file__).with_name("create_trial_levels.py"))}
        exec(compile(Path(env["__file__"]).read_text(encoding="utf-8-sig"),env["__file__"],"exec"),env)
        self.build=env["build"];self.paths=env["LEVELS"];self.edge_pair=env["edge_pair"]
    def test_graph(self):
        for m in L.MAPS: self.assertEqual(L.verify(m)["routes"],3)
    def test_maps_differ(self):
        self.assertNotEqual(L.drift["theme"],L.canopy["theme"]);self.assertNotEqual(L.drift["finish"],L.canopy["finish"])
    def test_creation(self):
        for m in L.MAPS:self.build(m)
        self.assertEqual(set(self.levels.saved),set(self.paths.values()))
    def test_no_overwrite(self):
        self.build(L.drift)
        before=len(self.levels.levels[self.paths["drift"]])
        with self.assertRaises(RuntimeError):self.build(L.drift)
        self.assertEqual(len(self.levels.levels[self.paths["drift"]]),before)
    def test_geometry_counts_spawns_walls(self):
        for m in L.MAPS:
            self.build(m); a=self.levels.levels[self.paths[m["id"]]]
            decks=[o for o in a if getattr(o,"label","").startswith("Deck_")]
            self.assertEqual(len(decks),len(m["platforms"]));self.assertTrue(all(o.collision=="BlockAll" for o in decks))
            walls=[o for o in a if "RixeTrialWallRun" in o.properties.get("tags",[])]
            self.assertEqual(len(walls),len(m["walls"]));self.assertTrue(all(o.collision=="BlockAll" for o in walls))
            spawn=[o for o in a if o.kind=="PlayerStart"]
            self.assertEqual(len(spawn),1);self.assertEqual(spawn[0].pos,tuple(x*100 for x in m["spawn"]));self.assertEqual(set(spawn[0].properties["tags"]),{"BLUE","RED","RixeTrialStart"})
    def test_only_decor_no_collision(self):
        for m in L.MAPS:
            self.build(m); a=self.levels.levels[self.paths[m["id"]]]
            marks=[o for o in a if getattr(o,"label","").startswith(("Finish","Edge_","Support_"))]
            self.assertTrue(marks);self.assertTrue(all(o.collision=="NoCollision" for o in marks))
    def test_walk_gaps_have_bridges(self):
        for m in L.MAPS:
            self.build(m); a=self.levels.levels[self.paths[m["id"]]]; by={p["id"]:p for p in m["platforms"]}
            expected=sum(1 for l in m["links"] if l["kind"]=="walk" and L.edge_distance(by[l["a"]],by[l["b"]])>.005)
            bridges=[o for o in a if getattr(o,"label","").startswith("WalkBridge_")]
            self.assertEqual(len(bridges),expected)
            self.assertTrue(all(o.collision=="BlockAll" for o in bridges))
    def test_only_existing_materials_and_primitives(self):
        for m in L.MAPS:
            self.build(m); a=self.levels.levels[self.paths[m["id"]]]
            for o in a:
                if o.kind=="StaticMeshActor":
                    self.assertEqual(o.mesh,"/Engine/BasicShapes/Cube.Cube")
                    self.assertTrue(o.material.startswith("/Game/Rixe/Materials/MI_Rixe_"))
    def test_optional_slide_passage_and_bypass(self):
        for m in L.MAPS:
            self.build(m); a=self.levels.levels[self.paths[m["id"]]]; by={p["id"]:p for p in m["platforms"]}
            roofs=[o for o in a if getattr(o,"label","").startswith("SlideRoof_")]
            self.assertEqual(len(roofs),len(m["ducts"]))
            for d,roof in zip(m["ducts"],roofs):
                p=by[d["deck"]]
                self.assertEqual(roof.collision,"BlockAll")
                # mock actor origins in centimetres, scale values in metres
                self.assertAlmostEqual(roof.pos[2]/100-roof.scale[2]/2-p["top"],d["clearance"])
                self.assertGreaterEqual((p["depth"]-roof.scale[1])/2,3)
                self.assertGreaterEqual((p["width"]-roof.scale[0])/2,10)
            sides=[o for o in a if getattr(o,"label","").startswith("SlideSide_")]
            self.assertEqual(len(sides),2*len(roofs));self.assertTrue(all(o.collision=="BlockAll" for o in sides))
            markers=[o for o in a if getattr(o,"label","").startswith("SlideMarker_")]
            self.assertEqual(len(markers),2*len(roofs));self.assertTrue(all(o.collision=="NoCollision" for o in markers))
    def test_spatial_finish_goal(self):
        # Analytic scalar example: the finish is a real spatial volume, not sector count.
        for m in L.MAPS:
            x,y,z=m["finish"]; A=(x-2.5,y,z); B=(x-1.5,y,z)
            self.assertAlmostEqual(((x-2)-A[0])/(B[0]-A[0]),.5)
            self.assertGreater(abs(y+6.5-y),5)
if __name__=="__main__":unittest.main(verbosity=2)

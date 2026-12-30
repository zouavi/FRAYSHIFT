"""Original, engine-independent parkour greybox layouts. Units are metres.
Each environment has an independent world, continuous main route, alternative
route and optional high-risk shortcut. Geometry should be authored in distinct
Unreal levels later; this manifest is not a cooked map.
"""
import json
from pathlib import Path
from math import hypot

def platform(id,x,y,z,w,d,thickness=1.2):
    return dict(id=id,cx=x,cy=y,top=z,width=w,depth=d,thickness=thickness)

def link(a,b,kind): return dict(a=a,b=b,kind=kind)
def wall(id,x,y,z,length,height,axis):
    return dict(id=id,cx=x,cy=y,base=z,length=length,height=height,axis=axis,thickness=.5)

drift=dict(id="drift",name="Drift",theme="industrial rooftops, cold blue steel and warm amber signals",bounds=[-25,410,-75,75,-30,30],
    spawn=[0,0,1.05],finish=[380,0,1.05],start="start",end="finish",
    platforms=[platform("start",0,0,0,30,26), platform("d1",45,0,0,60,26), platform("d2",103,0,0,56,26),
    platform("d3",159,0,0,56,26),platform("d4",216,0,0,58,26),platform("d5",275,0,0,60,26),
    platform("d6",335,0,0,60,26),platform("finish",380,0,0,30,26),
    platform("low1",45,-27,0,60,28),platform("low2",105,-29,-1.2,60,28),platform("low3",165,-29,-1.2,60,28),
    platform("low4",225,-29,0,60,28),platform("low5",285,-29,0,60,28),platform("low6",343,-27,0,58,28),
    platform("high1",45,26,1.2,60,24),platform("high2",108,29,2.4,54,24),
    platform("high3",168,29,2.4,54,24),platform("high4",231,29,2.4,54,24),
    platform("high5",294,27,1.2,54,24),platform("high6",345,26,0,48,24)],
    links=[link("start","d1","walk"),link("d1","d2","walk"),link("d2","d3","walk"),link("d3","d4","walk"),link("d4","d5","walk"),link("d5","d6","walk"),link("d6","finish","walk"),
        link("d1","low1","walk"),link("low1","low2","walk"),link("low2","low3","walk"),link("low3","low4","mantle"),link("low4","low5","walk"),link("low5","low6","walk"),link("low6","d6","walk"),
        link("d1","high1","mantle"),link("high1","high2","wallrun"),link("high2","high3","jump"),link("high3","high4","wallrun"),link("high4","high5","wallrun"),link("high5","high6","walk"),link("high6","d6","walk")],
    walls=[wall("dw1",79,39,1.2,22,4,"x"),wall("dw2",200,39,2.4,26,4,"x"),wall("dw3",263,39,1.2,26,4,"x")],
    ducts=[dict(id="maintenance",deck="low2",length=5.0,width=3.0,clearance=1.25)],
    features=["wide roof decks","lower maintenance walkways","elevated bridge choice","wall-assisted gaps","optional slide ducts"])

canopy=dict(id="canopy",name="Canopy",theme="open suspended research terraces, pale concrete, red framing and violet shade",bounds=[-25,370,-125,145,-30,55],
    spawn=[0,0,1.05],finish=[330,65,1.05],start="start",end="finish",
    platforms=[platform("start",0,0,0,28,30),platform("c1",40,0,0,52,30),platform("c2",66,35,0,52,42),
        platform("c3",66,90,0,52,68),platform("c4",125,90,0,66,34),platform("c5",185,90,0,54,34),
        platform("c6",240,90,0,56,34),platform("c7",280,65,0,40,52),platform("finish",330,65,0,60,28),
        platform("side1",95,0,0,58,30),platform("side2",153,0,1.2,58,30),platform("side3",211,0,2.4,58,30),
        platform("side4",264,0,1.2,48,30),platform("side5",280,28,0,52,26),
        platform("high1",110,39,1.2,44,36),platform("high2",162,43,2.4,42,38),
        platform("high3",218,45,2.4,50,38),platform("high4",266,55,1.2,34,32)],
    links=[link("start","c1","walk"),link("c1","c2","walk"),link("c2","c3","walk"),link("c3","c4","walk"),link("c4","c5","walk"),
        link("c5","c6","walk"),link("c6","c7","walk"),link("c7","finish","walk"),
        link("c1","side1","walk"),link("side1","side2","mantle"),link("side2","side3","mantle"),link("side3","side4","walk"),link("side4","side5","walk"),link("side5","c7","walk"),
        link("c2","high1","mantle"),link("high1","high2","wallrun"),link("high2","high3","wallrun"),link("high3","high4","jump"),link("high4","c7","walk")],
    walls=[wall("cw1",136,57,1.2,28,4.5,"x"),wall("cw2",190,60,2.4,34,4.5,"x")],
    ducts=[dict(id="service",deck="side3",length=5.0,width=3.0,clearance=1.25)],
    features=["open L-shaped courtyard route","lower straight terraces","high traverses across the courtyard","wall-assisted gap shortcuts","optional low passages"])

MAPS=[drift,canopy]
def edge_distance(a,b):
    dx=max(0.,abs(a["cx"]-b["cx"])-(a["width"]+b["width"])/2)
    dy=max(0.,abs(a["cy"]-b["cy"])-(a["depth"]+b["depth"])/2)
    return hypot(dx,dy)
def verify(m):
    by={p["id"]:p for p in m["platforms"]}; assert len(by)==len(m["platforms"])
    xmin,xmax,ymin,ymax,zmin,zmax=m["bounds"]
    for p in by.values():
        assert xmin<=p["cx"]-p["width"]/2<=p["cx"]+p["width"]/2<=xmax,p
        assert ymin<=p["cy"]-p["depth"]/2<=p["cy"]+p["depth"]/2<=ymax,p
        assert zmin<=p["top"]-p["thickness"]<=p["top"]<=zmax,p
    for name in ("spawn","finish"):
        x,y,z=m[name]; p=by[m["start" if name=="spawn" else "end"]]
        assert abs(x-p["cx"])<p["width"]/2-2 and abs(y-p["cy"])<p["depth"]/2-2 and .9<z-p["top"]<1.3
    for d in m.get("ducts",[]):
        p=by[d["deck"]]
        # At least 3m unobstructed bypass on each side and 10m runway before/after.
        assert p["depth"] >= d["width"]+6.6 and p["width"] >= d["length"]+20, d
        assert 1.15<=d["clearance"]<=1.35 and 2<=d["width"]<=4 and 3<=d["length"]<=6, d
    graph={id:[] for id in by}
    for l in m["links"]:
        a,b=by[l["a"]],by[l["b"]]; g=edge_distance(a,b); rise=b["top"]-a["top"]
        # Conservative greybox checks; real jump reach must be tested in engine at varying speeds.
        limit={"walk":1.3,"mantle":1.5,"jump":7.5,"wallrun":13.0}[l["kind"]]
        assert g<=limit+.001,(m["id"],l,g,limit)
        if l["kind"] in ("jump","wallrun"):
            assert g>=2.,(m["id"],l,"no actual gap",g)
        assert rise<={"walk":.45,"mantle":1.8,"jump":1.6,"wallrun":2.5}[l["kind"]]+.001,(l,rise)
        graph[a["id"]].append(b["id"])
    paths=[]
    def visit(path):
        if path[-1]==m["end"]: paths.append(path);return
        for n in graph[path[-1]]:
            if n not in path: visit(path+[n])
    visit([m["start"]])
    assert len(paths)>=3,(m["id"],paths)
    assert any(all(next(l["kind"] for l in m["links"] if l["a"]==a and l["b"]==b)=="walk" for a,b in zip(p,p[1:])) for p in paths)
    assert any(any(next(l["kind"] for l in m["links"] if l["a"]==a and l["b"]==b)=="wallrun" for a,b in zip(p,p[1:])) for p in paths)
    return {"id":m["id"],"platforms":len(by),"walls":len(m["walls"]),"routes":len(paths),"route_lengths_m":[round(sum(hypot(by[a]["cx"]-by[b]["cx"],by[a]["cy"]-by[b]["cy"]) for a,b in zip(path,path[1:])),1) for path in paths]}
if __name__=="__main__":
    results=[verify(m) for m in MAPS]
    p=Path(__file__).parent
    (p/"layouts.json").write_text(json.dumps({"units":"metres","status":"greybox candidate; not Unreal runtime","maps":MAPS},indent=2),encoding="utf-8")
    print(json.dumps(results,indent=2))

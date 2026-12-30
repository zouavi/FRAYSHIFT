"""Private Development, one PC, loopback. Verify automatic and manual lobby choices."""
from pathlib import Path
import argparse,re,sys,subprocess,time
from uuid import uuid4


from match_rules_test import BAD,CAP_FPS,GUN_OVER,LOG_EVERY,NULL_RHI_ARGS,OVERRIDE,TIME_UP,wait_for
DEPOT="/Game/Rixe/Maps/Lvl_RixeDepot"
ARENA="/Game/Variant_Shooter/Lvl_ArenaShooter"
LAUNCH=re.compile(r"rixe\.test\.playlist: launch (\d+) map (\S+) gungame (\d)")
SELECT=re.compile(r"rixe\.test\.playlist: selected (\S+), gungame (\d), rotation (\d), revision (\d)")
IN_LOBBY=re.compile(r"rixe\.test\.lobby: in lobby, gungame (\d), map (\S+)")

def content(path):
    if path.is_file():return path.read_text(encoding="utf-8",errors="replace")
    f=path.parent/"Saved"/"Logs"/"fps.log"
    return f.read_text(encoding="utf-8",errors="replace") if f.is_file() else ""

def run(build,auto):
    root=build/"fps"/"Saved"/"Logs"/("playlist-"+("auto" if auto else "manual")+"-"+uuid4().hex[:8])
    print("logs",root,flush=True)
    rounds=4 if auto else 2
    expected=[(DEPOT,"1"),(ARENA,"0"),(DEPOT,"0"),(ARENA,"1")] if auto else [(DEPOT,"1")]*rounds
    log={role:root/role/"game.log" for role in ("host","guest")}
    code={role:root/role/"Saved/Logs/rixe_code.txt" for role in log}
    procs={}
    exe=build/"fps/Binaries/Win64/fps.exe"
    assert exe.is_file()
    def launch(role,cmd):
        user=root/role;code[role].parent.mkdir(parents=True,exist_ok=True)
        args=[str(exe),f"-ExecCmds={cmd}",*NULL_RHI_ARGS,CAP_FPS,LOG_EVERY,"-nosound","-unattended",
              OVERRIDE.format("TimeLimit",10),OVERRIDE.format("ScoreLimit",1000),
              "-UserDir="+user.as_posix(),"-abslog="+log[role].as_posix()]
        procs[role]=subprocess.Popen(args,creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0))
    try:
        launch("host",f"rixe.test.lobby host 1 2 {rounds}"+(" rotate" if auto else ""))
        assert wait_for(lambda:code["host"].is_file(),180,procs["host"]),"host never created code"
        code["guest"].parent.mkdir(parents=True);code["guest"].write_bytes(code["host"].read_bytes())
        launch("guest","rixe.test.connectjoin 2,rixe.test.lobby guest")
        assert wait_for(lambda:f"{rounds} matches done, going home" in content(log["host"]),320,*procs.values()),"not all matches returned"
        before=content(log["host"]).partition(f"{rounds} matches done, going home")[0]
        launches=LAUNCH.findall(before)
        assert [(map_,mode) for _,map_,mode in launches]==expected,launches
        guest=content(log["guest"])
        expected_select=[(map_,mode,"1" if auto else "0") for map_,mode in expected]
        for role,content_ in (("host",before),("guest",guest)):
            selected=[(map_,mode,rotation) for map_,mode,rotation,_ in SELECT.findall(content_)][:rounds]
            assert selected==expected_select,(role,selected,expected_select)
        returns=[map_ for _,map_ in IN_LOBBY.findall(before)]
        assert returns[:rounds+1]==[DEPOT]+[map_ for map_,_ in expected],returns
        assert len(GUN_OVER.findall(before))==sum(mode=="1" for _,mode in expected)
        assert len(TIME_UP.findall(before))>=sum(mode=="0" for _,mode in expected)
        assert not BAD.search(before), "unexpected host diagnostic"
        print("PASS", "auto" if auto else "manual",expected,flush=True)
    finally:
        for proc in reversed(list(procs.values())):
            if proc.poll() is None:proc.terminate()
            proc.wait(timeout=15)
        # Only the exact synthetic invitation copies created by this harness.
        for file in code.values():
            if file.is_file():file.unlink()
p=argparse.ArgumentParser(description="Private Development package; one-PC loopback only")
p.add_argument("--build",type=Path,required=True)
p.add_argument("--scenario",choices=("auto","manual","both"),default="both")
args=p.parse_args()
if args.scenario in ("auto","both"):run(args.build.resolve(),True)
if args.scenario in ("manual","both"):run(args.build.resolve(),False)

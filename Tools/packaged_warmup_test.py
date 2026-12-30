"""Two local players, private Development -aim build. Run under the shared Unreal lock."""
import argparse
from pathlib import Path
import re
import subprocess
from uuid import uuid4

from match_rules_test import BAD, CAP_FPS, GUN_OVER, LOG_EVERY, NULL_RHI_ARGS, OVERRIDE, TIME_UP, text, wait_for
from packaged_listen_restart_test import MAPS


START = re.compile(r"Warmup start ([\d.]+) deadline ([\d.]+)")
END = re.compile(r"Warmup released ([\d.]+) players=(\d+) spawned=(\d+)")
SAMPLE = re.compile(r"Practice live=(\d) pawn=(\d+) temp=(\d) left=(-?[\d.]+) hp=(\d+) ammo=(-?\d+) "
                    r"xy=(-?\d+,-?\d+) exposed=(\d+) career kills=(\d+) xp=(\d+) matches=(\d+) wins=(\d+) deaths=(\d+)")


def verify(logs, gun):
    host = logs[0]
    starts, ends = START.findall(host), END.findall(host)
    assert len(starts) == len(ends) == 2, (starts, ends)
    assert (GUN_OVER if gun else TIME_UP).search(host), "no official result"
    assert host.count("Match clock started") == 2
    for (begin, deadline), (end, players, spawned) in zip(starts, ends):
        assert abs(float(deadline) - float(begin) - 8) < .00001
        assert 0 <= float(end) - float(deadline) < .1, (deadline, end)
        assert players == spawned != "0", (players, spawned)
    assert ends[1][1] == "2"
    for phase in START.split(host)[3::3]:
        practice = phase.partition("Warmup released")[0]
        assert not re.search("Death of |Gun Game death: |Spawn: bot|Match clock started", practice)
    for role, log in enumerate(logs):
        assert not BAD.search(log), BAD.search(log)
        assert "SeamlessTravel finished" in log
        samples = SAMPLE.findall(log)
        assert samples and all(row[7] == "0" for row in samples), (role, "opponent exposed or missing samples")
        second = SAMPLE.findall(log.rsplit("SeamlessTravel finished", 1)[1])
        warm = [s for s in second if s[0] == "0" and s[2] == "1" and int(s[5]) > 0]
        official = [s for s in second if s[0] == "1" and s[2] == "0" and int(s[5]) > 0]
        assert warm and official, (role, "missing pawn or weapon")
        assert len({s[1] for s in warm}) == 1 and warm[0][1] != official[0][1], "pawn reset"
        assert len({s[6] for s in warm}) > 1, "no movement"
        assert len({s[8:] for s in warm}) == 1 and warm[-1][8:] == official[0][8:], "career changed"
        assert all(s[4] == official[0][4] != "0" for s in warm), "damage"
        assert min(int(s[5]) for s in warm) < int(official[0][5]), "no shot or no ammo reset"
        print(f"role {role}: {len(warm)} samples, {len({s[6] for s in warm})} positions, "
              f"HP {official[0][4]}, ammo {min(int(s[5]) for s in warm)} -> {official[0][5]}")
    print("seconds", [round(float(e[0])-float(s[0]), 6) for s, e in zip(starts, ends)])


def run(build, arena, gun, port, late):
    exe = build / "fps/Binaries/Win64/fps.exe"
    root = build / "fps/Saved/Logs" / f"warm-{arena}-{int(gun)}-{uuid4().hex[:8]}"
    print(root, flush=True)
    logs = [root / role / "play.log" for role in ("host", "guest")]
    procs = []

    def start(index, url):
        path = logs[index]
        path.parent.mkdir(parents=True)
        args = [str(exe), "fps", url, *NULL_RHI_ARGS, CAP_FPS, LOG_EVERY, "-nosound", "-unattended",
                f"-UserDir={path.parent.as_posix()}", f"-abslog={path.as_posix()}", "-ExecCmds=rixe.test.warmup"]
        if not index:
            args += [f"-port={port}", OVERRIDE.format("TimeLimit", 20 if late else 10)]
        procs.append(subprocess.Popen(args))

    try:
        start(0, MAPS[arena] + "?listen" + ("?GunGame" if gun else ""))
        marker = "Warmup released" if late else "Warmup start"
        if not wait_for(lambda: marker in text(logs[0]), 90, *procs):
            raise RuntimeError("no host")
        start(1, f"127.0.0.1:{port}")
        if not wait_for(lambda: all(len(re.findall("Practice live=1 .* temp=0", text(p).rsplit(
                "SeamlessTravel finished", 1)[-1])) >= 7 for p in logs) and len(END.findall(text(logs[0]))) == 2, 100, *procs):
            raise RuntimeError("no second start")
        verify([text(p) for p in logs], gun)
    finally:
        for p in reversed(procs):
            if p.poll() is None:
                p.terminate()
            p.wait(timeout=15)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--map", choices=MAPS, default="arena")
    parser.add_argument("--gun", action="store_true")
    parser.add_argument("--late", action="store_true")
    parser.add_argument("--port", type=int, default=7881)
    args = parser.parse_args()
    run(args.build.resolve(), args.map, args.gun, args.port, args.late)

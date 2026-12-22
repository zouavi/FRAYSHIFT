#!/usr/bin/env python3
"""Field-of-view test: default, range, saving and real screen shapes, in a packaged Development build (Windows).

Runs the game a few times in a small window, one after the other, all with one empty user directory, so each run
starts from what the previous one saved. `rixe.test.fov` logs the saved value and what the screen really shows.

  1. a new player starts at 70;
  2. 120 is set and saved as the menu does; 3. the next start still has 120, aiming narrows the view and releasing
     the button gives it back;
  4. a 21:9 and a 4:3 window show the same height as 16:9 (wider screens only see more at the sides);
  5. 200 is brought back to 120 and 10 to 70; at 70 aiming still narrows the view and releasing gives it back.

The windows show briefly on the desktop: a hidden renderer (-nullrhi) has no real view to measure.

Example:
  python Tools/fov_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from match_rules_test import CAP_FPS, MAP, text, wait_for

LINE = re.compile(r"rixe\.test\.fov: value ([\d.]+), camera ([\d.]+), sideways ([\d.]+), height ([\d.]+), screen (\d+)x(\d+)")
WIDE, ULTRAWIDE, SQUARE = (960, 540), (1260, 540), (720, 540)
READ = "rixe.test.after 3 rixe.test.fov"
AIM = ["rixe.test.after 4 Input.+key RightMouseButton 1", "rixe.test.after 6 rixe.test.fov",
       "rixe.test.after 6.5 Input.-key RightMouseButton", "rixe.test.after 8.5 rixe.test.fov"]
# name, window, commands, number of values to read
RUNS = [
    ("new_player", WIDE, [READ, "rixe.test.after 4 rixe.test.fov 120"], 2),
    ("wide", WIDE, [READ, *AIM], 3),
    ("ultrawide", ULTRAWIDE, [READ], 1),
    ("square", SQUARE, [READ, "rixe.test.after 4 rixe.test.fov 200", "rixe.test.after 5 rixe.test.fov 10"], 3),
    ("after_low", WIDE, [READ, *AIM], 3),
]


def views(log: str) -> list[dict[str, float]]:
    """Every measure of one run, in order."""
    names = ("value", "camera", "sideways", "height", "width", "lines")
    return [dict(zip(names, map(float, m.groups()))) for m in LINE.finditer(log)]


def near(a: float, b: float, margin: float = 0.5) -> bool:
    return abs(a - b) <= margin


def check(runs: dict[str, list[dict[str, float]]]) -> dict[str, bool]:
    """The rules on the measures of the runs of RUNS; a run with missing measures fails them all."""
    if any(len(runs.get(name, [])) != number for name, _, _, number in RUNS):
        return {"every_measure_made": False}
    new, wide, ultra, square, last = (runs[name] for name, _, _, _ in RUNS)
    shapes = {name: size[0] / size[1] for name, size, _, _ in RUNS}
    return {
        "every_measure_made": True,
        "window_shapes": all(near(v["width"] / v["lines"], shapes[name], 0.02) for name in shapes for v in runs[name]),
        "new_player_70": near(new[0]["value"], 70) and near(new[0]["sideways"], 70),
        "120_kept_after_a_restart": near(wide[0]["value"], 120) and near(wide[0]["sideways"], 120),
        "aiming_narrows": wide[1]["sideways"] < wide[0]["sideways"] - 5,
        "aiming_off_restores": near(wide[2]["sideways"], wide[0]["sideways"]),
        "same_height_on_21_9": near(ultra[0]["height"], wide[0]["height"]),
        "same_height_on_4_3": near(square[0]["height"], wide[0]["height"]),
        "wider_screen_sees_more_sideways": ultra[0]["sideways"] > wide[0]["sideways"] > square[0]["sideways"],
        "200_becomes_120": near(square[1]["value"], 120),
        "aiming_narrows_at_70": last[1]["sideways"] < last[0]["sideways"] - 5,
        "aiming_off_restores_at_70": near(last[2]["sideways"], last[0]["sideways"]),
        "10_becomes_70": near(square[2]["value"], 70) and near(last[0]["value"], 70) and near(last[0]["sideways"], 70),
    }


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", type=Path, required=True, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=120, help="Seconds allowed for each run (default 120)")
    ap.add_argument("--tag", default="fov", help="Log file prefix")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if "fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True, text=True).stdout:
        print("FAILED: another fps.exe is already running; wait for it to finish (one Unreal process at a time)", file=sys.stderr)
        return 2
    user = Path(tempfile.mkdtemp(prefix="rixe-fov-"))
    runs: dict[str, list[dict[str, float]]] = {}
    for name, (width, height), commands, number in RUNS:
        log = args.build / "fps" / "Saved" / "Logs" / f"{args.tag}_{name}.log"
        log.unlink(missing_ok=True)
        game = subprocess.Popen([str(exe), "fps", MAP, "-windowed", f"-ResX={width}", f"-ResY={height}", "-WinX=40", "-WinY=40",
                                 CAP_FPS, "-nosound", "-unattended", f"-abslog={log}", f"-UserDir={user}",
                                 "-ExecCmds=" + ",".join(commands)])
        try:
            wait_for(lambda: len(views(text(log))) >= number, args.timeout, game)
        finally:
            if game.poll() is None:
                subprocess.run(["taskkill", "/PID", str(game.pid), "/T", "/F"], capture_output=True)
                game.wait(30)
        runs[name] = views(text(log))
        for v in runs[name]:
            print(f"  {name}: " + ", ".join(f"{k} {n:g}" for k, n in v.items()))
    checks = check(runs)
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    ok = all(checks.values())
    print("PASSED" if ok else "FAILED", f"(logs: {args.build / 'fps' / 'Saved' / 'Logs'}, {args.tag}_*.log)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

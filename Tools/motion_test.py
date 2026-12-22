#!/usr/bin/env python3
"""Reduced movement of the weapon on the screen (spec 75.3), in a packaged Development build (Windows).

Runs the game twice in a small window with one empty user directory. `rixe.test.tap` holds the forward key and
`rixe.test.motion` logs how far the arms, the camera and the hand moved meanwhile.

  1. first run: walking moves the arms with the normal choice, not with the reduced one, at the same speed;
  2. second run: the choice is still "reduced".

The camera's own movement is printed: this option must never change it, only what is drawn in front of it.
The windows show briefly on the desktop.

Example:
  python Tools/motion_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from match_rules_test import CAP_FPS, MAP, text, wait_for

LINE = re.compile(r"rixe\.test\.motion: reduced ([01]), speed (\d+), arms ([\d.]+) cm ([\d.]+) deg, "
                  r"camera ([\d.]+) cm, hand in view ([\d.]+) cm")
STILL = 0.05     # cm and degrees: the arms don't move
# There and back, never into a wall; the choice changes while the player stands, so the measure holds only the new one.
RUNS = [("first", ["tap W 3", "motion 0 2", "motion 1 3", "tap S 2.5"], (3, 3.5, 7, 7.5)),
        ("second", ["tap W 3", "motion"], (3, 3.5))]


def lines(log: str) -> list[tuple[float, ...]]:
    """(reduced, speed, arms cm, arms degrees, camera cm, hand cm) of every line, in order."""
    return [tuple(map(float, m.groups())) for m in LINE.finditer(log)]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", type=Path, required=True, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=120, help="Seconds allowed for each run (default 120)")
    ap.add_argument("--tag", default="motion", help="Log file prefix")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if "fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True, text=True).stdout:
        print("FAILED: another fps.exe is already running; wait for it to finish (one Unreal process at a time)", file=sys.stderr)
        return 2
    user = Path(tempfile.mkdtemp(prefix="rixe-motion-"))
    seen: list[tuple[float, ...]] = []
    for name, commands, times in RUNS:
        log = args.build / "fps" / "Saved" / "Logs" / f"{args.tag}_{name}.log"
        log.unlink(missing_ok=True)
        wanted = sum(c.startswith("motion") for c in commands)
        game = subprocess.Popen([str(exe), "fps", MAP, "-windowed", "-ResX=960", "-ResY=540", "-WinX=40", "-WinY=40",
                                 CAP_FPS, "-nosound", "-unattended", f"-abslog={log}", f"-UserDir={user}",
                                 "-ExecCmds=" + ",".join(f"rixe.test.after {t:g} rixe.test.{c}" for t, c in zip(times, commands))])
        try:
            wait_for(lambda: len(lines(text(log))) >= wanted, args.timeout, game)
        finally:
            if game.poll() is None:
                subprocess.run(["taskkill", "/PID", str(game.pid), "/T", "/F"], capture_output=True)
                game.wait(30)
        found = lines(text(log))[:wanted]
        for line in found:
            print("  %s: reduced %d, speed %.0f, arms %.2f cm %.2f deg, camera %.2f cm, hand in view %.2f cm" % (name, *line))
        if len(found) < wanted:
            print(f"FAILED: {len(found)} of {wanted} measures in the {name} run (log: {log})")
            return 1
        seen += found
    normal, reduced, later = seen
    checks = {
        "normal at first start, the arms move while walking": normal[0] == 0 and normal[1] > 300 and normal[3] > 0.3,
        "reduced: walking no longer moves the arms": reduced[0] == 1 and reduced[1] > 300 and max(reduced[2:4]) < STILL,
        "the choice is kept in the next run": later[0] == 1 and later[1] > 300 and max(later[2:4]) < STILL,
    }
    for label, good in checks.items():
        print(f"  {'ok ' if good else 'BAD'} {label}")
    ok = all(checks.values())
    print("PASSED" if ok else "FAILED", f"(logs: {args.build / 'fps' / 'Saved' / 'Logs'}, {args.tag}_*.log)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

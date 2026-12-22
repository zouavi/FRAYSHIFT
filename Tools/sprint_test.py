#!/usr/bin/env python3
"""Sprint test: "hold the key" and "one press" (spec 22.3), in a packaged Development build (Windows).

Runs the game twice in a small window with one empty user directory. `rixe.test.tap` presses keys like a player and
`rixe.test.sprint` logs what the character does.

  1. first run, default choice: a short press on the sprint key does not keep the sprint; with "one press" chosen, the
     same short press keeps it, a second press ends it, a shot ends it, and standing still ends it;
  2. second run: the choice is still "one press" and works.

The windows show briefly on the desktop.

Example:
  python Tools/sprint_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from match_rules_test import CAP_FPS, MAP, text, wait_for

LINE = re.compile(r"rixe\.test\.sprint: one press ([01]), held for the player ([01]), sprinting ([01]), speed (\d+)")


def at(seconds: float, command: str) -> str:
    return f"rixe.test.after {seconds:g} rixe.test.{command}"


FORWARD = "tap W"
# name, commands, expected (one press, held, sprinting) of each line in order
RUNS = [
    ("first", [
        at(3, FORWARD + " 6"),
        at(4, "tap LeftShift 0.3"), at(4.2, "sprint"), at(5.5, "sprint"),    # held key: sprints only while down
        at(6, "sprint 1"), at(6.5, "tap LeftShift"), at(8, "sprint"),        # one press: still sprinting
        at(8.2, "tap LeftShift"), at(8.7, "sprint"),                         # second press: over
        at(10, FORWARD + " 6"), at(10.5, "tap LeftShift"), at(11.5, "sprint"),
        at(11.7, "tap LeftMouseButton"), at(12.5, "sprint"),                 # a shot ends it
        at(13, "tap LeftShift"), at(14, "sprint"), at(17.5, "sprint"),       # forward let go at 16 s: over
    ], [(0, 0, 1), (0, 0, 0), (1, 0, 0), (1, 1, 1), (1, 0, 0), (1, 1, 1), (1, 0, 0), (1, 1, 1), (1, 0, 0)]),
    ("second", [
        at(3, FORWARD + " 4"), at(3.5, "sprint"), at(4, "tap LeftShift"), at(5.5, "sprint"),
    ], [(1, 0, 0), (1, 1, 1)]),
]


def states(log: str) -> list[tuple[int, ...]]:
    """(one press, held, sprinting, speed) of every line, in order."""
    return [tuple(map(int, m.groups())) for m in LINE.finditer(log)]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", type=Path, required=True, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=120, help="Seconds allowed for each run (default 120)")
    ap.add_argument("--tag", default="sprint", help="Log file prefix")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if "fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True, text=True).stdout:
        print("FAILED: another fps.exe is already running; wait for it to finish (one Unreal process at a time)", file=sys.stderr)
        return 2
    user = Path(tempfile.mkdtemp(prefix="rixe-sprint-"))
    ok = True
    for name, commands, expected in RUNS:
        log = args.build / "fps" / "Saved" / "Logs" / f"{args.tag}_{name}.log"
        log.unlink(missing_ok=True)
        game = subprocess.Popen([str(exe), "fps", MAP, "-windowed", "-ResX=960", "-ResY=540", "-WinX=40", "-WinY=40",
                                 CAP_FPS, "-nosound", "-unattended", f"-abslog={log}", f"-UserDir={user}",
                                 "-ExecCmds=" + ",".join(commands)])
        try:
            wait_for(lambda: len(states(text(log))) >= len(expected), args.timeout, game)
        finally:
            if game.poll() is None:
                subprocess.run(["taskkill", "/PID", str(game.pid), "/T", "/F"], capture_output=True)
                game.wait(30)
        seen = states(text(log))
        for i, wanted in enumerate(expected):
            got = seen[i] if i < len(seen) else None
            good = got is not None and got[:3] == wanted
            ok &= good
            print(f"  {name} {i + 1}: {'ok' if good else 'BAD'}, expected {wanted}, got {got}")
    print("PASSED" if ok else "FAILED", f"(logs: {args.build / 'fps' / 'Saved' / 'Logs'}, {args.tag}_*.log)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Keys tab test: shared keys and default keys of one action (spec 32.2), in a packaged Development build (Windows).

Runs the game three times in a small window with one empty user directory. `rixe.test.keys` opens the menu on its keys
tab, chooses a key or clicks a "Defaut" button, then logs what the tab shows.

  1. first run: the shipped keys do not clash; "reload" takes the key of "interact", then "jump" takes the key of the
     score table: every action concerned is marked, the changed ones have their button, and the warning names them;
  2. second run: the same warning is there again; each button gives back the keys of its own action only;
  3. third run: nothing is marked any more.

The windows show briefly on the desktop.

Example:
  python Tools/keys_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from match_rules_test import CAP_FPS, MAP, text, wait_for

LINE = re.compile(r"rixe\.test\.keys: shown ([01]), shared \[([^\]]*)\], changed \[([^\]]*)\], box \[([^\]]*)\], note \[([^\r\n]*)\]")


def at(seconds: float, command: str = "") -> str:
    return f"rixe.test.after {seconds:g} rixe.test.keys {command}".rstrip()


NOTHING = (set(), set(), 0)
BOTH = ({"Reload", "Interact", "Jump"}, {"Reload", "Jump"}, 2)
# name, commands, expected (marked actions, actions with a button, keys named by the warning, key in the box of the action just changed)
RUNS = [
    ("first", [at(3), at(5, "Reload E"), at(7, "Jump Tab")],
     [(*NOTHING, ""), ({"Reload", "Interact"}, {"Reload"}, 1, "E"), (*BOTH, "Tab")]),
    ("second", [at(3), at(5, "Reload default"), at(7, "Jump default")],
     [(*BOTH, ""), ({"Jump"}, {"Jump"}, 1, "R"), (*NOTHING, "SpaceBar")]),
    ("third", [at(3)], [(*NOTHING, "")]),
]


def states(log: str) -> list[tuple[str, set[str], set[str], int, str]]:
    """(tab shown, marked actions, actions with a button, keys named by the warning, key in the box) of every line, in order."""
    return [(m[1], set(m[2].split()), set(m[3].split()), m[5].count(" | "), m[4]) for m in LINE.finditer(log)]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", type=Path, required=True, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=120, help="Seconds allowed for each run (default 120)")
    ap.add_argument("--tag", default="keys", help="Log file prefix")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if "fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True, text=True).stdout:
        print("FAILED: another fps.exe is already running; wait for it to finish (one Unreal process at a time)", file=sys.stderr)
        return 2
    user = Path(tempfile.mkdtemp(prefix="rixe-keys-"))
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
            good = got is not None and got == ("1", *wanted)
            ok &= good
            print(f"  {name} {i + 1}: {'ok' if good else 'BAD'}, expected {wanted}, got {got}")
    print("PASSED" if ok else "FAILED", f"(logs: {args.build / 'fps' / 'Saved' / 'Logs'}, {args.tag}_*.log)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

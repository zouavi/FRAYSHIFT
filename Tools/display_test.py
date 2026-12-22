#!/usr/bin/env python3
"""Display-change test: a new window mode or size is only tried, in a packaged Development build (Windows).

Runs the game a few times, one after the other, all with one empty user directory, so each run starts from what the
previous one saved. `rixe.test.display` does what the graphics screen does and logs the display and the saved settings.

  1. a larger window without an answer: the old one is back after 15 s;
  2. another size is kept; 3. the next start, without any size on the command line, still has it;
     then borderless is tried and the game is killed during the wait;
  4. the next start has the old window again and says so;
  5. exclusive fullscreen is tried and refused: the window is back.

The windows show briefly on the desktop, and the last run fills the screen for a few seconds.

Example:
  python Tools/display_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import ctypes
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from match_rules_test import CAP_FPS, MAP, text, wait_for

LINE = re.compile(r"rixe\.test\.display: screen (\w+ \d+ \d+), settings (\w+ \d+ \d+), waiting ([01])")
RESTORED = "Display: the last run ended during an attempt, old display back"
START, LARGER, KEPT = "windowed 1280 720", "windowed 1600 900", "windowed 1024 768"
WINDOW = ["-windowed", "-ResX=1280", "-ResY=720", "-WinX=40", "-WinY=40"]


def after(seconds: float, what: str = "") -> str:
    return f"rixe.test.after {seconds:g} rixe.test.display {what}".rstrip()


def runs(screen: str) -> list[tuple[str, list[str], list[str], int]]:
    """Name, window arguments, commands and number of measures; `screen` is the size of the desktop, "1920 1080"."""
    return [
        ("no_answer", WINDOW, [after(4), after(5, LARGER), after(8), after(23)], 4),
        ("keep", WINDOW, [after(4, KEPT), after(6, "keep"), after(8)], 3),
        ("restart", [], [after(4), after(5, f"borderless {screen}"), after(9)], 3),
        ("after_stop", [], [after(4)], 1),
        ("refuse", [], [after(4, f"fullscreen {screen}"), after(8), after(9, "revert"), after(12)], 4),
    ]


def states(log: str) -> list[tuple[str, str, bool]]:
    """Every measure of one run, in order: what the screen has, what is saved, whether an answer is awaited."""
    return [(m[1], m[2], m[3] == "1") for m in LINE.finditer(log)]


def check(logs: dict[str, str], screen: str) -> dict[str, bool]:
    """The rules on the logs of the runs; a run with missing measures fails them all."""
    seen = {name: states(logs.get(name, "")) for name, *_ in runs(screen)}
    if any(len(seen[name]) != number for name, _, _, number in runs(screen)):
        return {"every_measure_made": False}
    silent, keep, restart, stopped, refuse = (seen[name] for name, *_ in runs(screen))
    return {
        "every_measure_made": True,
        "starts_in_the_window": silent[0] == (START, silent[0][1], False),
        "attempt_is_shown": silent[2][0] == LARGER and silent[2][2],
        "attempt_is_not_saved": silent[2][1] == START,
        "no_answer_brings_the_old_one_back": silent[3] == (START, START, False),
        "kept_is_saved": keep[2] == (KEPT, KEPT, False),
        "kept_after_a_restart": restart[0] == (KEPT, KEPT, False),
        "borderless_fills_the_screen": restart[2][0] == f"borderless {screen}" and restart[2][2],
        "old_one_after_a_stop": stopped[0] == (KEPT, KEPT, False) and RESTORED in logs["after_stop"],
        "no_repair_on_a_normal_start": not any(RESTORED in logs[name] for name in logs if name != "after_stop"),
        "fullscreen_is_shown": refuse[1][0] == f"fullscreen {screen}" and refuse[1][2],
        "refused_brings_the_old_one_back": refuse[3] == (KEPT, KEPT, False),
    }


def desktop() -> str:
    """The size of the main screen in real pixels."""
    ctypes.windll.user32.SetProcessDPIAware()
    return " ".join(str(ctypes.windll.user32.GetSystemMetrics(i)) for i in (0, 1))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", type=Path, required=True, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=120, help="Seconds allowed for each run (default 120)")
    ap.add_argument("--tag", default="display", help="Log file prefix")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if "fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True, text=True).stdout:
        print("FAILED: another fps.exe is already running; wait for it to finish (one Unreal process at a time)", file=sys.stderr)
        return 2
    user = Path(tempfile.mkdtemp(prefix="rixe-display-"))
    screen = desktop()
    logs: dict[str, str] = {}
    for name, window, commands, number in runs(screen):
        log = args.build / "fps" / "Saved" / "Logs" / f"{args.tag}_{name}.log"
        log.unlink(missing_ok=True)
        game = subprocess.Popen([str(exe), "fps", MAP, *window, CAP_FPS, "-nosound", "-unattended", f"-abslog={log}",
                                 f"-UserDir={user}", "-ExecCmds=" + ",".join(commands)])
        try:
            wait_for(lambda: len(states(text(log))) >= number, args.timeout, game)
        finally:
            if game.poll() is None:
                subprocess.run(["taskkill", "/PID", str(game.pid), "/T", "/F"], capture_output=True)
                game.wait(30)
        logs[name] = text(log)
        for shown, saved, waiting in states(logs[name]):
            print(f"  {name}: screen {shown}, saved {saved}{', waiting' if waiting else ''}")
    checks = check(logs, screen)
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    ok = all(checks.values())
    print("PASSED" if ok else "FAILED", f"(logs: {args.build / 'fps' / 'Saved' / 'Logs'}, {args.tag}_*.log)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

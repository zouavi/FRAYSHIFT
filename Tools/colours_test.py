#!/usr/bin/env python3
"""Team colours test (spec 88): palettes, saving and privacy, in a packaged Development build (Windows).

`rixe.test.colours` chooses colours the way the menu does, then logs the colours the characters, the overhead bars and
the team labels of the HUD really have. The expected colours are written here, not read from the game.

  1. alone among bots: a new player has the official colours; each palette and a custom pair colour allies and enemies;
     a pair too close to tell apart is refused and the official colours stay; the official choice restores everything;
  2. the game starts again, with the saved palette, as a client of a second game that keeps the official colours: the
     client sees its palette from its own team's side, and the host sees no change.

An enemy's bar only shows for a few seconds after a hit, so every player also shoots (`rixe.test.aim`): the build must be
made with `-ubtargs="-ProjectDefine:RIXE_TEST_AIM=1"` (Tools/package_test_build.ps1). A bar that is not shown keeps the
colour of its last use: a palette repaints it too, but with the official colours it is not judged. When everything is
right but no hurt enemy came in sight of a player, the verdict is INCONCLUSIVE (exit code 3): run it again.

Example:
  python Tools/colours_test.py --build D:/RIXE_Builds/dev-<sha>-aim/Windows --map depot
"""
from __future__ import annotations

import argparse
import colorsys
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from match_rules_test import CAP_FPS, MAP, text, wait_for, NULL_RHI_ARGS

MAPS = {"arena": MAP, "depot": "/Game/Rixe/Maps/Lvl_RixeDepot"}
REPORT = re.compile(r"Report: world=\d+ mode=(alone|host|client) map=(\S+) time=\d+ pawn=(\S+)")

LINE = re.compile(r"rixe\.test\.colours: (alone|host|client), preset (\d+), active ([01]), team ([01]); "
                  r"ally bodies \[(.*?)\] bars \[(.*?)\] hidden \[(.*?)\]; "
                  r"enemy bodies \[(.*?)\] bars \[(.*?)\] hidden \[(.*?)\]; "
                  r"TxtTeam \[(.*?)\] LblRed \[(.*?)\] LblBlue \[(.*?)\]")
PARTS = ("ally", "ally_bars", "ally_hidden", "enemy", "enemy_bars", "enemy_hidden", "TxtTeam", "LblRed", "LblBlue")
Colour = tuple[float, float, float]
RED, BLUE = (0.85, 0.07, 0.05), (0.05, 0.22, 0.95)
BAR_ALLY, BAR_ENEMY = (0.08, 0.8, 0.16), (1.0, 0.1, 0.06)
PALETTES = {1: (BLUE, (0.95, 0.45, 0.0)), 2: (BLUE, (0.9, 0.72, 0.0)), 3: ((0.0, 0.6, 0.65), (0.9, 0.05, 0.25))}
CUSTOM = (120, 330)   # two hues that are easy to tell apart
TOO_CLOSE = (30, 35)  # refused
# The readings of the first game, in order: what is asked, or None for a simple look.
ASKED = [None, "1", "2", "3", f"4 {CUSTOM[0]} {CUSTOM[1]}", f"4 {TOO_CLOSE[0]} {TOO_CLOSE[1]}", "0", "3"]
SAVED = 3             # the last one, found again by the second game
BARS = ("ally_bars", "enemy_bars")
SHOOT = "rixe.test.aim 600"


def readings(log: str) -> list[dict]:
    """Every reading of one log, in order; each part is the set of the different colours seen."""
    found = []
    for m in LINE.finditer(log):
        one = {"mode": m.group(1), "preset": int(m.group(2)), "active": m.group(3) == "1", "team": int(m.group(4))}
        for name, value in zip(PARTS, m.groups()[4:]):
            one[name] = [tuple(map(float, c.split("/"))) for c in re.findall(r"([\d.]+/[\d.]+/[\d.]+) x\d+", value)]
        found.append(one)
    return found



def map_verified(log: str, mode: str, map_name: str) -> bool:
    """The selected map really ran for this role, not just a successful colour log."""
    expected = MAPS[map_name].rsplit("/", 1)[-1]
    seen = [map_value for role, map_value, pawn in REPORT.findall(log)
            if role == mode and pawn != "none"]
    return bool(seen) and all(value == expected for value in seen)


def near(seen: list[Colour], wanted: Colour) -> bool:
    """All of them the wanted colour (the log has two decimals); there may be none."""
    return all(abs(a - b) < 0.011 for colour in seen for a, b in zip(colour, wanted))


def only(seen: list[Colour], wanted: Colour) -> bool:
    """At least one, and all of them the wanted colour."""
    return bool(seen) and near(seen, wanted)


def shows(reading: dict, pair: tuple[Colour, Colour]) -> bool:
    """The whole screen follows the pair, from the side of the player's own team, bars that are not shown included."""
    ally, enemy = pair
    red, blue = (ally, enemy) if reading["team"] == 0 else (enemy, ally)
    wanted = {"ally": ally, "enemy": enemy, "TxtTeam": ally, "LblRed": red, "LblBlue": blue}
    return (reading["active"] and all(only(reading[part], colour) for part, colour in wanted.items())
            and only(reading["ally_bars"] + reading["ally_hidden"], ally)
            and only(reading["enemy_bars"] + reading["enemy_hidden"], enemy))


def official(reading: dict) -> bool:
    """Red and blue belong to the teams, and the bars that are shown are green for an ally, red for an enemy."""
    own, other = (RED, BLUE) if reading["team"] == 0 else (BLUE, RED)
    return (not reading["active"] and only(reading["ally"], own) and only(reading["enemy"], other)
            and near(reading["ally_bars"], BAR_ALLY) and near(reading["enemy_bars"], BAR_ENEMY))


def custom(hues: tuple[int, int]) -> tuple[Colour, Colour]:
    ally, enemy = (colorsys.hsv_to_rgb(hue / 360, 0.94, 0.9) for hue in hues)
    return ally, enemy


def check(alone: list[dict], host: list[dict], client: list[dict]) -> dict[str, bool]:
    """The rules on the readings of the two games; a missing reading fails them all."""
    if len(alone) != len(ASKED) or not host or not client:
        return {"every_reading_made": False}
    labels = ("TxtTeam", "LblRed", "LblBlue")
    first, back = alone[0], alone[6]
    return {
        "every_reading_made": True,
        "new_player_official": first["preset"] == 0 and official(first) and all(first[name] for name in labels),
        "palette_1": alone[1]["preset"] == 1 and shows(alone[1], PALETTES[1]),
        "palette_2": alone[2]["preset"] == 2 and shows(alone[2], PALETTES[2]),
        "palette_3": alone[3]["preset"] == 3 and shows(alone[3], PALETTES[3]),
        "custom_pair": alone[4]["preset"] == 4 and shows(alone[4], custom(CUSTOM)),
        "close_pair_refused": alone[5]["preset"] == 4 and official(alone[5]),
        "official_restored": back["preset"] == 0 and official(back) and all(back[name] == first[name] for name in labels),
        "kept_after_a_restart": all(r["preset"] == SAVED for r in client),
        "client_sees_its_choice": all(shows(r, PALETTES[SAVED]) for r in client),
        "host_unchanged": all(r["preset"] == 0 and official(r) for r in host),
        # Without a bar on screen for each side, the checks above would say nothing about the bars.
        "official_bars_seen": all(any(r[part] for r in (first, alone[5], back, *host)) for part in BARS),
        "client_bars_seen": all(any(r[part] for r in client) for part in BARS),
    }


def verdict(checks: dict[str, bool], *games: list[dict]) -> tuple[str, int]:
    """INCONCLUSIVE when nothing is wrong but no hurt enemy was ever in sight; the bars of teammates always show."""
    wrong = {name for name, ok in checks.items() if not ok}
    if not wrong:
        return "PASSED", 0
    if wrong <= {"official_bars_seen", "client_bars_seen"} and all(any(r["ally_bars"] for r in game) for game in games):
        return "INCONCLUSIVE: no hurt enemy came in sight, run it again", 3
    return "FAILED", 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", type=Path, required=True, help="Packaged Windows folder containing fps.exe (RIXE_TEST_AIM=1)")
    ap.add_argument("--map", choices=MAPS, default="arena", help="Map to test (default Arena)")
    ap.add_argument("--out", type=Path, help="New folder for isolated logs and synthetic profiles")
    ap.add_argument("--timeout", type=int, default=120, help="Seconds allowed for each step (default 120)")
    ap.add_argument("--port", type=int, default=7793, help="Host port (default 7793)")
    ap.add_argument("--tag", default="colours", help="Log file prefix")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; wait for it to finish (one Unreal process at a time)", file=sys.stderr)
        return 2
    if args.out:
        root = args.out.resolve()
        if root.exists():
            ap.error("--out must be a new folder")
        root.mkdir(parents=True)
        log_root = root
    else:
        root = Path(tempfile.mkdtemp(prefix="rixe-colours-"))
        log_root = args.build / "fps" / "Saved" / "Logs"
    logs = {name: log_root / f"{args.tag}_{name}.log" for name in ("alone", "host", "client")}
    selected_map = MAPS[args.map]
    player, other = root / "player", root / "other"
    for user in (player, other):
        user.mkdir()
    for log in logs.values():
        log.unlink(missing_ok=True)

    def start(name: str, place: str, user: Path, commands: list[str], *more: str) -> subprocess.Popen:
        return subprocess.Popen([str(exe), "fps", place, *more, CAP_FPS, *NULL_RHI_ARGS, "-nosound", "-unattended",
                                 f"-abslog={logs[name]}", f"-UserDir={user}", "-ExecCmds=" + ",".join(commands)])

    def seen(name: str) -> list[dict]:
        return [r for r in readings(text(logs[name])) if r["mode"] == name]

    running: list[subprocess.Popen] = []
    try:
        running.append(start("alone", selected_map, player, [SHOOT, "rixe.test.report 2", *(f"rixe.test.after {4 + 2 * i} rixe.test.colours {asked or ''}".strip()
                                                            for i, asked in enumerate(ASKED))]))
        wait_for(lambda: len(seen("alone")) >= len(ASKED), args.timeout, *running)
        stop(running)
        # The delays count from the first character, before the client joins: look often, keep what was seen in the match.
        looks = [SHOOT, "rixe.test.report 2", *(f"rixe.test.after {s} rixe.test.colours" for s in range(4, 91, 3))]
        running.append(start("host", f"{selected_map}?listen", other, looks, f"-port={args.port}"))
        if wait_for(lambda: seen("host"), args.timeout, *running):
            running.append(start("client", f"127.0.0.1:{args.port}", player, looks))
            if wait_for(lambda: len(seen("client")) >= 3, args.timeout, *running):
                both = len(seen("host"))
                wait_for(lambda: len(seen("host")) > both, 10, *running)  # one more look while both are in the match
                wait_for(lambda: all(any(r[part] for r in seen(name)) for name in ("host", "client") for part in BARS),
                         60, *running)  # until each has seen the bar of a teammate and of a hurt enemy
        time.sleep(1)
    finally:
        stop(running)
    found = {name: seen(name) for name in logs}
    for name, list_ in found.items():
        for r in list_:
            print(f"  {name}: preset {r['preset']} active {r['active']} team {r['team']} " + " ".join(f"{p}={r[p]}" for p in PARTS))
    checks = check(found["alone"], found["host"], found["client"])
    checks["expected_map"] = all(map_verified(text(log), role, args.map) for role, log in logs.items())
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    said, code = verdict(checks, *found.values())
    print(said, f"(map: {args.map}; logs: {log_root}, {args.tag}_*.log)")
    return code


def stop(running: list[subprocess.Popen]) -> None:
    while running:
        game = running.pop()
        if game.poll() is None:
            subprocess.run(["taskkill", "/PID", str(game.pid), "/T", "/F"], capture_output=True)
            game.wait(30)


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Personal statistics in real packaged matches: history, career counters, export and game restart (Windows).

Needs a build with the test aim (RIXE_TEST_AIM=1), never published. A listen host and a loopback client keep the same
two user directories through five starts of the game:

  arena   two team matches in a row on Arena (restart between them), then both processes are killed during the third;
  depot   one team match on Depot (another map, the game was started again);
  gungame one Gun Game match on Arena with a two-weapon ladder;
  left    a team match that nobody finishes: the client disconnects, then the host quits;
  pages   the host alone: "Mes donnees" with its export, the match history page and the sound output check.

Checked for each player, from the files of the game and its own log:
  * Matches.txt holds exactly the matches the log said were finished, in order, and nothing for the interrupted ones;
  * map, mode, side, result, kills, deaths, assists and contribution are those of the final scoreboard, and both
    players agree on the result of the match;
  * matches, wins, losses, draws and contribution of the career are the sums of the team rows; XP follows the approved
    formula; the Gun Game rows are counted in the gungame_* counters only;
  * the readable export repeats the rows and the totals per map of the history.

It proves loopback behaviour on one computer, not two computers or the Internet.

Example (PowerShell):
  python Tools/packaged_match_history_test.py --build D:/RIXE_Builds/dev-<sha>-aim/Windows --out D:/logs/history
"""
from __future__ import annotations

import argparse
import csv
import json
import re
import subprocess
import sys
import tempfile
import time
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path

from match_rules_test import CAP_FPS, OVERRIDE, ladder, shorter
from packaged_kill_xp_test import BAD, MAPS, career, text

PORT = 7793
FINISHED = re.compile(r"\[RIXE Matches\] finished: (.+)")
BOARD = re.compile(r"Scoreboard \((?:host|client), red (-?\d+), blue (-?\d+)\):(.*)")
LOCAL = re.compile(r"\[([FRB]) (?:(?!\[[FRB] ).)*? K(\d+) D(\d+) local\](?: step \d+)?(?: assists (\d+) points (\d+))?")
LOCAL_NAME = re.compile(r"\[[FRB] ((?:(?!\[[FRB] ).)*?) K\d+ D\d+ local\]")
SOUND = re.compile(r"output test side=(\d+) voice=(\d) channels=(\d+) level=([\d.]+) muted=(\d)")
TEAM_COUNTERS = ("matches_played", "wins", "losses", "draws", "contribution")


@dataclass(frozen=True)
class Match:
    ended: str
    version: str
    gun_game: bool
    map: str
    side: int | None
    result: str
    kills: int
    deaths: int
    assists: int
    contribution: int | None
    seconds: int
    humans: int
    bots: int
    hosted: bool


def match(fields: list[str]) -> Match:
    """One row of Matches.txt (15 fields, the first one is "m")."""
    if len(fields) != 15 or fields[0] != "m":
        raise ValueError(f"not a match row: {fields}")
    f = fields
    return Match(f[1], f[2], f[3] == "g", f[4], None if f[5] == "-" else int(f[5]), f[6], int(f[7]), int(f[8]), int(f[9]),
                 None if f[10] == "-" else int(f[10]), int(f[11]), int(f[12]), int(f[13]), f[14] == "h")


def finished(log_text: str) -> list[Match]:
    """The matches the game said it recorded. The log writes the tabs as spaces; no field may hold a space."""
    return [match(m[1].strip().split(" ")) for m in FINISHED.finditer(log_text)]


def stored(user: Path) -> list[Match]:
    files = sorted(user.rglob("Matches.txt"))
    if len(files) != 1:
        print(f"{user.name}: Matches.txt files found: {len(files)}")
        return []
    return [match(line.split("\t")) for line in text(files[0]).splitlines() if line.startswith("m\t")]


def final_boards(log_text: str) -> list[tuple[int, int, str, int, int, int, int] | None]:
    """For each finished match: (red, blue, team, kills, deaths, assists, points) of the local player on the first
    scoreboard written after the row was recorded, while the result is still on screen. None: no such line."""
    lines = log_text.splitlines()
    boards = []
    for i, line in enumerate(lines):
        if not FINISHED.search(line):
            continue
        board = next((b for later in lines[i:] if (b := BOARD.search(later))), None)
        local = LOCAL.search(board[3]) if board else None
        boards.append((int(board[1]), int(board[2]), local[1], *(int(v or 0) for v in local.groups()[1:])) if local else None)
    return boards


def row_matches_board(row: Match, board) -> bool:
    if board is None:
        return False
    red, blue, team, kills, deaths, assists, points = board
    if (row.kills, row.deaths) != (kills, deaths):
        return False
    if row.gun_game:
        return team == "F" and row.side is None and row.contribution is None and row.assists == 0
    result = "d" if red == blue else "w" if (red > blue) == (team == "R") else "l"
    return (row.side, row.result, row.assists, row.contribution) == (0 if team == "R" else 1, result, assists, points)


def sums(rows: list[Match]) -> dict[str, int]:
    return {"matches_played": len(rows), "wins": sum(r.result == "w" for r in rows), "losses": sum(r.result == "l" for r in rows),
            "draws": sum(r.result == "d" for r in rows), "contribution": sum(r.contribution or 0 for r in rows)}


def next_match_counts(host_log: str, log_text: str) -> dict[str, int]:
    """Kills and deaths of the local player of `log_text` in the match that began after the last recorded row, from the
    host's log. The processes are stopped a moment after that start, and the career counts at once: the player who
    leaves first right after a hit even gives a kill to the other one (the quit credit)."""
    names = [m[1] for b in BOARD.finditer(log_text) if (m := LOCAL_NAME.search(b[3]))]
    rows = list(FINISHED.finditer(host_log))
    travel = host_log.find("SeamlessTravel to:", rows[-1].end()) if rows else -1
    if not names or travel < 0:
        return {"kills": 0, "deaths": 0}
    name, later = re.escape(names[-1]), host_log[travel:]
    kills = re.findall(rf"LogRixeScore: (?:Death of .+ by {name} \(team \d+\): outcome 0\.|Quit of .+ credited to {name} \()", later)
    return {"kills": len(kills), "deaths": len(re.findall(rf"LogRixeScore: Death of {name} \(team ", later))}


def career_grew(before: dict[str, int], after: dict[str, int], new: list[Match], exact: bool, later: dict[str, int] | None = None) -> bool:
    """Kills and deaths added to the career by a stage against its rows. Not exact when an unfinished match follows them;
    `later` is what the host logged for this player in the first moments of such a match."""
    for name in ("kills", "deaths"):
        key = f"gungame_{name}" if new and new[0].gun_game else name
        grown, rows = after.get(key, 0) - before.get(key, 0), sum(getattr(r, name) for r in new)
        extra = (later or {}).get(name, 0)
        if grown < rows or (exact and grown > rows + extra):
            print(f"career {key} grew by {grown}, rows hold {rows}, next match at most {extra}")
            return False
    return True


def career_checks(role: str, counters: dict[str, int], rows: list[Match]) -> dict[str, bool]:
    team, gun = [r for r in rows if not r.gun_game], [r for r in rows if r.gun_game]
    get = lambda name: counters.get(name, 0)  # noqa: E731 - a counter never written is absent
    expected_xp = 10 * get("kills") + 100 * get("matches_played") + 50 * get("wins")
    print(f"{role}: career={counters}")
    return {
        f"{role}_career_is_sum_of_team_rows": {k: get(k) for k in TEAM_COUNTERS} == sums(team),
        # Kills, deaths and assists of the interrupted matches count in the career, never in the history.
        f"{role}_career_not_below_history": all(get(k) >= sum(getattr(r, k) for r in team) for k in ("kills", "deaths", "assists")),
        f"{role}_xp_formula": get("xp") == expected_xp,
        f"{role}_gun_game_apart": {k: get(f"gungame_{k}") for k in ("matches_played", "wins", "losses")}
        == {k: v for k, v in sums(gun).items() if k in ("matches_played", "wins", "losses")}
        and get("gungame_kills") >= sum(r.kills for r in gun),
        f"{role}_no_gun_game_xp": "gungame_xp" not in counters and "gungame_contribution" not in counters,
    }


def export_checks(folder: Path, rows: list[Match]) -> dict[str, bool]:
    """The three files of the readable export against the history they were made from."""
    lists, documents = sorted(folder.glob("*-parties.csv")), sorted(folder.glob("*.json"))
    if len(lists) != 1 or len(documents) != 1:
        return {"export_three_files": False}
    mode = {False: "team_deathmatch", True: "gun_game"}
    side = {None: "", 0: "red", 1: "blue"}
    result = {"w": "win", "l": "loss", "d": "draw"}
    blank = lambda value: "" if value is None else str(value)  # noqa: E731
    wanted = [(mode[r.gun_game], r.map, side[r.side], result[r.result], str(r.kills), str(r.deaths),
               "" if r.gun_game else str(r.assists), blank(r.contribution)) for r in rows]
    columns = ("mode", "map", "side", "result", "kills", "deaths", "assists", "contribution")
    with lists[0].open(encoding="utf-8-sig", newline="") as lines:
        from_csv = [tuple(row[c] for c in columns) for row in csv.DictReader(lines)]
    document = json.loads(documents[0].read_text(encoding="utf-8-sig"))
    from_json = [tuple(blank(row[c]) for c in columns) for row in document["matches"]]
    totals: dict[tuple[str, str], Counter] = defaultdict(Counter)
    for r in rows:
        totals[(r.map, mode[r.gun_game])].update({"matches": 1, "wins": r.result == "w", "losses": r.result == "l",
                                                  "draws": r.result == "d", "kills": r.kills, "deaths": r.deaths})
    exported = {(t["map"], t["mode"]): {k: t[k] for k in ("matches", "wins", "losses", "draws", "kills", "deaths")} for t in document["map_totals"]}
    return {
        "export_three_files": len(list(folder.iterdir())) == 3,
        "export_csv_rows": sorted(from_csv) == sorted(wanted),
        "export_json_rows": sorted(from_json) == sorted(wanted),
        "export_map_totals": exported == {k: dict(v) for k, v in totals.items()},
    }


def page_checks(log_text: str, rows: list[Match]) -> dict[str, bool]:
    """What the history page and the output check said."""
    said = re.search(r"rixe\.test\.matches: totals: (.*)", log_text)
    shown = re.search(r"rixe\.test\.matches: list: (.*)", log_text)
    tests = SOUND.findall(log_text)
    print(f"page totals: {said[1][:400] if said else None}\nsound tests: {tests}")
    return {
        "history_page_opened_by_click": "rixe.test.matches: clicked=1 shown=1" in log_text,
        "history_page_lists_every_match": shown is not None and len([p for p in shown[1].split(" | ") if p.strip()]) == len(rows),
        "history_page_french_dates": shown is not None and all(re.search(r"\d\d/\d\d/20\d\d \d\d:\d\d", p) for p in shown[1].split(" | ") if p.strip()),
        "history_page_no_rate_on_few_matches": said is not None and "%" not in said[1],
        "sound_tests_really_played": [t[0] for t in tests] == ["1", "2", "0"] and all(t[1] == "1" for t in tests),  # left, right, both: the order of the clicks
    }


class Game:
    """One game process of a player."""

    def __init__(self, exe: Path, user: Path, stage: str, target: str, options: list[str], commands: list[str], sound: bool = False):
        user.mkdir(exist_ok=True)
        self.log = user.parent / f"{user.name}_{stage}.log"
        place = 0 if user.name == "host" else 660
        size = (1280, 720) if sound else (640, 360)
        self.process = subprocess.Popen(
            f'"{exe}" fps {target} -windowed -ResX={size[0]} -ResY={size[1]} -WinX={place} -WinY=0 -port={PORT} -unattended -language=fr {CAP_FPS} '
            f'{"" if sound else "-nosound "}{OVERRIDE.format("ScoreLimit", 20 if stage in ("arena", "depot") else 1000)} '
            f'-ini:Engine:[ConsoleVariables]:rixe.scoreboard.LogEvery=1 {" ".join(options)} '
            f'-UserDir="{user.as_posix()}" -abslog="{self.log.as_posix()}" -ExecCmds="{", ".join(commands)}"')

    def wait(self, ready, seconds: int) -> bool:
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            if ready(text(self.log)):
                return True
            if self.process.poll() is not None:
                return ready(text(self.log))
            time.sleep(1)
        return False

    def stop(self) -> None:
        if self.process.poll() is None:
            subprocess.run(["taskkill", "/PID", str(self.process.pid), "/T", "/F"], capture_output=True)
        self.process.wait(timeout=30)


def play(exe: Path, root: Path, stage: str, where: str, matches: int, options: list[str], timeout: int) -> dict[str, bool]:
    """Host and client play until both recorded `matches` finished matches."""
    aim = ["rixe.test.aim 1800", "rixe.test.meet 5"]
    games = [Game(exe, root / "host", stage, where, options, aim)]
    try:
        listening = games[0].wait(lambda t: f"listening on port {PORT}" in t, 180)
        if listening:
            games.append(Game(exe, root / "client", stage, f"127.0.0.1:{PORT}", [], aim))
        # One more scoreboard after the last recorded row: it is what the row is compared with.
        done = lambda t: len(finished(t)) >= matches and final_boards(t)[matches - 1] is not None  # noqa: E731
        ended = listening and all(g.wait(done, timeout) for g in games)
        if ended and matches > 1:
            time.sleep(20)  # into the next match, which stays unfinished
        return {f"{stage}_played": ended, f"{stage}_aim_built": "rixe.test.aim: started" in text(games[0].log)}
    finally:
        for g in reversed(games):
            g.stop()


def left_early(exe: Path, root: Path) -> dict[str, bool]:
    host = Game(exe, root / "host", "left", f"{MAPS['arena']}?listen", [], ["rixe.test.aim 1800", "rixe.test.after 100 quit"])
    client = None
    try:
        if not host.wait(lambda t: f"listening on port {PORT}" in t, 180):
            return {"left_played": False}
        client = Game(exe, root / "client", "left", f"127.0.0.1:{PORT}", [], ["rixe.test.aim 1800", "rixe.test.after 30 disconnect"])
        quit_alone = host.wait(lambda _: host.process.poll() is not None, 300)
        boards = [b for b in BOARD.finditer(text(client.log)) if LOCAL.search(b[3])]
        return {"left_played": quit_alone and len(boards) >= 10,
                "left_nothing_recorded": not finished(text(host.log)) and not finished(text(client.log))}
    finally:
        for g in (client, host):
            if g:
                g.stop()


def sound_steps(shot: Path) -> str:
    """The output tests of the sound panel, clicked through the menu like a player."""
    return "rixe.test.ui " + " ; ".join(["menu", "click #TabAudio", "click #RixeBtnSounds", "click Tester à gauche", "click Tester à droite",
                                         "click Tester les deux", f"run rixe.gfx.Shot {shot.as_posix()} 1"])


def pages(exe: Path, root: Path, rows: list[Match]) -> dict[str, bool]:
    folder = root / "export"
    folder.mkdir()
    shots = [root / name for name in ("data.png", "history.png", "sound.png")]
    host = Game(exe, root / "host", "pages", f"{MAPS['arena']}?listen", [], [
        f"rixe.test.datapage 0 {shots[0].as_posix()} {folder.as_posix()}",
        f"rixe.test.after 40 rixe.test.matches 0 {shots[1].as_posix()}",
        f"rixe.test.after 60 {sound_steps(shots[2])}"], sound=True)
    try:
        closed = host.wait(lambda t: "rixe.test.ui: finished" in t, 240)
        time.sleep(4)  # the screenshot
        log_text = text(host.log)
        return {"pages_closed": closed, "pages_every_click_done": not re.search(r"rixe\.test\.ui: .*FAILED", log_text), "pages_screenshots": all(s.is_file() for s in shots),
                "pages_nothing_recorded": stored(root / "host") == rows, **export_checks(folder, rows), **page_checks(log_text, rows)}
    finally:
        host.stop()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--out", type=Path, help="New folder for the user directories, logs, export and screenshots (default: temporary)")
    ap.add_argument("--timeout", type=int, default=600, help="Seconds allowed for the matches of each stage (default 600)")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    if args.out:
        args.out.mkdir(parents=True)
    root = (args.out or Path(tempfile.mkdtemp(prefix="rixe-history-"))).resolve()
    gun = [*shorter(ladder(), ["AR", "Pistol"]), OVERRIDE.format("TimeLimit", 600)]
    checks: dict[str, bool] = {}
    wanted: dict[str, list[Match]] = {"host": [], "client": []}
    before: dict[str, dict[str, int]] = {"host": {}, "client": {}}
    for stage, where, matches, options in (("arena", f"{MAPS['arena']}?listen", 2, []), ("depot", f"{MAPS['depot']}?listen", 1, []),
                                           ("gungame", f"{MAPS['arena']}?listen?GunGame", 1, gun)):
        checks.update(play(exe, root, stage, where, matches, options, args.timeout))
        for role, rows in wanted.items():
            log_text = text(root / f"{role}_{stage}.log")
            new, boards = finished(log_text), final_boards(log_text)
            for row, board in zip(new, boards):
                print(f"{role} {stage}: {row}\n    scoreboard: {board}")
            rows += new
            checks[f"{role}_{stage}_rows_are_the_scoreboard"] = len(new) == matches and all(map(row_matches_board, new, boards))
            checks[f"{role}_{stage}_stored"] = stored(root / role) == rows
            checks[f"{role}_{stage}_facts"] = all((r.map, r.gun_game, r.hosted, r.humans) == (
                MAPS["depot" if stage == "depot" else "arena"].rsplit("/", 1)[1], stage == "gungame", role == "host", 2) for r in new)
            checks[f"{role}_{stage}_bots"] = all(r.bots > 0 for r in new)
            after = career(root / role)
            checks[f"{role}_{stage}_career_grew_by_the_rows"] = career_grew(
                before[role], after, new, exact=stage != "arena", later=next_match_counts(text(root / f"host_{stage}.log"), log_text))
            before[role] = after
        checks[f"{stage}_same_bots_on_both"] = [r.bots for r in wanted["host"]] == [r.bots for r in wanted["client"]]
        print(f"{stage}: done", flush=True)
    checks["some_kills_and_deaths"] = all(sum(r.kills for r in rows) > 0 and sum(r.deaths for r in rows) > 0 for rows in wanted.values())
    checks.update(left_early(exe, root))
    for role, rows in wanted.items():
        checks[f"{role}_left_stored"] = stored(root / role) == rows
        checks.update(career_checks(role, career(root / role), rows))
    checks.update(pages(exe, root, wanted["host"]))
    bad = [line for p in sorted(root.glob("*.log")) for line in text(p).splitlines() if BAD.search(line)]
    checks["no_errors"] = not bad
    for line in bad[:10]:
        print("  " + line[:200])
    for name, ok in checks.items():
        print(f"{'ok    ' if ok else 'FAILED'} {name}")
    print("PASSED" if all(checks.values()) else "FAILED", f"({root})")
    return 0 if all(checks.values()) else 1


if __name__ == "__main__":
    raise SystemExit(main())

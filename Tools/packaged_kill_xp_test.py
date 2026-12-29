#!/usr/bin/env python3
"""Packaged kill XP and level screen test (issue #255, Windows).

Launches a packaged Development build as a command-line listen host and a
loopback client, each with a fresh user directory (so the career starts empty).
Both players run "rixe.test.aim": they turn to the nearest visible enemy and
press the real fire button, so eliminations come from real shots fired through
the normal input and server path. They do not walk: on the host, "rixe.test.meet"
puts a living player who sees no enemy in front of one every 5 s, so that no player
waits a whole match for an enemy to come. After --matches finished matches (default 1)
each player's "rixe.test.datapage" opens the "Mes donnees" screen, logs its
level text and saves a screenshot. It then chooses an empty folder and clicks the
"Exporter (CSV et JSON)" button of the page with the mouse. Checks, for host and client:

  * the server credited at least one elimination (ARixePlayerState::RixeKills);
  * Career.txt counts those kills and at least one finished match;
  * in every match the career gains as many kills as the server credited
    (one may still be in flight when a line is logged);
  * xp == 10 * kills + 100 * matches + 50 * wins (values approved 12 Dec 2026);
  * the "Mes donnees" screen shows "Niveau L : X XP" with X the career XP at
    that moment and L == 1 + X // 1000;
  * the click wrote one CSV and one JSON file, the page names them, and both hold the same
    career values: not below the page, not above the career at the end, with the XP formula;
  * with --min-level N, at least one player reached level N (level crossing);
  * both players finish and close the data-page check before the timeout;
  * no network failure, Blueprint runtime error or Accessed None.

It only proves loopback behaviour on one machine, not two machines or the
Internet.

The test aim is left out of every normal build, Development included, because the
published test builds are Development. Package a build for this test only, and
never publish it:
  RunUAT BuildCookRun ... -ubtargs="-ProjectDefine:RIXE_TEST_AIM=1"

Example (PowerShell):
  python Tools/packaged_kill_xp_test.py --build D:/RIXE_Builds/dev-<sha>/Windows --map arena
  (add "--matches 5 --min-level 2" to see a level crossing)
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
from pathlib import Path

MAPS = {
    "arena": "/Game/Variant_Shooter/Lvl_ArenaShooter",
    "depot": "/Game/Rixe/Maps/Lvl_RixeDepot",
}
# Short matches (test-only override, Development builds only), so one finishes within minutes.
SHORT_MATCH = "-ini:Engine:[ConsoleVariables]:rixe.match.ScoreLimit=20"
BAD = re.compile(r"NetworkFailure|TravelFailure|Connection TIMED OUT|Blueprint Runtime Error|Accessed None"
                 r"|Fatal error|Ensure condition failed")
AIM = re.compile(r"rixe\.test\.aim: target=\S+ clicks=(\d+) server kills=(-?\d+) career kills=(\d+) xp=(\d+)")
PAGE = re.compile(r"rixe\.test\.datapage: Niveau (\d+) : (\d+) XP, encore (\d+) pour le suivant\..*"
                  r"career kills=(\d+) xp=(\d+) matches=(\d+) wins=(\d+)")
CLICKED = "rixe.test.datapage: export folder=1 clicked=1"
# The accent is left out: the pattern must not depend on the encoding of the log.
SAID = re.compile(r"rixe\.test\.datapage: export says: Statistiques export\S+ : (\S+)\.csv et (\S+)\.json\.")
EXPORTED = ("kills", "xp", "matches_played", "wins", "level")
XP_PER_KILL, XP_PER_MATCH, XP_WIN_BONUS, XP_PER_LEVEL = 10, 100, 50, 1000


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""


def career(user: Path) -> dict[str, int]:
    """Counters of the single Career.txt under a user directory ({} when missing)."""
    files = sorted(user.rglob("Career.txt"))
    if len(files) != 1:
        print(f"{user.name}: Career.txt files found: {[str(f) for f in files]}")
        return {}
    counters = {}
    for line in text(files[0]).splitlines():
        parts = line.split("\t")
        if len(parts) == 3 and parts[0] == "c":
            counters[parts[1]] = int(parts[2])
    return counters


def kill_gains(aims: list[tuple[int, ...]]) -> list[tuple[int, int]]:
    """(server kills, career kills) gained during each match; the server count restarts at 0 with the match."""
    matches: list[list[tuple[int, int]]] = []
    for _, server, career_kills, _ in aims:
        if server < 0:  # no player state yet
            continue
        if not matches or server < matches[-1][-1][0]:
            matches.append([])
        matches[-1].append((server, career_kills))
    return [(m[-1][0] - m[0][0], m[-1][1] - m[0][1]) for m in matches]


def export_folder(user: Path) -> Path:
    """Beside the user directory: the game refuses a folder inside its own data."""
    return user.with_name(user.name + "_export")


def exported(folder: Path) -> tuple[list[str], dict[str, int | None], dict[str, int | None]]:
    """(names of the files, team values of the CSV file, team values of the JSON file). None: said to be unavailable."""
    names = sorted(p.name for p in folder.iterdir())
    from_csv: dict[str, int | None] = {}
    from_json: dict[str, int | None] = {}
    for path in folder.glob("*.csv"):
        if path.name.endswith("-parties.csv"):
            continue  # the match history, not the statistics
        with path.open(encoding="utf-8-sig", newline="") as lines:
            for row in csv.DictReader(lines):
                if row["mode"] == "team_deathmatch" and row["field"] in EXPORTED:
                    from_csv[row["field"]] = int(row["value"]) if row["value"] else None
    for path in folder.glob("*.json"):
        for row in json.loads(path.read_text(encoding="utf-8-sig"))["statistics"]:
            if row["mode"] == "team_deathmatch" and row["field"] in EXPORTED:
                from_json[row["field"]] = row["value"]
    return names, from_csv, from_json


def export_checks(role: str, user: Path, log_text: str, page: dict[str, int], end: dict[str, int]) -> dict[str, bool]:
    """What the click on the export button wrote. A kill may land between the page, the click and the end."""
    names, from_csv, from_json = exported(export_folder(user))
    said = SAID.search(log_text)
    print(f"{role}: export: files={names} csv={from_csv} json={from_json}")
    # The third file is there only when the history holds a match, and the message then names it.
    wanted = [said[1] + ".csv", said[2] + ".json"] if said else []
    if said and f" {said[1]}-parties.csv (" in log_text:
        wanted.insert(0, said[1] + "-parties.csv")
    known = set(from_csv) == set(EXPORTED) and None not in from_csv.values()
    return {
        f"{role}_export_clicked": CLICKED in log_text,
        f"{role}_export_said": said is not None and names == wanted,
        f"{role}_export_same_in_both": bool(from_csv) and from_csv == from_json,
        f"{role}_export_values": known and all(page[k] <= from_csv[k] <= end.get(k, 0) for k in page),
        f"{role}_export_xp_formula": known and from_csv["level"] == 1 + from_csv["xp"] // XP_PER_LEVEL and from_csv["xp"] == (
            XP_PER_KILL * from_csv["kills"] + XP_PER_MATCH * from_csv["matches_played"] + XP_WIN_BONUS * from_csv["wins"]),
    }


def role_options(root: Path, role: str, matches: int) -> tuple[Path, Path, str]:
    user = root / role
    user.mkdir()
    export_folder(user).mkdir()
    log = user / "game.log"
    shot = user / "datapage.png"
    cmds = (f'-ExecCmds="rixe.test.report 5, rixe.test.aim 1500, rixe.test.meet 5, rixe.test.datapage {matches} {shot.as_posix()} '
            f'{export_folder(user).as_posix()}"')
    return user, log, f'-UserDir="{user.as_posix()}" -abslog="{log.as_posix()}" {cmds}'


def checks_for(role: str, user: Path, log: Path, matches_wanted: int) -> dict[str, bool]:
    t = text(log)
    aims = [tuple(map(int, m.groups())) for m in AIM.finditer(t)]
    server_kills = max((a[1] for a in aims), default=-1)
    clicks = max((a[0] for a in aims), default=0)
    page = PAGE.search(t)
    c = career(user)
    kills, xp, matches, wins = (c.get(k, 0) for k in ("kills", "xp", "matches_played", "wins"))
    expected_xp = XP_PER_KILL * kills + XP_PER_MATCH * matches + XP_WIN_BONUS * wins
    gains = kill_gains(aims)
    print(f"{role}: kills gained per match (server, career)={gains}")
    print(f"{role}: clicks={clicks} server_kills_max={server_kills} career={c} expected_xp={expected_xp}")
    out = {
        f"{role}_fired": clicks > 0,
        f"{role}_server_credited_kill": server_kills > 0,
        f"{role}_career_kills": kills > 0,
        f"{role}_career_matches_server": bool(gains) and all(abs(s - k) <= 1 for s, k in gains),
        f"{role}_career_match": matches >= matches_wanted,
        f"{role}_xp_formula": bool(c) and xp == expected_xp,
        f"{role}_data_page_shown": page is not None,
    }
    if page:
        level, shown_xp, left, p_kills, p_xp, p_matches, p_wins = map(int, page.groups())
        print(f"{role}: data page: {page.group(0)[:220]}")
        out[f"{role}_page_level"] = (shown_xp == p_xp and level == 1 + p_xp // XP_PER_LEVEL
                                     and left == XP_PER_LEVEL - p_xp % XP_PER_LEVEL)
        out[f"{role}_page_xp_formula"] = p_xp == XP_PER_KILL * p_kills + XP_PER_MATCH * p_matches + XP_WIN_BONUS * p_wins
        out[f"{role}_page_after_kill"] = p_kills > 0
        out[f"{role}_screenshot"] = (user / "datapage.png").is_file()
        out.update(export_checks(role, user, t, {"kills": p_kills, "xp": p_xp, "matches_played": p_matches, "wins": p_wins}, c))
    return out


def data_page_finished(log: Path, matches_wanted: int) -> bool:
    contents = text(log)
    page = PAGE.search(contents)
    return bool(page and int(page.group(6)) >= matches_wanted
                and "rixe.test.datapage: closed" in contents[page.end():])


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--map", choices=MAPS, default="arena")
    ap.add_argument("--matches", type=int, default=1, help="Finished matches before the data page opens (default 1)")
    ap.add_argument("--min-level", type=int, default=1, help="Level at least one data page must show (default 1)")
    ap.add_argument("--timeout", type=int, default=900, help="Seconds before giving up (default 900)")
    args = ap.parse_args()
    if min(args.matches, args.min_level, args.timeout) < 1:
        ap.error("--matches, --min-level and --timeout must be positive")

    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    busy = subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout
    if b"fps.exe" in busy:
        print("FAILED: another fps.exe is already running (it may hold port 7777); close it first", file=sys.stderr)
        return 2

    root = Path(tempfile.mkdtemp(prefix=f"frayshift_killxp_{args.map}_")).resolve()
    print(f"Local evidence: {root}", flush=True)
    host_user, host_log, host_options = role_options(root, "host", args.matches)
    client_user, client_log, client_options = role_options(root, "client", args.matches)
    host = subprocess.Popen(f'"{exe}" fps {MAPS[args.map]}?listen -windowed -ResX=640 -ResY=360 -WinX=0 -WinY=0 '
                            f'-language=fr {SHORT_MATCH} {host_options}')
    client = None
    finished = False
    cleanup_ok = True
    try:
        deadline = time.monotonic() + args.timeout
        while "listening on port 7777" not in text(host_log):
            if time.monotonic() >= deadline or host.poll() is not None:
                print("FAILED: host never listened", file=sys.stderr)
                return 1
            time.sleep(2)
        client = subprocess.Popen(f'"{exe}" fps 127.0.0.1 -windowed -ResX=640 -ResY=360 -WinX=660 -WinY=0 '
                                  f'-language=fr {client_options}')
        while (remaining := deadline - time.monotonic()) > 0:
            if host.poll() is not None or client.poll() is not None:
                break
            if all(data_page_finished(log, args.matches) for log in (host_log, client_log)):
                finished = True
                time.sleep(3)  # let the last career save land
                break
            time.sleep(min(3, remaining))
    finally:
        records = {}
        for role, proc in (("client", client), ("host", host)):
            if proc is None:
                continue
            early = proc.poll()
            if early is None:
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
            try:
                proc.wait(timeout=30)
            except subprocess.TimeoutExpired:
                cleanup_ok = False
                print(f"FAILED: {role} still running after cleanup", file=sys.stderr)
            records[role] = {"pid": proc.pid, "exited_before_cleanup": early is not None, "exit_code": proc.returncode}
        (root / "processes.json").write_text(json.dumps({"map": args.map, "data_pages_finished_in_time": finished,
                                                      "cleanup_ok": cleanup_ok, "processes": records}, indent=2) + "\n",
                                             encoding="utf-8")

    if "rixe.test.aim: started" not in text(host_log):
        print("The aim command never started: was this build made with -ProjectDefine:RIXE_TEST_AIM=1?", file=sys.stderr)
    bad = [line for p in (host_log, client_log) for line in text(p).splitlines() if BAD.search(line)]
    print(f"bad_lines={len(bad)}")
    for line in bad[:10]:
        print("  " + line[:200])
    checks = {"data_pages_finished_in_time": finished,
              "cleanup_ok": cleanup_ok,
              "no_errors": not bad,
              "no_early_exit": not any(r["exited_before_cleanup"] for r in records.values())}
    checks.update(checks_for("host", host_user, host_log, args.matches))
    checks.update(checks_for("client", client_user, client_log, args.matches))
    levels = [int(m.group(1)) for m in (PAGE.search(text(p)) for p in (host_log, client_log)) if m]
    checks["min_level_shown"] = max(levels, default=0) >= args.min_level
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    ok = all(checks.values())
    print("PASSED" if ok else "FAILED", f"(logs: {host_log}, {client_log})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

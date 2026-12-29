#!/usr/bin/env python3
"""Match-rules test: score limit, match clock, end on time (win or draw), restart, scoreboard tally (Windows).

Launches a command-line listen host (with bots) and a loopback client, from a packaged Development build
(--build) or from the uncooked project with the editor binary (--editor, no packaging needed).

  --case standard   no override: the host must log "Match rules: first team to 100, time limit 600 s."
                    and the client must be welcomed (the standard team deathmatch of 3 Dec 2026).
  --case time       test overrides rixe.match.ScoreLimit=1000 and rixe.match.TimeLimit=<--time-limit>:
                    the host must log "Match time up: red R, blue B, <result>" with the result matching
                    the scores (higher wins, equal = draw), then restart the match (ProcessServerTravel),
                    start a new clock, and the client must follow it without reconnecting.
  --case score      test override rixe.match.ScoreLimit=<--score-limit>: the bots play until a team wins, then
                    every elimination must be on the scoreboard, the deciding one included (host log: deaths of
                    each team = the other team's score), and the client's last rows must match the host's.
  --case gungame    hosts with ?GunGame and rixe.match.TimeLimit=<--time-limit>: the match must end through the Gun
                    Game rules, restart still in Gun Game with a fresh 8-step ladder, and both clients must follow.
                    A second client joins: all three players must be in a team of their own and on every
                    scoreboard, with the first weapon of the ladder and nothing else. With --aim they also shoot
                    (see --help): every kill must be made with the weapon of the killer's step, and each client must
                    hold every weapon the host gave it. Each player starts with an empty user directory: the match
                    must be counted in the Gun Game counters of Career.txt, and career, kills and XP stay untouched.

Every case also reads the server's spawn log: the match characters must have been placed by the adaptive choice, and
an idle remote player must stand on, and look along, a start the server chose. The share of spawns hit within 3 s is
printed for information only (bots are not a playtest).

A short --time-limit (for example 2) ends the match before any elimination, so the result is a draw;
a longer one (for example 60) usually gives a win on time.

Example:
  python Tools/match_rules_test.py --build D:/RIXE_Builds/dev-<sha>/Windows --case time --time-limit 2
  python Tools/match_rules_test.py --editor D:/UE_5.8 --case score --score-limit 10 --timeout 420
"""
from __future__ import annotations

import argparse
import math
import re
import subprocess
import sys
import tempfile
import time
from collections import Counter
from datetime import datetime
from pathlib import Path

from packaged_kill_xp_test import career

MAP = "/Game/Variant_Shooter/Lvl_ArenaShooter"
BAD = re.compile(r"NetworkFailure|TravelFailure|Connection TIMED OUT|Blueprint Runtime Error|Accessed None|"
                 r"LogRixeMatch: (Error|Warning)|LogOutputDevice: Error")
RULES = re.compile(r"Match rules: first team to (\d+), time limit (\d+) s\.")
GUN_RULES = re.compile(r"Match rules: Gun Game \(free-for-all, no team score limit\), time limit (\d+) s\.")
GUN_ON = re.compile(r"Gun Game on: (\d+) steps\.")
GUN_TEAM = re.compile(r"Gun Game team: (.+) (\d+) -> (\d+)\.")
# A death the score gives to a player: by an enemy player (a bot is "-"), or outcome 1, the last enemy who hit the victim.
CREDITED = re.compile(r"LogRixeScore: Death of .+ \(team -?\d+\) by (?:(?!- \().+ \(team -?\d+\): outcome 0|.+ \(team -?\d+\): outcome 1)\.")
GUN_DEATH = re.compile(r"Gun Game death: (.+) by (.+) with (\S+), counted 1; killer step (\d+),")
GUN_WEAPON = re.compile(r"Gun Game weapon: (.+) step (\d+), \[(.*)\] -> (\S+)\.")
HOLDS = re.compile(r"rixe\.test\.aim: holds (\S+)")
LOCAL_ROW = re.compile(r"\[F (\S+) K\d+ D\d+ local\]")
RECAP = re.compile(r"Death recap shown: (?:Dernier coup : |Final hit: |最后一击：)(.+?)(?: \(|（)([^(),（），]+)(?:(?:, |，)(?:explosion|tête|corps|headshot|body|爆炸|爆头|身体))?[)）]")
GUN_RENAME = re.compile(r"Gun Game rename: (.+) -> (.+), step (\d+)\.")
GUN_OVER = re.compile(r"Gun Game over: (.*)\.")
TIME_UP = re.compile(r"Match time up: red (\d+), blue (\d+), (red wins|blue wins|draw)\.")
# Scoreboard log (rixe.scoreboard.LogEvery) and the server's line for each death.
BOARD = re.compile(r"Scoreboard \((host|client), red (-?\d+), blue (-?\d+)\):(.*)")
ROW = re.compile(r"\[([RBF]) (\S+) K(\d+) D(\d+)(?: local)?\]")
ASSIST_ROW = re.compile(r"\[([RB]) (\S+) K(\d+) D\d+(?: local)?\] assists (\d+) points (\d+)")
ASSIST = re.compile(r"LogRixeScore: Assist of (\S+) on .*\.")
# Distinctions of the end of a match: computed once by the host, then shown by every PC ("none" without any).
GIVEN = re.compile(r"Distinctions given: (.*)")
SHOWN = re.compile(r"Distinctions \((host|client)\): (.*)")
NAMED = re.compile(r"(?:MEILLEUR SOUTIEN|SANG-FROID|MEILLEURE ATTAQUE|ADVERSAIRES VARI\S+S) : (.+?), \d+ ")
DEATH = re.compile(r"LogRixeScore: Death of .* \(team (-?\d+)\) by .* \(team -?\d+\): outcome \d+\.")
# Several uncapped processes on one PC starve the engine's low-priority loading threads, and a level change
# then never ends. The game resets t.MaxFPS from its settings, so the cap must go through the setting itself.
CAP_FPS = "-ini:GameUserSettings:[/Script/Engine.GameUserSettings]:FrameRateLimit=60"
# FSR frame interpolation requires a real viewport even when disabled in the graphics menu.
# Keep this test-only workaround paired with NullRHI, never with a rendered process.
NULL_RHI_ARGS = ("-nullrhi", "-DisablePlugins=FSR")
NULL_RHI = " ".join(NULL_RHI_ARGS)
LOG_EVERY = "-ini:Engine:[ConsoleVariables]:rixe.scoreboard.LogEvery=1"
SPAWN = re.compile(r"Spawn: (player|bot) team (-?\d+), (\S+) -> (\S+), score (-?\d+), enemy (-?\d+) cm, seen ([01]), "
                   r"hidden starts (\d+) of (\d+), at \((-?\d+) (-?\d+)\) yaw (-?\d+)\.")
EARLY_HIT = re.compile(r"Early hit: ")
EARLY_DEATH = re.compile(r"Early death: ")
TRAP_AVOIDED = re.compile(r"Spawn trap avoided: ")
# Kills between players from which none inside one Blueprint team is a defect and no longer chance (under 1 %).
ENOUGH_KILLS = 12
# The same lines with their time, to count again the lives ended early around a start (zones of 10 m, 30 s, two lives).
STAMP = r"^\[(\d+\.\d+\.\d+-\d+\.\d+\.\d+:\d+)\]\[[ \d]+\]LogRixeSpawn: "
TRAP_LINE = re.compile(STAMP + r"(?:Early death: \S+, [\d.]+ s after its spawn on (?P<died>\S+)\.|"
                       r"Spawn trap avoided: (?P<left>\S+) \((?P<count>\d+) early deaths in 30 s\), (?P<used>\S+) instead\.|"
                       r"Spawn: (?:player|bot) team (?P<team>-?\d+), \S+ -> (?P<chosen>\S+), score .* at \((?P<x>-?\d+) (?P<y>-?\d+)\)|"
                       r"(?P<over>Killed within) )", re.M)
PLACE = re.compile(r"Report: world=(\d+) .* at=(?:none|(-?\d+),(-?\d+),(-?\d+))\s*$", re.M)
# Test overrides go through the command-line ini (no spaces, so the same text works in a list or a string).
OVERRIDE = "-ini:Engine:[ConsoleVariables]:rixe.match.{}={}"


# Network presets of the engine for --network, and the round trip in ms that proves the preset was in force.
MIN_ROUND_TRIP = {"average": 60, "bad": 200}    # 30 to 60 ms and 100 to 200 ms each way, 1 % and 5 % lost
ROUND_TRIP = re.compile(r"NetStats role=client conn=\d+ rtt_ms=([\d.]+)")


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""


def count(path: Path, pattern: str) -> int:
    return len(re.findall(pattern, text(path)))


def wait_for(cond, seconds: float, *procs) -> bool:
    deadline = time.time() + seconds
    while not cond():
        if time.time() > deadline or any(p is not None and p.poll() is not None for p in procs):
            return False
        time.sleep(1)
    return True


def ladder() -> list[str]:
    """The weapon of each step, from the project's settings."""
    ini = text(Path(__file__).resolve().parents[1] / "Config" / "DefaultGame.ini")
    return re.findall(r'^\+?WeaponSequence="?(\w+)"?', ini, re.M)


def shorter(steps: list[str], kept: list[str]) -> list[str]:
    """Command-line options that leave only `kept` of the ladder; a test of the end, not of the approved 8 steps."""
    if len(kept) < 2 or [s for s in steps if s in kept] != kept:
        raise ValueError(f"--ladder needs at least two weapons, in the order of {','.join(steps)}")
    return [f"-ini:Game:[/Script/fps.RixeGunGameSettings]:-WeaponSequence={s}" for s in steps if s not in kept]


def check_weapons(match: str, clients: list[str], kills: list, aim: bool, checks: dict[str, bool],
                  steps: list[str]) -> None:
    """The server gives each player the weapon of their step, and the clients really hold it."""
    given = [(m.group(1), int(m.group(2)), m.group(3), m.group(4)) for m in GUN_WEAPON.finditer(match)]
    checks["weapon_of_the_step_given"] = bool(given) and all(0 < g[1] <= len(steps) and g[3] == steps[g[1] - 1] for g in given)
    print(f"  weapons given {[(g[0], g[1], g[3]) for g in given][:20]}")
    if not aim:
        return
    # A kill moves its killer from the weapon's step to the next one; the last weapon ends the match.
    wrong = [k for k in kills if k[3] > 1 and k[2] != steps[k[3] - 2] and not (k[3] == len(steps) and k[2] == steps[-1])]
    checks["kills_with_the_step_weapon"] = not wrong
    checks["a_kill_with_a_given_weapon"] = any(k[2] != steps[0] for k in kills)
    if wrong:
        print(f"  kills with another weapon {wrong}")
    for number, client in enumerate(clients, 1):
        own = client.split("----SeamlessTravel")[0]
        names = set(LOCAL_ROW.findall(own))
        sent = {g[3] for g in given if g[0] in names}
        held = HOLDS.findall(own)
        print(f"  client {number} {sorted(names)} was given {sorted(sent)}, held in turn {held}")
        checks[f"client{number}_held_every_weapon"] = bool(sent) and sent <= set(held)


def last_board(log_text: str, side: str):
    """(red, blue, sorted human rows) of the last scoreboard line of one side, or None.

    Between two maps a client has no game state: it logs scores of -1 and no row. That is not a board."""
    lines = [m for m in BOARD.finditer(log_text) if m.group(1) == side
             and not (m.group(2) == m.group(3) == "-1" and not m.group(4).strip())]
    if not lines:
        return None
    m = lines[-1]
    return int(m.group(2)), int(m.group(3)), sorted(ROW.findall(m.group(4)))


def assist_rows(log_text: str, side: str) -> list[tuple[str, str, int, int, int]]:
    """(team, name, kills, assists, points) of the human rows of the last scoreboard line of one side, sorted."""
    board = last_board(log_text, side)
    lines = [m.group(4) for m in BOARD.finditer(log_text) if m.group(1) == side and board
             and sorted(ROW.findall(m.group(4))) == board[2]]
    return sorted((t, n, int(k), int(a), int(p)) for t, n, k, a, p in ASSIST_ROW.findall(lines[-1])) if lines else []


def assists_match(host_text: str, client_text: str) -> bool:
    """Both sides show the assists the host logged, and points worth 100 per kill, 60 per assist, 150 for a win."""
    rows = assist_rows(host_text, "host")
    logged = [m.group(1) for m in ASSIST.finditer(host_text)]
    board = last_board(host_text, "host")
    print(f"assists logged: {len(logged)}; rows {rows}")
    if not rows or len(rows) != len(board[2]) or rows != assist_rows(client_text, "client"):
        return False
    return all(a == logged.count(n) and p - 100 * k - 60 * a in (0, 150) for _, n, k, a, p in rows)


def distinctions_agree(host_text: str, client_texts: list[str]) -> bool:
    """The host gives the distinctions once, every PC shows the same lines, and each names another human player."""
    match = host_text.split("ProcessServerTravel")[0]
    given = [g.strip() for g in GIVEN.findall(match)]
    shown = [[line.strip() for side, line in SHOWN.findall(t) if side == who]
             for who, t in [("host", match)] + [("client", c.split("----SeamlessTravel")[0]) for c in client_texts]]
    named = NAMED.findall(given[0]) if given else []
    board = last_board(match, "host")
    print(f"distinctions given {given}, shown last {[s[-1] if s else None for s in shown]}")
    return (len(given) == 1 and all(s and s[-1] == given[0] for s in shown) and len(set(named)) == len(named)
            and bool(board) and set(named) <= {r[1] for r in board[2]})


def last_weapon_win(host: str, steps: list[str]) -> bool:
    """Only credit a decisive kill in the first match, never a win on time."""
    match = host.split("ProcessServerTravel")[0]
    result = GUN_OVER.search(match)
    if not result or not steps or "Gun Game time up:" in match:
        return False
    for line in match[:result.start()].splitlines():
        kill = GUN_DEATH.search(line)
        if kill and line.endswith(", match over."):
            victim, killer, weapon, step = kill.groups()
            return (killer not in ("-", victim) and weapon == steps[-1] and int(step) == len(steps)
                    and result.group(1) == f"{killer} wins")
    return False


def live_rename(host: str, client: str) -> bool:
    """Require the server change before victory and the same local player before and after it."""
    before_end = GUN_OVER.split(host, maxsplit=1)[0]
    changes = [(old, int(step)) for old, new, step in GUN_RENAME.findall(before_end) if new == "Nova1"]
    names = LOCAL_ROW.findall(client.split("----SeamlessTravel")[0])
    return (len(changes) == 1 and changes[0][1] > 0 and changes[0][0] != "Nova1"
            and changes[0][0] in names[:-1] and names[-1] == "Nova1")


def check_careers(careers: list[dict[str, int]], host: str, checks: dict[str, bool]) -> None:
    """Gun Game has its own counters: the first match is in them for everyone, and career, kills and XP stay empty."""
    print(f"  careers {careers}")
    own = [{k[len("gungame_"):]: v for k, v in c.items() if k.startswith("gungame_")} for c in careers]
    checks["career_and_xp_untouched"] = not any(v for c in careers for k, v in c.items()
                                                if k in ("matches_played", "wins", "losses", "draws", "kills", "deaths", "xp"))
    checks["gun_game_match_counted"] = bool(own) and all(
        c.get("matches_played", 0) >= 1
        and c["matches_played"] == sum(c.get(k, 0) for k in ("wins", "losses", "draws")) for c in own)
    first, *_ = host.split("ProcessServerTravel")
    if (over := GUN_OVER.search(first)) and over.group(1).endswith(" wins") and all(c.get("matches_played") == 1 for c in own):
        checks["one_winner_counted"] = sorted(c.get("wins", 0) for c in own) == [0] * (len(own) - 1) + [1]
    # The next match may already have kills: at least those of the first one, at most all.
    kills = [len(CREDITED.findall(part)) for part in (first, host)]
    counted = sum(c.get("kills", 0) for c in own)
    checks["gun_game_kills_counted"] = kills[0] <= counted <= kills[1]
    if not checks["gun_game_kills_counted"]:
        print(f"  kills counted {counted}, on the server {kills[0]} in the first match and {kills[1]} in all")


def recaps_agree(match: str, clients: list[str]) -> bool:
    """Each client killed by a player was shown that player and weapon, once per such death (spec 36.1)."""
    killed = 0
    for client in clients:
        own = client.split("----SeamlessTravel")[0]
        names = set(LOCAL_ROW.findall(own))
        expected = Counter((m.group(2), m.group(3)) for m in GUN_DEATH.finditer(match)
                           if m.group(1) in names and m.group(2) != "-")
        shown = Counter(m.groups() for m in RECAP.finditer(own))
        killed += sum(expected.values())
        if expected - shown:
            print(f"  recaps of {sorted(names)} missing {dict(expected - shown)}, shown {dict(shown)}")
            return False
    return killed > 0


def check_free_for_all(host_text: str, clients: list[str], aim: bool, checks: dict[str, bool],
                       steps: list[str]) -> None:
    """Every player alone in a team above red (0) and blue (1), and listed on every scoreboard."""
    match = host_text.split("ProcessServerTravel")[0]
    first: dict[str, int] = {}  # the red or blue the Blueprints gave, at the last spawn
    last: dict[str, int] = {}
    kills = []  # victim, killer, weapon, killer's step after it, both of one Blueprint team
    for line in match.splitlines():
        if m := GUN_TEAM.search(line):
            first[m.group(1)] = int(m.group(2))
            last[m.group(1)] = int(m.group(3))
        elif m := GUN_RENAME.search(line):
            for teams in (first, last):
                if m.group(1) in teams:
                    teams[m.group(2)] = teams.pop(m.group(1))
        elif (m := GUN_DEATH.search(line)) and m.group(2) != "-":
            victim, killer, weapon, step = m.groups()
            kills.append((victim, killer, weapon, int(step), first.get(victim) == first.get(killer)))
    players = len(clients) + 1
    print(f"  teams given by the Blueprints {first}, free-for-all teams {last}")
    checks["own_team_each"] = len(last) == players and len(set(last.values())) == players and min(last.values()) > 1
    boards = [last_board(match, "host")] + [last_board(c.split("----SeamlessTravel")[0], "client") for c in clients]
    checks["everyone_on_boards"] = all(b and len(b[2]) == players and {r[1] for r in b[2]} == set(last)
                                       and {r[0] for r in b[2]} == {"F"} for b in boards)
    if not checks["everyone_on_boards"]:
        print(f"  boards list {[sorted(r[1] for r in b[2]) if b else None for b in boards]}")
    check_weapons(match, clients, kills, aim, checks, steps)
    if aim:
        same = sum(k[4] for k in kills)
        print(f"  kills between players {len(kills)}, between players of one Blueprint team {same}, "
              f"weapons {sorted({k[2] for k in kills})}, best step {max((k[3] for k in kills), default=0)}")
        if (verdict := same_team_verdict(len(kills), same)) is None:
            print(f"  INCONCLUSIVE same_blueprint_team_can_kill: none in {len(kills)} kills, {ENOUGH_KILLS} needed to judge")
        else:
            checks["same_blueprint_team_can_kill"] = verdict
        checks["kill_weapon_known"] = bool(kills) and all(k[2] != "None" for k in kills)
        checks["recaps_name_killer_and_weapon"] = recaps_agree(match, clients)
        checks["a_kill_moves_up"] = any(k[3] > 1 for k in kills)


def same_team_verdict(kills: int, same: int) -> bool | None:
    """Can two players of one Blueprint team kill each other? None: too few kills to say no.

    With three players about one kill in three is between those two, so a short ladder can end without any."""
    return True if same else False if kills >= ENOUGH_KILLS else None


def settled_places(client: str) -> list[tuple[int, int, int]]:
    """Places (x, y, yaw) an idle player reported at least twice in a row, once each, in order."""
    places: list[tuple[int, int, int]] = []
    previous = None
    for m in PLACE.finditer(client):
        current = m.groups()
        if current[1] is not None and current == previous:
            place = (int(m.group(2)), int(m.group(3)), int(m.group(4)))
            if not places or places[-1] != place:
                places.append(place)
        previous = current
    return places


def on_a_start(place: tuple[int, int, int], starts: list[tuple[int, int, int]]) -> bool:
    """Within half a metre of a start chosen by the server, looking its way (2 degrees, across +-180 too)."""
    return any(abs(place[0] - x) <= 50 and abs(place[1] - y) <= 50 and abs((place[2] - yaw + 180) % 360 - 180) <= 2
               for x, y, yaw in starts)


def trap_faults(host: str) -> list[str]:
    """Counts again, from the host log, the early deaths behind each trapped start the server left aside.

    Characters appear up to 2.6 m from their start, so the place of a start is known to about 3 m and the count has a
    range: at least the deaths of that very start, at most those within 13 m. The team of an early death is not in the
    log: in a team match only the highest count can be checked, in Gun Game (free-for-all) both.
    """
    places: dict[str, list[tuple[int, int]]] = {}
    for m in TRAP_LINE.finditer(host):
        if m["chosen"]:
            places.setdefault(m["chosen"], []).append((int(m["x"]), int(m["y"])))
    centre = {name: (sum(x for x, _ in at) / len(at), sum(y for _, y in at) / len(at)) for name, at in places.items()}

    def near(a: str, b: str) -> bool:
        return a == b or a not in centre or b not in centre or math.dist(centre[a], centre[b]) < 1300

    faults: list[str] = []
    deaths: list[tuple[float, str]] = []
    waiting = None
    for m in TRAP_LINE.finditer(host):
        now = datetime.strptime(m[1], "%Y.%m.%d-%H.%M.%S:%f").timestamp()
        if m["over"]:
            deaths, waiting = [], None  # each match starts with an empty memory
        elif m["died"]:
            deaths.append((now, m["died"]))
        elif m["left"]:
            waiting = (now, m["left"], int(m["count"]), m["used"])
            most = sum(now - at < 31 and near(m["left"], start) for at, start in deaths)
            if not 2 <= int(m["count"]) <= most:
                faults.append(f"{m[1]}: {m['count']} early deaths announced around {m['left']}, at most {most} in the log")
        elif waiting:
            then, left, count, used = waiting
            waiting = None
            if m["chosen"] != used:
                faults.append(f"{m[1]}: {used} announced instead of {left}, but {m['chosen']} used")
            if m["team"] == "-1":
                least = {name: sum(then - at < 29 and start == name for at, start in deaths) for name in (left, used)}
                if count < least[left]:
                    faults.append(f"{m[1]}: {count} early deaths announced around {left}, at least {least[left]} in the log")
                if least[used] >= 2:
                    faults.append(f"{m[1]}: {used} used instead of {left}, with {least[used]} early deaths itself")
    return faults


def check_spawns(host: str, idle_clients: list[str], checks: dict[str, bool]) -> None:
    """The adaptive choice placed the characters, and idle remote players stand where and as the server chose."""
    spawns = [m.groups() for m in SPAWN.finditer(host)]
    starts = [(int(s[9]), int(s[10]), int(s[11])) for s in spawns if s[0] == "player"]
    checks["spawns_chosen"] = bool(starts)
    if spawns:
        moved, seen, early = sum(s[2] != s[3] for s in spawns), sum(s[6] == "1" for s in spawns), len(EARLY_HIT.findall(host))
        print(f"spawns: {len(spawns)} ({len(starts)} of players), moved to a better start {moved}, in an enemy's sight {seen}, "
              f"hit within 3 s {early} ({100 * early / len(spawns):.0f} %), "
              f"killed within 5 s {len(EARLY_DEATH.findall(host))}, trapped starts avoided {len(TRAP_AVOIDED.findall(host))}")
    faults = trap_faults(host)
    checks["trapped_starts_right"] = not faults
    for fault in faults:
        print(f"  trapped start: {fault}")
    for number, client in enumerate(idle_clients, 1):
        places = settled_places(client)
        lost = [p for p in places if not on_a_start(p, starts)]
        checks[f"client{number}_on_chosen_start"] = bool(places) and not lost
        if lost or not places:
            print(f"  client {number}: places {places}, not on a chosen start {lost}")


def slow_network(client_text: str, preset: str) -> bool:
    """The client really played with the delays of the preset."""
    trips = sorted(float(t) for t in ROUND_TRIP.findall(client_text))
    median = trips[len(trips) // 2] if trips else 0
    print(f"  network {preset}: round trip {median:.0f} ms (median of {len(trips)})")
    return median >= MIN_ROUND_TRIP[preset]


def check_score(host_text: str, client_text: str, limit: int, checks: dict[str, bool]) -> None:
    # Only the first match: everything before the restart.
    match = host_text.split("ProcessServerTravel")[0]
    host = last_board(match, "host")
    client = last_board(client_text.split("----SeamlessTravel")[0], "client")
    checks["score_limit_reached"] = bool(host) and max(host[0], host[1]) == limit
    if not host:
        return
    red, blue = host[0], host[1]
    teams = [int(m.group(1)) for m in DEATH.finditer(match)]
    print(f"victory: red {red}, blue {blue}; deaths logged: red team {teams.count(0)}, blue team {teams.count(1)}")
    # Red score = deaths of the blue team (1), blue score = deaths of the red team (0).
    checks["deaths_match_score"] = teams.count(1) == red and teams.count(0) == blue
    checks["client_board_matches"] = bool(client) and client == host
    if not checks["client_board_matches"]:
        print(f"  host   {host}\n  client {client}")
    checks["assists_match"] = assists_match(match, client_text.split("----SeamlessTravel")[0])
    checks["distinctions_agree"] = distinctions_agree(host_text, [client_text])


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    target = ap.add_mutually_exclusive_group(required=True)
    target.add_argument("--build", type=Path, help="Packaged Windows folder containing fps.exe")
    target.add_argument("--editor", type=Path, help="Engine folder: run the uncooked project with UnrealEditor-Cmd")
    ap.add_argument("--case", choices=["standard", "time", "score", "gungame"], default="time")
    ap.add_argument("--score-limit", type=int, default=10, help="Score limit of --case score (default 10)")
    ap.add_argument("--time-limit", type=int, default=2, help="Seconds, for --case time and gungame (default 2)")
    ap.add_argument("--timeout", type=int, default=180, help="Seconds allowed for each step (default 180)")
    ap.add_argument("--tag", default="rules", help="Log file prefix")
    ap.add_argument("--port", type=int, default=7791, help="Host port (default 7791)")
    ap.add_argument("--aim", action="store_true", help="With --case gungame: the players shoot (rixe.test.aim, needs a build "
                    "made with -ProjectDefine:RIXE_TEST_AIM=1); two players of one Blueprint team must be able to kill each other")
    ap.add_argument("--windowed", action="store_true", help="Render the client in a window (for screenshots)")
    ap.add_argument("--rename", action="store_true", help="Gun Game: rename client 1 during play and check all boards")
    ap.add_argument("--require-win", action="store_true", help="Require a Gun Game victory with the last weapon")
    ap.add_argument("--network", choices=sorted(MIN_ROUND_TRIP), help="Play the first client behind this network preset of the "
                    "engine: delays and lost packets both ways")
    ap.add_argument("--ladder", help="Gun Game: keep only these weapons of the ladder, in its order, for example "
                    "AR,Sniper,Pistol, so that three players among bots can reach the last one (default: all 8)")
    args = ap.parse_args()
    if args.case == "gungame" and args.aim and args.time_limit < 60:
        ap.error("--case gungame --aim needs a match long enough to climb the ladder: add for example --time-limit 600 --timeout 300")
    if args.require_win and (args.case != "gungame" or not args.aim):
        ap.error("--require-win requires --case gungame --aim")
    if args.rename and args.case != "gungame":
        ap.error("--rename requires --case gungame")
    if args.ladder and args.case != "gungame":
        ap.error("--ladder requires --case gungame")
    weapons = args.ladder.split(",") if args.ladder else ladder()
    try:
        short_ladder = shorter(ladder(), weapons)
    except ValueError as e:
        ap.error(str(e))

    if args.build:
        image = "fps.exe"
        exe = args.build / "fps" / "Binaries" / "Win64" / image
        launch = [str(exe), "fps"]
        logs = args.build / "fps" / "Saved" / "Logs"
    else:
        image = "UnrealEditor-Cmd.exe"
        exe = args.editor / "Engine" / "Binaries" / "Win64" / image
        project = Path(__file__).resolve().parents[1] / "fps.uproject"
        launch = [str(exe), str(project)]
        logs = project.parent / "Saved" / "Logs"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if image.encode() in subprocess.run(["tasklist", "/FI", f"IMAGENAME eq {image}"], capture_output=True).stdout:
        print(f"FAILED: another {image} is already running; wait for it to finish (one Unreal process at a time)", file=sys.stderr)
        return 2
    host_log, client_log = logs / f"{args.tag}_host.log", logs / f"{args.tag}_client.log"
    client2_log = logs / f"{args.tag}_client2.log"  # Gun Game only: with three players, two share a Blueprint team
    for old in (host_log, client_log, client2_log):
        old.unlink(missing_ok=True)

    mode = [] if args.build else ["-game"]
    gun_game = args.case == "gungame"
    rules_line, end_line = (GUN_RULES, GUN_OVER) if gun_game else (RULES, TIME_UP)
    host_args = [*launch, f"{MAP}?listen{'?GunGame' if gun_game else ''}", *mode, f"-port={args.port}", CAP_FPS, *NULL_RHI_ARGS, "-nosound", "-unattended", f"-log={host_log.name}"]
    if args.case == "time":
        host_args += [OVERRIDE.format("ScoreLimit", 1000), OVERRIDE.format("TimeLimit", args.time_limit), LOG_EVERY]
    elif gun_game:
        host_args.append(OVERRIDE.format("TimeLimit", args.time_limit))
    elif args.case == "score":
        host_args += [OVERRIDE.format("ScoreLimit", args.score_limit), LOG_EVERY]
    client_view = (["-windowed", "-ResX=960", "-ResY=540", "-WinX=40", "-WinY=40"] if args.windowed
                   else list(NULL_RHI_ARGS))
    client_args = [*launch, f"127.0.0.1:{args.port}", *mode, *client_view, CAP_FPS, "-nosound", "-unattended", f"-log={client_log.name}"]
    if args.case != "standard":
        client_args.append(LOG_EVERY)
    if gun_game:
        host_args.append(LOG_EVERY)
    host_args += short_ladder
    client_args += short_ladder
    client2_args = [a.replace(client_log.name, client2_log.name) for a in client_args]
    users: list[Path] = []
    if gun_game:
        # An empty career each, instead of the one the processes of one build share.
        root = Path(tempfile.mkdtemp(prefix="rixe-gungame-"))
        users = [root / role for role in ("host", "client1", "client2")]
        for user, options, log in zip(users, (host_args, client_args, client2_args), (host_log, client_log, client2_log)):
            user.mkdir()
            options[options.index(f"-log={log.name}")] = f"-abslog={log}"
            options.append(f"-UserDir={user}")
    commands = []
    if not args.aim:
        commands.append("rixe.test.report 1")
        client2_args.append("-ExecCmds=rixe.test.report 1")
    if gun_game and args.aim:
        host_args.append("-ExecCmds=rixe.test.aim")
        client2_args.append("-ExecCmds=rixe.test.aim")
        commands.append("rixe.test.aim")
    if args.rename:
        commands.append("rixe.test.after 8 rixe.test.rename 1 Nova")
    if args.network:
        client_args.append(f"-PktEmulationProfile={args.network}")
        commands.append("rixe.net.LogStats 2")
    if commands:
        client_args.append("-ExecCmds=" + ",".join(commands))

    steps: list[str] = []
    host = client = client2 = None
    try:
        host = subprocess.Popen(host_args)
        if not wait_for(lambda: rules_line.search(text(host_log)), args.timeout, host):
            raise RuntimeError("the host never logged its match rules")
        client = subprocess.Popen(client_args)
        if not wait_for(lambda: count(client_log, r"Welcomed by server") >= 1, args.timeout, host, client):
            raise RuntimeError("the client was not welcomed")
        if gun_game:
            client2 = subprocess.Popen(client2_args)
            if not wait_for(lambda: count(client2_log, r"Welcomed by server") >= 1, args.timeout, host, client, client2):
                raise RuntimeError("the second client was not welcomed")
        if args.case in ("time", "gungame"):
            clients = [client, client2] if gun_game else [client]
            logs_to_check = [client_log, client2_log] if gun_game else [client_log]
            if not wait_for(lambda: end_line.search(text(host_log)), args.time_limit + args.timeout, host, *clients):
                raise RuntimeError("the match did not end on time")
            if not wait_for(lambda: count(host_log, r"ProcessServerTravel") >= 1, 30, host, *clients):
                raise RuntimeError("no match restart after the end on time")
            if not wait_for(lambda: len(rules_line.findall(text(host_log))) >= 2
                            and all("----SeamlessTravel finished" in text(log) for log in logs_to_check),
                            args.timeout, host, *clients):
                raise RuntimeError("no new match clock or the client did not follow the restart")
        elif args.case == "score":
            if not wait_for(lambda: count(host_log, r"ProcessServerTravel") >= 1, args.timeout, host, client):
                raise RuntimeError("no team reached the score limit (or no restart)")
        elif not wait_for(lambda: settled_places(text(client_log)), args.timeout, host, client):
            raise RuntimeError("the client never stood still on a start")
        time.sleep(5)
    except RuntimeError as e:
        steps.append(str(e))
    finally:
        for proc in (client2, client, host):
            if proc is not None and proc.poll() is None:
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
        time.sleep(2)

    h, c, c2 = text(host_log), text(client_log), text(client2_log) if gun_game else ""
    rules = rules_line.findall(h)
    checks: dict[str, bool] = {}
    if args.case == "standard":
        checks["rules_100_600"] = bool(rules) and rules[0] == ("100", "600")
    elif args.case == "score":
        checks["rules_override"] = bool(rules) and rules[0] == (str(args.score_limit), "600")
        check_score(h, c, args.score_limit, checks)
    elif gun_game:
        checks["rules_override"] = bool(rules) and rules[0] == str(args.time_limit)
        checks["gun_game_over"] = bool(GUN_OVER.search(h))
        # One ladder per match: the mode must survive the restart, and no match may fall back to team rules.
        checks["gun_game_every_match"] = GUN_ON.findall(h)[:2] == [str(len(weapons))] * 2 and not RULES.search(h)
        check_free_for_all(h, [c, c2], args.aim, checks, weapons)
        check_careers([career(user) for user in users], h, checks)
        checks["distinctions_agree"] = distinctions_agree(h, [c, c2])
        if args.require_win:
            checks["last_weapon_win"] = last_weapon_win(h, weapons)
        checks["client2_followed_restart"] = "----SeamlessTravel finished" in c2
        checks["client2_stayed_connected"] = c2.count("Welcomed by server") == 1
        if args.rename:
            checks["live_rename"] = live_rename(h, c)
        for ln in re.findall(r"Gun Game (?:death|over|time up):.*", h)[:30]:
            print("  " + ln)
    else:
        checks["rules_override"] = bool(rules) and rules[0] == ("1000", str(args.time_limit))
        checks["distinctions_agree"] = distinctions_agree(h, [c])
        up = TIME_UP.search(h)
        if up:
            red, blue, result = int(up.group(1)), int(up.group(2)), up.group(3)
            expected = "red wins" if red > blue else ("blue wins" if blue > red else "draw")
            checks["result_matches_scores"] = result == expected
            print(f"time up: red {red}, blue {blue}, {result}")
        else:
            checks["result_matches_scores"] = False
    if args.case in ("time", "gungame"):
        checks["restarted"] = "ProcessServerTravel" in h and len(rules) >= 2
        checks["client_followed_restart"] = "----SeamlessTravel finished" in c
        checks["client_stayed_connected"] = c.count("Welcomed by server") == 1
    check_spawns(h, [] if args.aim else ([c, c2] if gun_game else [c]), checks)
    checks["client_welcomed"] = "Welcomed by server" in c
    if args.network:
        checks["client_network_was_slow"] = slow_network(c, args.network)
    bad = [ln for ln in (h + c + c2).splitlines() if BAD.search(ln)]
    checks["no_errors"] = not bad
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    for ln in bad[:10]:
        print("  " + ln[:200])
    for s in steps:
        print(f"STEP FAILED: {s}")
    ok = all(checks.values()) and not steps
    print("PASSED" if ok else "FAILED", f"(logs: {host_log}, {client_log})")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

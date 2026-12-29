#!/usr/bin/env python3
"""The host and the players see the same match, before and after a restart. Windows, one PC, packaged test build.

The host decides everything; each player only sees a copy of it, later. This test measures the difference. A listen
host with its bots and two players, one of them behind the engine's "bad" network (100 to 200 ms and 5 % of the packets
lost each way), run and shoot, and the host puts them on the weapons that lie on the map (rixe.test.fetch). After a
restart a third player joins the match that is going on. Ten times per second each game writes what it has of every
character, door, movable prop and weapon of the map (rixe.test.where). All the games run on the same PC, so their lines
can be put side by side by the clock. For each
line of a player, in each match:
  * place: a character must be where the host had it at some moment close in time (a delay is normal, a place where the
    host never had it is not). A character the host sees at rest must be at the same place. The player's own character
    walks ahead of the host: when the host puts it elsewhere (on a weapon of the map), it may be off its path by what it
    walks during one round trip and the time between two lines, but not for long;
  * presence: a living character of the host must be there, and no character that the host does not have;
  * team and weapon must be the ones of the host, and the health of the characters of the players too. The health of the
    bots stays on the host: the players' games always show it full, and it is not judged;
  * doors must be open or closed as on the host, and at the end of their movement;
  * a prop of the map that something could move must be where the host has it: characters stand on it and hide behind it;
  * a weapon that lies on the map must be shown or taken as on the host, also for the player who joined later;
  * the host must rarely put a player with a perfect network back at another place;
  * once a player is in a match, their game must have characters until its end, and never lose the connection.
Each difference that lasts less than GRACE seconds is a delay and is only measured.

It says nothing about the picture on the screen, the direction characters look in, or a real network.
Exit code 3: nothing was wrong, but something needed to judge did not happen (no door used, player who did not move...).
Each client needs usable NetStats after warm-up. A perfect network also requires a recorded correction count, even for zero.

Example:
  python Tools/net_convergence_test.py --build D:/RIXE_Builds/dev-<sha>-aim/Windows
  python Tools/net_convergence_test.py --read Saved/Logs/convergence_xxxx     (judges the logs of an earlier run again)
"""
from __future__ import annotations

import argparse
import math
import re
import statistics
import subprocess
import sys
import tempfile
import time
from bisect import bisect_left, bisect_right
from collections import Counter, defaultdict
from pathlib import Path
from typing import NamedTuple

from match_rules_test import CAP_FPS, NULL_RHI_ARGS
from net_conditions_test import LOST, MAPS, PROFILES, SCRIPT_ERRORS, SHORT_MATCH, count, kill, lines, stats, text
from net_moderation_test import all_names, last_names, wait_for

ROOT = Path(__file__).resolve().parents[1]
PORT = 7794
INCONCLUSIVE = 3
FAILURE = "failure.txt"     # in the evidence folder: what stopped the run
STOP_AT = "intentional_stop.txt"  # common wall clock immediately before intentional sequential cleanup
PLAYERS = {"Axolotl": "bad", "Quetzal": "none"}     # name: network profile
LATE = {"Ocelot": "average"}                        # same, for the player who joins a match that is going on
EVERYONE = {**PLAYERS, **LATE}
TOOK = re.compile(r"LogRixeWeapon: \S+ took \S+: index")     # the host: a character took a weapon that lay on the map
TRAVELLED = "----SeamlessTravel finished"         # a game is in the next match
WHERE = re.compile(r"Where: clock=([\d.]+) time=([\d.]+) (.*)")
SHOW_CORRECTIONS = "p.NetShowCorrections 1"
CORRECTIONS_ENABLED = re.compile(rf'(?<!\w){re.escape(SHOW_CORRECTIONS)}(?=[\s,"]|$)')
CORRECTION = re.compile(r"\*\*\* Client: Error for ")    # the host put this player back at another place
MAX_CORRECTIONS = 100   # in a run, for a player with a perfect network: 21 and 27 measured, 229 and 264 when the
                        # bullets of a player stood in their own way
GRACE = 1.5             # seconds: a difference that lasts longer is not a delay
BODY = 84.0             # cm: width of a character
BLINK = 0.7             # seconds: a weapon of the map that comes back under a character is taken again at once. A player sees that
                        # for a moment (0.3 measured on a bad network), the line of the host every 0.1 s may not show it
AT_REST = 5.0           # cm: a character that moved less than this on the host during GRACE is at rest
REST_TOLERANCE = 20.0   # cm
SILENCE = GRACE + 0.5   # seconds without any character in the game of a player: more is not a slow line
WALK = 600.0            # cm/s, speed of the players of this test
LINES = 0.1             # seconds between two lines of a game: what was walked since the last one is not known
WALKED = 2000.0         # cm the player must walk in each match, for the check of their own character to mean something


class Character(NamedTuple):
    team: int
    hp: float
    weapon: str
    at: tuple[float, float, float]


class Sample(NamedTuple):
    clock: float
    match: int
    characters: dict[str, Character]
    doors: dict[str, tuple[bool, float]]
    own: str        # the character of the player of this game
    props: dict[str, tuple[float, float, float]] = {}
    pickups: dict[str, bool] = {}   # weapons that lie on the map: shown (True) or taken
    alone: str = ""     # why the player has no character of their own: state, body, has a player state, is held by this player


class Track:
    """What the host had of one character, door or prop, in the order of time."""

    def __init__(self) -> None:
        self.clocks: list[float] = []
        self.values: list = []

    def add(self, clock: float, value) -> None:
        self.clocks.append(clock)
        self.values.append(value)

    def between(self, start: float, stop: float) -> list:
        return self.values[bisect_left(self.clocks, start):bisect_right(self.clocks, stop)]


def samples(log: str) -> list[Sample]:
    """The lines of one game. Between two matches the world is empty for a moment (its time goes on), which can be shorter than
    the time between two lines: the end of the travel is looked at too."""
    out: list[Sample] = []
    match, empty = 0, False
    previous_ids: set[str] = set()
    for m in re.finditer(f"{TRAVELLED}|{WHERE.pattern}", log):
        if m.group() == TRAVELLED:
            empty = bool(out)
            previous_ids = set(out[-1].characters) if out else set()
            continue
        characters, doors, props, pickups, own, why = {}, {}, {}, {}, "", ""
        for part in m.group(3).split():
            fields = part[1:].split(",")
            if part[0] == "c":
                name, team, hp, weapon, *at = fields
                characters[name] = Character(int(team), float(hp), weapon, tuple(map(float, at)))
            elif part[0] == "o":
                own = fields[0]
            elif part[0] == "u":
                why = part[1:]
            elif part[0] == "p":
                props[fields[0]] = tuple(map(float, fields[1:]))
            elif part[0] == "k":
                pickups[fields[0]] = fields[1] == "1"
            else:
                doors[fields[0]] = (fields[1] == "1", float(fields[2]))
        if not characters:
            # A client can still report the old characters after TRAVELLED, then
            # an empty world. The marker already counted that transition.
            if not previous_ids:
                empty = bool(out)
            continue
        if previous_ids and not previous_ids.issuperset(characters):
            previous_ids.clear()
        match += empty
        empty = False
        out.append(Sample(float(m.group(1)), match, characters, doors, own, props, pickups, why))
    return out


def off_the_path(at: tuple, path: list[tuple]) -> float:
    """Distance from a place to the nearest point of a path."""
    best = min(math.dist(at, p) for p in path)
    for a, b in zip(path, path[1:]):
        length = math.dist(a, b) ** 2
        if length:
            k = max(0.0, min(1.0, sum((p - q) * (r - q) for p, q, r in zip(at, a, b)) / length))
            best = min(best, math.dist(at, [q + k * (r - q) for q, r in zip(a, b)]))
    return best


def percentile(values: list[float], share: float) -> float:
    return sorted(values)[min(len(values) - 1, int(len(values) * share))]


class View:
    """What one player had in one match, compared with the host."""

    def __init__(self, host: list[Sample], player: list[Sample], people: set[str], round_trip: float = 0.0,
                 end: float = math.inf) -> None:
        """"end": moment when the games were closed."""
        self.people = people                # the characters of the players
        self.own_limit = max(BODY, WALK * (round_trip + LINES))     # round_trip in seconds
        self.characters: dict[str, Track] = defaultdict(Track)
        self.doors: dict[str, Track] = defaultdict(Track)
        self.props: dict[str, Track] = defaultdict(Track)
        self.pickups: dict[str, Track] = defaultdict(Track)
        for s in host:
            for name, c in s.characters.items():
                self.characters[name].add(s.clock, c)
            for name, d in s.doors.items():
                self.doors[name].add(s.clock, d)
            for name, at in s.props.items():
                self.props[name].add(s.clock, at)
            for name, shown in s.pickups.items():
                self.pickups[name].add(s.clock, shown)
        self.path: list[float] = []         # distances between each character and its path on the host
        self.rest: list[float] = []         # same for the characters at rest on the host
        self.own: list[float] = []          # same as path for the character of the player, who is ahead of the host
        self.away_since: dict[str, float] = {}      # clock since which a character is off its path
        self.longest_away: dict[str, float] = {}    # seconds in a row
        self.own_away = 0.0                 # same for the character of the player
        self.walked = 0.0                   # cm, by the character of the player
        self.wrong: dict[str, int] = defaultdict(int)
        self.gun_since: dict[str, float] = {}       # clock since which a weapon of the map is not as on the host
        self.prop_away = 0.0                # cm, the farthest that a prop was from its path on the host
        # The first and last moments of a match have nothing to be compared with.
        start = max(host[0].clock, player[0].clock) + GRACE
        self.used = [s for s in player if start <= s.clock <= host[-1].clock - GRACE]
        for s in self.used:
            self.compare(s)
        self.door_uses = self.hits = self.taken = 0     # on the host, while the player was compared with it
        self.silence = 0.0                  # longest time without any character, from the first line compared to the end of the match
        if self.used:
            first, last = self.used[0].clock, self.used[-1].clock
            opened = [[d[0] for d in t.between(first, last)] for t in self.doors.values()]
            health = [[c.hp for c in t.between(first, last)] for n, t in self.characters.items() if n in people]
            self.door_uses = sum(a != b for v in opened for a, b in zip(v, v[1:]))
            weapons = [t.between(first, last) for t in self.pickups.values()]
            self.taken = sum(a and not b for v in weapons for a, b in zip(v, v[1:]))
            self.hits = sum(b < a for v in health for a, b in zip(v, v[1:]))
            clocks = [s.clock for s in player if s.clock >= first] + [min(host[-1].clock, end)]
            self.silence = max(b - a for a, b in zip(clocks, clocks[1:]))
        for a, b in zip(self.used, self.used[1:]):
            if a.own == b.own and a.own in a.characters and a.own in b.characters:
                step = math.dist(a.characters[a.own].at, b.characters[b.own].at)
                if step <= 2 * WALK * (b.clock - a.clock) + BODY:   # more: put on a weapon of the map, or appeared again
                    self.walked += step

    def compare(self, s: Sample) -> None:
        off: dict[str, float] = {}
        for name, track in self.characters.items():
            before = track.between(s.clock - GRACE, s.clock)
            # One that the host removed (a bot gives its place to a player who joins) is not expected any more.
            expected = (len(before) >= 2 and all(c.hp > 0 for c in before)
                        and track.clocks[0] <= s.clock - GRACE and s.clock <= track.clocks[-1])
            if expected and name not in s.characters:
                self.wrong[f"character {name} of the host is missing"] += 1
        for name, c in s.characters.items():
            near = self.characters[name].between(s.clock - GRACE, s.clock + GRACE) if name in self.characters else []
            if not near:
                self.wrong[f"character {name} is not on the host"] += 1
                continue
            if c.team not in {h.team for h in near}:
                self.wrong[f"team of {name}"] += 1
            if c.weapon not in {h.weapon for h in near}:
                self.wrong[f"weapon of {name}"] += 1
            # A player hurt while appearing: the host may already have the loss at its first line.
            known = self.characters[name].clocks[0] <= s.clock - GRACE
            if name in self.people and known and not min(h.hp for h in near) - 1 <= c.hp <= max(h.hp for h in near) + 1:
                self.wrong[f"health of {name}"] += 1
            if all(h.hp > 0 for h in near):
                path = [h.at for h in near]
                away = off_the_path(c.at, path)
                (self.own if name == s.own else self.path).append(away)
                if away > BODY:
                    off[name] = self.away_since.get(name, s.clock)
                    if name == s.own:
                        self.own_away = max(self.own_away, s.clock - off[name])
                    else:
                        self.longest_away[name] = max(self.longest_away.get(name, 0.0), s.clock - off[name])
                if all(math.dist(p, path[0]) <= AT_REST for p in path):
                    self.rest.append(math.dist(c.at, path[0]))
        self.away_since = off
        for name, track in self.doors.items():
            near = track.between(s.clock - GRACE, s.clock + GRACE)
            if name not in s.doors:
                self.wrong[f"door {name} is missing"] += 1
            elif near and s.doors[name][0] not in {d[0] for d in near}:
                self.wrong[f"door {name} open or closed"] += 1
            elif near and len({d[0] for d in near}) == 1 and abs(s.doors[name][1] - near[0][0]) > 0.05:
                self.wrong[f"door {name} not at the end of its movement"] += 1
        for name, track in self.props.items():
            near = track.between(s.clock - GRACE, s.clock + GRACE)
            if name not in s.props:
                self.wrong[f"prop {name} is missing"] += 1
            elif near:
                away = off_the_path(s.props[name], near)
                self.prop_away = max(self.prop_away, away)
                if away > REST_TOLERANCE:
                    self.wrong[f"prop {name} elsewhere than on the host"] += 1
        for name, track in self.pickups.items():
            near = track.between(s.clock - GRACE, s.clock + GRACE)
            if name not in s.pickups:
                self.wrong[f"weapon of the map {name} is missing"] += 1
            elif not near or s.pickups[name] in near:
                self.gun_since.pop(name, None)
            elif s.clock - self.gun_since.setdefault(name, s.clock) > BLINK:
                self.wrong[f"weapon of the map {name} {'shown' if s.pickups[name] else 'taken'}, not as on the host"] += 1

    def problems(self) -> list[str]:
        out = [f"{what}: {n} lines" for what, n in self.wrong.items()]
        for whose, values, limit in (("the other characters", self.path, BODY), ("the character of the player", self.own, self.own_limit)):
            if values and percentile(values, 0.99) > limit:
                out.append(f"{whose} away from the path on the host: 99 % within {percentile(values, 0.99):.0f} cm, "
                           f"wanted {limit:.0f}")
        for whose, away in (("the character of the player", self.own_away), *((f"character {n}", t) for n, t in self.longest_away.items())):
            if away > GRACE:
                out.append(f"{whose} more than {BODY:.0f} cm away from the path on the host during {away:.1f} s")
        if self.silence > SILENCE:
            out.append(f"no character during {self.silence:.1f} s while the match went on")
        if self.rest and percentile(self.rest, 0.99) > REST_TOLERANCE:
            out.append(f"characters at rest elsewhere than on the host: 99 % within {percentile(self.rest, 0.99):.0f} cm, "
                       f"wanted {REST_TOLERANCE:.0f}")
        return out

    def summary(self) -> str:
        def spread(values: list[float]) -> str:
            return "none" if not values else (f"{len(values)} places, half within {statistics.median(values):.0f} cm, 95 % {percentile(values, 0.95):.0f}, "
                                              f"99 % {percentile(values, 0.99):.0f}, all {max(values):.0f}")
        return (f"{len(self.used)} lines, {len(self.characters)} characters, {self.hits} losses of health by players, {self.door_uses} door uses, "
                f"at most {self.silence:.1f} s without a character\n    others, from their path on the host: {spread(self.path)}, "
                f"one over {BODY:.0f} cm for {max(self.longest_away.values(), default=0.0):.1f} s at most\n    own character, which walked "
                f"{self.walked / 100:.0f} m: {spread(self.own)}, over {BODY:.0f} cm for {self.own_away:.1f} s at most\n"
                f"    at rest on the host: {spread(self.rest)}\n    {len(self.props)} movable props, at most {self.prop_away:.0f} cm from their path on the host"
                f"\n    {len(self.pickups)} weapons lie on the map, taken {self.taken} times")


def whole_lines(path: Path) -> str:
    """A log without its last line when a closed game left it unfinished."""
    return text(path).rpartition("\n")[0]


def nothing_to_miss(host: list[Sample]) -> list[str]:
    """Why a player who joins now would see the right weapons even from a host that says nothing of what was taken.
    "host": what the host had of this match until now."""
    if not host or not host[-1].pickups:
        return []
    out = []
    if all(host[-1].pickups.values()):
        out.append("no weapon of the map was taken at that moment")
    began: dict[str, str] = {}
    for s in host:
        for name, c in s.characters.items():
            if c.weapon != "none":
                began.setdefault(name, c.weapon)
    if all(c.weapon in ("none", began.get(name)) for name, c in host[-1].characters.items()):
        out.append("every character had their first weapon")
    return out


def read_stop_at(logs: Path) -> float | None:
    """Only a successful play() may attest an intentional stop. Old or malformed evidence remains conservative."""
    if (logs / FAILURE).exists():
        return None
    try:
        value = float((logs / STOP_AT).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    return value if math.isfinite(value) and value > 0 else None


def judge(logs: dict[str, str], matches: int = 2, round_trips: dict[str, float] | None = None,
          late: tuple[str, ...] = (), stop_at: float | None = None) -> tuple[list[str], list[str]]:
    """(problems, reasons to say nothing) from the logs of the host ("host") and of the players, and their round trips (s).
    "late": the players who join a match that is going on. One whole match is enough for them."""
    problems: list[str] = []
    unsure: list[str] = []
    read = {n: samples(log) for n, log in logs.items()}
    if stop_at is not None:
        # Do not count staggered teardown as lost character samples. Earlier gaps remain judged.
        read = {n: [s for s in game if s.clock <= stop_at] for n, game in read.items()}
    host = read["host"]
    if not host:
        return [], ["the host wrote no line"]
    door_uses = hits = 0
    # The players are closed first: the end is the last line of a game of a player, even one without characters.
    end = max((float(m.group(1)) for name, log in logs.items() if name != "host" for m in WHERE.finditer(log)), default=math.inf)
    if stop_at is not None:
        end = stop_at  # the intended end also detects loss of all client logs before teardown
    people = {s.own for game in read.values() for s in game if s.own}
    for name in (n for n in logs if n != "host"):
        player = read[name]
        if not player:
            unsure.append(f"{name} wrote no line")
            continue
        first = next((s.match for s in reversed(host) if s.clock <= player[0].clock), 0)    # the match the player came into
        if name in late:
            came = [s for s in host if s.match == first and s.clock <= player[0].clock]
            print(f"{name} joined match {first + 1} of the host after {player[0].clock - came[0].clock if came else 0:.0f} s", flush=True)
            unsure += [f"{name} joined, but {why}" for why in nothing_to_miss(came)]
        judged = 0
        for match in sorted({s.match for s in player}):
            theirs, ours = [s for s in player if s.match == match], [s for s in host if s.match == match + first]
            if not ours:
                continue
            view = View(ours, theirs, people, (round_trips or {}).get(name, 0.0), end)
            print(f"{name}, match {match + 1}: {view.summary()}", flush=True)
            problems += [f"{name}, match {match + 1}: {p}" for p in view.problems()]
            if len(view.used) < 100:
                continue    # the end of the match the player came into
            door_uses += view.door_uses
            hits += view.hits
            if view.pickups and not view.taken:
                unsure.append(f"{name}, match {match + 1}: no weapon of the map was taken")
            judged += bool(view.path) and bool(view.own)
            alone = Counter(s.alone for s in theirs if s.alone)
            if alone:
                print(f"    no character of their own in {alone.total()} lines of {len(theirs)}: {dict(alone)}", flush=True)
            if view.walked < WALKED:
                unsure.append(f"{name}, match {match + 1}: the player only walked {view.walked / 100:.0f} m")
        wanted = 1 if name in late else matches
        if judged < wanted:
            unsure.append(f"{name}: {judged} matches could be compared, {wanted} wanted")
    if any(s.doors for s in host) and not door_uses:
        unsure.append("no door was used")
    if not hits:
        unsure.append("no player lost health")
    return problems, unsure


def corrections(log: str) -> int | None:
    """How often the host put the player of this log back. None: not recorded, the game ran without SHOW_CORRECTIONS."""
    return len(CORRECTION.findall(log)) if CORRECTIONS_ENABLED.search(log) else None


def client_stats(path: Path) -> dict | None:
    """Malformed numbers must neither widen the path tolerance nor stop the other checks."""
    try:
        network = stats(path, "client")
    except (ValueError, OverflowError):
        return None
    return network if network and all(math.isfinite(value) for value in network.values()) else None


def play(exe: Path, logs: Path, map_name: str, timeout: int, *options: str) -> None:
    """Two players follow a restart, a third one joins, all follow another restart and play on. Raises RuntimeError."""
    procs: list[subprocess.Popen] = []

    def launch(name: str, target: str, cmds: str, *extra: str) -> subprocess.Popen:
        user = logs / f"user_{name}"
        user.mkdir()
        procs.append(subprocess.Popen([str(exe), "fps", target, *NULL_RHI_ARGS, CAP_FPS, "-nosound", "-unattended", "-nosteam",
                                       f"-ExecCmds=rixe.test.where, {cmds}", f"-abslog={logs / name}.log", f"-UserDir={user}", *options, *extra]))
        return procs[-1]

    def step(label: str, cond) -> None:
        if not wait_for(cond, timeout, *procs):
            raise RuntimeError(f"not reached: {label}")
        print("ok: " + label, flush=True)

    def join(players: dict[str, str]) -> None:
        for name, profile in players.items():
            launch(name, f"127.0.0.1:{PORT}",
                   f"{SHOW_CORRECTIONS}, rixe.net.LogStats 2, rixe.test.rename 1 {name}, rixe.test.aim, rixe.test.after 2 Input.+key W 1",
                   *filter(None, [PROFILES[profile]]))

    def restart(players: dict[str, str], label: str) -> None:
        before = {n: count(logs / f"{n}.log", TRAVELLED) for n in players}
        step(label, lambda: all(count(logs / f"{n}.log", TRAVELLED) > before[n] for n in players))

    try:
        launch("host", f"{MAPS[map_name]}?listen", "rixe.test.report 2, rixe.test.fetch 3", f"-port={PORT}", SHORT_MATCH)
        step("host listening", lambda: f"listening on port {PORT}" in text(logs / "host.log"))
        join(PLAYERS)
        step("both players in the match", lambda: ({f"{n}1" for n in PLAYERS} <= all_names(logs / "host.log")
                                                   and len(last_names(logs / "host.log")) == 1 + len(PLAYERS)))
        time.sleep(20)
        restart(PLAYERS, "both players followed a restart")
        join(LATE)
        step("a third player joined the match", lambda: ({f"{n}1" for n in LATE} <= all_names(logs / "host.log")
                                                         and len(last_names(logs / "host.log")) == 1 + len(EVERYONE)))
        restart(EVERYONE, "the three players followed a restart")
        time.sleep(35)
        stop_at = time.time()  # common clock, before the final liveness check and the intentional teardown
        if any(p.poll() is not None for p in procs):
            raise RuntimeError("a game closed before the end")
        (logs / STOP_AT).write_text(f"{stop_at:.6f}\n", encoding="utf-8")
    finally:
        for proc in reversed(procs):
            kill(proc)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    what = ap.add_mutually_exclusive_group(required=True)
    what.add_argument("--build", type=Path, help="Packaged Windows folder with the test aim")
    what.add_argument("--read", type=Path, help="Evidence folder of an earlier run: judge it again, play nothing")
    ap.add_argument("--map", choices=MAPS, default="arena")
    ap.add_argument("--timeout", type=int, default=240, help="Seconds allowed for each step")
    ap.add_argument("--loose-props", action="store_true", help="Leave the crates of the map to physics, as before their correction: the test must fail")
    ap.add_argument("--loose-pickups", action="store_true", help="Let each game decide which weapons of the map are taken, as before: the test must fail")
    ap.add_argument("--old-taken-index", action="store_true", help="Do not tell the players that a weapon was taken in hand, as before: the test must fail")
    ap.add_argument("--logs", type=Path, default=ROOT / "Saved" / "Logs", help="Parent of the new evidence directory")
    args = ap.parse_args()
    problems: list[str] = []
    logs = args.read
    if args.build:
        exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
        if not exe.is_file():
            ap.error(f"{exe} not found")
        if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
            print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
            return 2
        args.logs.mkdir(parents=True, exist_ok=True)
        logs = Path(tempfile.mkdtemp(prefix="convergence_", dir=args.logs.resolve()))
        print(f"Local evidence: {logs}", flush=True)
        try:
            play(exe, logs, args.map, args.timeout, *(option for option, wanted in (("-RixeLooseProps", args.loose_props), ("-RixeLoosePickups", args.loose_pickups),
                                                                               ("-RixeOldTakenIndex", args.old_taken_index)) if wanted))
        except RuntimeError as e:
            (logs / FAILURE).write_text(str(e), encoding="utf-8")
    if (logs / FAILURE).is_file():      # also when an earlier run is judged again
        problems.append((logs / FAILURE).read_text(encoding="utf-8"))
    networks = {n: client_stats(logs / f"{n}.log") for n in EVERYONE}
    found, unsure = judge({n: whole_lines(logs / f"{n}.log") for n in ("host", *EVERYONE)}, late=tuple(LATE),
                          round_trips={n: s["rtt_med"] / 1000 for n, s in networks.items() if s},
                          stop_at=read_stop_at(logs))
    problems += found
    problems += [f"script error in {p.name}: {ln}" for p in sorted(logs.glob("*.log")) for ln in lines(p, SCRIPT_ERRORS)[:3]]
    problems += [f"{n} lost the connection: {ln}" for n in EVERYONE for ln in lines(logs / f"{n}.log", LOST)[:2]]
    took = len(TOOK.findall(text(logs / "host.log")))
    print(f"The characters took {took} weapons of the map", flush=True)
    if not took and " k" in text(logs / "host.log"):
        unsure.append("no character took a weapon of the map")
    for name, profile in EVERYONE.items():
        network = networks[name]
        put_back = corrections(text(logs / f"{name}.log"))
        print(f"{name}, network {profile}: {network}, put back at another place by the host: "
              + ("not recorded" if put_back is None else f"{put_back} times"))
        if profile == "none":
            if put_back is None:
                unsure.append(f"{name}: corrections not recorded")
            elif put_back > MAX_CORRECTIONS:
                problems.append(f"{name}: put back at another place by the host {put_back} times, "
                                f"at most {MAX_CORRECTIONS} expected on a perfect network")
        if not network:
            unsure.append(f"{name}: no usable client NetStats")
        elif profile == "bad" and network["rtt_med"] < 200:
            unsure.append(f"{name} did not have the bad network")
    for problem in problems:
        print("  - " + problem, file=sys.stderr)
    for reason in unsure:
        print("  ? " + reason, file=sys.stderr)
    if problems:
        print("FAILED", file=sys.stderr)
        return 1
    if unsure:
        print("INCONCLUSIVE")
        return INCONCLUSIVE
    print("PASSED: the players had the match of the host, before and after a restart")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

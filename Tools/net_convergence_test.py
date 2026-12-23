#!/usr/bin/env python3
"""The host and the players see the same match, before and after a restart. Windows, one PC, packaged test build.

The host decides everything; each player only sees a copy of it, later. This test measures the difference. A listen
host with its bots and two players, one of them behind the engine's "bad" network (100 to 200 ms and 5 % of the packets
lost each way), run and shoot. Ten times per second each game writes what it has of every character and door
(rixe.test.where). All the games run on the same PC, so their lines can be put side by side by the clock. For each
line of a player, in each match:
  * place: a character must be where the host had it at some moment close in time (a delay is normal, a place where the
    host never had it is not). A character the host sees at rest must be at the same place. The player's own character
    walks ahead of the host: it may be off its path by what it walks during one round trip, but not for long;
  * presence: a living character of the host must be there, and no character that the host does not have;
  * team and weapon must be the ones of the host, and the health of the characters of the players too. The health of the
    bots stays on the host: the players' games always show it full, and it is not judged;
  * doors must be open or closed as on the host, and at the end of their movement.
Each difference that lasts less than GRACE seconds is a delay and is only measured.

It says nothing about the picture on the screen, the direction characters look in, or a real network.
Exit code 3: nothing was wrong, but something needed to judge did not happen (no door used, player who did not move...).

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
from collections import defaultdict
from pathlib import Path
from typing import NamedTuple

from match_rules_test import CAP_FPS
from net_conditions_test import MAPS, PROFILES, SCRIPT_ERRORS, SHORT_MATCH, count, kill, lines, stats, text
from net_moderation_test import last_names, wait_for

ROOT = Path(__file__).resolve().parents[1]
PORT = 7794
INCONCLUSIVE = 3
PLAYERS = {"Axolotl": "bad", "Quetzal": "none"}     # name: network profile
WHERE = re.compile(r"Where: clock=([\d.]+) time=([\d.]+) (.*)")
CORRECTION = re.compile(r"\*\*\* Client: Error for ")    # the host put this player back at another place
GRACE = 1.5             # seconds: a difference that lasts longer is not a delay
BODY = 84.0             # cm: width of a character
AT_REST = 5.0           # cm: a character that moved less than this on the host during GRACE is at rest
REST_TOLERANCE = 20.0   # cm
WALK = 600.0            # cm/s, speed of the players of this test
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


class Track:
    """What the host had of one character or door, in the order of time."""

    def __init__(self) -> None:
        self.clocks: list[float] = []
        self.values: list = []

    def add(self, clock: float, value) -> None:
        self.clocks.append(clock)
        self.values.append(value)

    def between(self, start: float, stop: float) -> list:
        return self.values[bisect_left(self.clocks, start):bisect_right(self.clocks, stop)]


def samples(log: str) -> list[Sample]:
    """The lines of one game. Between two matches the world is empty for a moment (its time goes on)."""
    out: list[Sample] = []
    match, empty = 0, False
    for m in WHERE.finditer(log):
        characters, doors, own = {}, {}, ""
        for part in m.group(3).split():
            fields = part[1:].split(",")
            if part[0] == "c":
                name, team, hp, weapon, *at = fields
                characters[name] = Character(int(team), float(hp), weapon, tuple(map(float, at)))
            elif part[0] == "o":
                own = fields[0]
            else:
                doors[fields[0]] = (fields[1] == "1", float(fields[2]))
        if not characters:
            empty = bool(out)
            continue
        match += empty
        empty = False
        out.append(Sample(float(m.group(1)), match, characters, doors, own))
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

    def __init__(self, host: list[Sample], player: list[Sample], people: set[str], round_trip: float = 0.0) -> None:
        self.people = people                # the characters of the players
        self.own_limit = max(BODY, WALK * round_trip)   # round_trip in seconds
        self.characters: dict[str, Track] = defaultdict(Track)
        self.doors: dict[str, Track] = defaultdict(Track)
        for s in host:
            for name, c in s.characters.items():
                self.characters[name].add(s.clock, c)
            for name, d in s.doors.items():
                self.doors[name].add(s.clock, d)
        self.path: list[float] = []         # distances between each character and its path on the host
        self.rest: list[float] = []         # same for the characters at rest on the host
        self.own: list[float] = []          # same as path for the character of the player, who is ahead of the host
        self.away_since: float | None = None    # clock since which the character of the player is off its path
        self.longest_away = 0.0             # seconds in a row
        self.walked = 0.0                   # cm, by the character of the player
        self.wrong: dict[str, int] = defaultdict(int)
        self.door_uses = sum(a[0] != b[0] for t in self.doors.values() for a, b in zip(t.values, t.values[1:]))
        self.hits = sum(b.hp < a.hp for n, t in self.characters.items() if n in people for a, b in zip(t.values, t.values[1:]))
        # The first and last moments of a match have nothing to be compared with.
        start = max(host[0].clock, player[0].clock) + GRACE
        self.used = [s for s in player if start <= s.clock <= host[-1].clock - GRACE]
        for s in self.used:
            self.compare(s)
        for a, b in zip(self.used, self.used[1:]):
            if a.own == b.own and a.own in a.characters and a.own in b.characters:
                self.walked += math.dist(a.characters[a.own].at, b.characters[b.own].at)

    def compare(self, s: Sample) -> None:
        for name, track in self.characters.items():
            before = track.between(s.clock - GRACE, s.clock)
            expected = len(before) >= 2 and all(c.hp > 0 for c in before) and track.clocks[0] <= s.clock - GRACE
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
                if name == s.own:
                    self.away_since = None if away <= BODY else self.away_since or s.clock
                    self.longest_away = max(self.longest_away, s.clock - (self.away_since or s.clock))
                if all(math.dist(p, path[0]) <= AT_REST for p in path):
                    self.rest.append(math.dist(c.at, path[0]))
        for name, track in self.doors.items():
            near = track.between(s.clock - GRACE, s.clock + GRACE)
            if name not in s.doors:
                self.wrong[f"door {name} is missing"] += 1
            elif near and s.doors[name][0] not in {d[0] for d in near}:
                self.wrong[f"door {name} open or closed"] += 1
            elif near and len({d[0] for d in near}) == 1 and abs(s.doors[name][1] - near[0][0]) > 0.05:
                self.wrong[f"door {name} not at the end of its movement"] += 1

    def problems(self) -> list[str]:
        out = [f"{what}: {n} lines" for what, n in self.wrong.items()]
        for whose, values, limit in (("the other characters", self.path, BODY), ("the character of the player", self.own, self.own_limit)):
            if values and percentile(values, 0.99) > limit:
                out.append(f"{whose} away from the path on the host: 99 % within {percentile(values, 0.99):.0f} cm, "
                           f"wanted {limit:.0f}")
        if self.longest_away > GRACE:
            out.append(f"the character of the player more than {BODY:.0f} cm away from the path on the host during {self.longest_away:.1f} s")
        if self.rest and percentile(self.rest, 0.99) > REST_TOLERANCE:
            out.append(f"characters at rest elsewhere than on the host: 99 % within {percentile(self.rest, 0.99):.0f} cm, "
                       f"wanted {REST_TOLERANCE:.0f}")
        return out

    def summary(self) -> str:
        def spread(values: list[float]) -> str:
            return "none" if not values else (f"{len(values)} places, half within {statistics.median(values):.0f} cm, 95 % {percentile(values, 0.95):.0f}, "
                                              f"99 % {percentile(values, 0.99):.0f}, all {max(values):.0f}")
        return (f"{len(self.used)} lines, {len(self.characters)} characters, {self.hits} losses of health by players, {self.door_uses} door uses\n"
                f"    others, from their path on the host: {spread(self.path)}\n    own character, which walked {self.walked / 100:.0f} m: "
                f"{spread(self.own)}, over {BODY:.0f} cm for {self.longest_away:.1f} s at most\n    at rest on the host: {spread(self.rest)}")


def judge(logs: dict[str, str], matches: int = 2, round_trips: dict[str, float] | None = None) -> tuple[list[str], list[str]]:
    """(problems, reasons to say nothing) from the logs of the host ("host") and of the players, and their round trips (s)."""
    problems: list[str] = []
    unsure: list[str] = []
    read = {n: samples(log) for n, log in logs.items()}
    host = read["host"]
    if not host:
        return [], ["the host wrote no line"]
    door_uses = hits = 0
    people = {s.own for game in read.values() for s in game if s.own}
    for name in (n for n in logs if n != "host"):
        player = read[name]
        if not player:
            unsure.append(f"{name} wrote no line")
            continue
        first = next((s.match for s in reversed(host) if s.clock <= player[0].clock), 0)    # the match the player came into
        judged = 0
        for match in sorted({s.match for s in player}):
            theirs, ours = [s for s in player if s.match == match], [s for s in host if s.match == match + first]
            if not ours:
                continue
            view = View(ours, theirs, people, (round_trips or {}).get(name, 0.0))
            print(f"{name}, match {match + 1}: {view.summary()}", flush=True)
            problems += [f"{name}, match {match + 1}: {p}" for p in view.problems()]
            door_uses += view.door_uses
            hits += view.hits
            if len(view.used) < 100:
                continue    # the end of the match the player came into
            judged += bool(view.path) and bool(view.own)
            if view.walked < WALKED:
                unsure.append(f"{name}, match {match + 1}: the player only walked {view.walked / 100:.0f} m")
        if judged < matches:
            unsure.append(f"{name}: {judged} matches could be compared, {matches} wanted")
    if any(s.doors for s in host) and not door_uses:
        unsure.append("no door was used")
    if not hits:
        unsure.append("no player lost health")
    return problems, unsure


def play(exe: Path, logs: Path, map_name: str, timeout: int) -> None:
    """Host and players until both players have followed a restart and played on. Raises RuntimeError."""
    procs: list[subprocess.Popen] = []

    def launch(name: str, target: str, cmds: str, *extra: str) -> subprocess.Popen:
        user = logs / f"user_{name}"
        user.mkdir()
        procs.append(subprocess.Popen([str(exe), "fps", target, "-nullrhi", CAP_FPS, "-nosound", "-unattended", "-nosteam",
                                       f"-ExecCmds=rixe.test.where, {cmds}", f"-abslog={logs / name}.log", f"-UserDir={user}", *extra]))
        return procs[-1]

    def step(label: str, cond) -> None:
        if not wait_for(cond, timeout, *procs):
            raise RuntimeError(f"not reached: {label}")
        print("ok: " + label, flush=True)

    try:
        launch("host", f"{MAPS[map_name]}?listen", "rixe.test.report 2", f"-port={PORT}", SHORT_MATCH)
        step("host listening", lambda: f"listening on port {PORT}" in text(logs / "host.log"))
        for name, profile in PLAYERS.items():
            launch(name, f"127.0.0.1:{PORT}",
                   f"p.NetShowCorrections 1, rixe.net.LogStats 2, rixe.test.rename 1 {name}, rixe.test.aim, rixe.test.after 2 Input.+key W 1",
                   *filter(None, [PROFILES[profile]]))
        step("both players in the match", lambda: {f"{n}1" for n in PLAYERS} <= last_names(logs / "host.log"))
        before = {n: count(logs / f"{n}.log", "----SeamlessTravel finished") for n in PLAYERS}
        time.sleep(20)
        step("both players followed a restart",
             lambda: all(count(logs / f"{n}.log", "----SeamlessTravel finished") > before[n] for n in PLAYERS))
        time.sleep(35)
        if any(p.poll() is not None for p in procs):
            raise RuntimeError("a game closed before the end")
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
            play(exe, logs, args.map, args.timeout)
        except RuntimeError as e:
            problems.append(str(e))
    networks = {n: stats(logs / f"{n}.log", "client") for n in PLAYERS}
    found, unsure = judge({n: text(logs / f"{n}.log") for n in ("host", *PLAYERS)},
                          round_trips={n: s["rtt_med"] / 1000 for n, s in networks.items() if s})
    problems += found
    problems += [f"script error in {p.name}: {ln}" for p in sorted(logs.glob("*.log")) for ln in lines(p, SCRIPT_ERRORS)[:3]]
    for name, profile in PLAYERS.items():
        network = networks[name]
        corrections = len(CORRECTION.findall(text(logs / f"{name}.log")))
        print(f"{name}, network {profile}: {network}, put back at another place by the host {corrections} times")
        if profile == "bad" and (not network or network["rtt_med"] < 200):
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

"""Read-only match and career evidence primitives. Standard library only, no game runners.

Shared by local network tests and the offline Shipping J08 verifier. No game is launched here.
"""
from __future__ import annotations

import hashlib
import re
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path

from career_file import checked_career

TEAM_COUNTERS = ("matches_played", "wins", "losses", "draws", "contribution")
# The file format of RixeMatchHistory.cpp (FRixeMatchRecord::FromLine and FRixeMatchHistory::Parse).
HEADERS = ("RIXE-MATCHES 1", "RIXE-MATCHES 2")
MAX_ROWS = 500
MAX_FILE_BYTES = 64 * 1024
MAX_COUNT, MAX_CONTRIBUTION, MAX_SECONDS, MAX_PLAYERS, MAX_OBJECTIVE = 9999, 999999, 99999, 99, 86400
COLUMNS = {"t": 15, "g": 15, "d": 19}  # per mode: team deathmatch, Gun Game, Domination
COUNTER_PREFIX = {"t": "", "g": "gungame_", "d": "dom_"}
OBJECTIVES = ("captures", "defences", "control_ticks", "neutralizations")  # the order of ObjectiveStats
XP_PER_KILL, XP_PER_MATCH, XP_WIN_BONUS, XP_PER_LEVEL = 10, 100, 50, 1000
ROLES = ("host", "guest")
PROFILE_FILES = ("Matches.txt", "Career.txt")
SECONDS_SLACK = 5  # a row counts from the first pawn seen, the clock from the end of the warmup
SAME_END = 10  # seconds between the two rows: both are written by the same PC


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
    domination: bool = False
    objectives: tuple[int, ...] | None = None  # Domination only, named by OBJECTIVES

    @property
    def mode(self) -> str:
        return "d" if self.domination else "g" if self.gun_game else "t"

def number(value: str, most: int) -> int:
    if not re.fullmatch(r"[0-9]{1,6}", value) or int(value) > most:
        raise ValueError(f"not a number from 0 to {most}: {value!r}")
    return int(value)

def match(fields: list[str]) -> Match:
    """One row of Matches.txt, refused where the game refuses it: "m", the mode in the fourth field, 15 fields for
    "t" and "g", 19 for "d" (the four objective numbers come last)."""
    f = fields
    if len(f) < 15 or f[0] != "m" or len(f) != COLUMNS.get(f[3]):
        raise ValueError(f"not a match row: {f}")
    if not (re.fullmatch(r"[0-9]{14}", f[1]) and re.fullmatch(r"[A-Za-z0-9_.-]{1,16}", f[2]) and re.fullmatch(r"[A-Za-z0-9_.-]{1,40}", f[4])
            and f[5] in ("0", "1", "-") and f[6] in ("w", "l", "d") and f[14] in ("h", "j")):
        raise ValueError(f"malformed match row: {f}")
    datetime(int(f[1][:4]), *(int(f[1][i:i + 2]) for i in range(4, 14, 2)))  # ValueError: no such date
    return Match(f[1], f[2], f[3] == "g", f[4], None if f[5] == "-" else int(f[5]), f[6], *(number(v, MAX_COUNT) for v in f[7:10]),
                 None if f[10] == "-" else number(f[10], MAX_CONTRIBUTION), number(f[11], MAX_SECONDS), number(f[12], MAX_PLAYERS),
                 number(f[13], MAX_PLAYERS), f[14] == "h", f[3] == "d",
                 tuple(number(v, MAX_OBJECTIVE) for v in f[15:]) if f[3] == "d" else None)

def stored(user: Path) -> list[Match]:
    """The rows of the single Matches.txt, with the exact serialized body checksum verified."""
    files = sorted(user.rglob("Matches.txt"))
    if len(files) != 1:
        print(f"{user.name}: Matches.txt files found: {len(files)}")
        return []
    if files[0].stat().st_size > MAX_FILE_BYTES:
        raise ValueError(f"{user.name}: history exceeds the game file size limit")
    raw = files[0].read_bytes().decode("utf-8-sig", errors="strict")
    body, separator, digest = raw.rpartition("\nSHA256 ")
    body += "\n"
    digest = digest.strip()
    if not separator or not re.fullmatch(r"[0-9A-Fa-f]{64}", digest) or hashlib.sha256(body.encode("utf-8")).hexdigest() != digest.lower():
        raise ValueError(f"{user.name}: match history checksum mismatch")
    lines = [line for line in body.split("\n") if line]
    if not 2 <= len(lines) <= MAX_ROWS + 2 or lines[0] not in HEADERS or lines[1] not in ("on\t1", "on\t0"):
        raise ValueError(f"{user.name}: not a match history of version 1 or 2")
    return [match(line.split("\t")) for line in lines[2:]]

def sums(rows: list[Match]) -> dict[str, int]:
    return {"matches_played": len(rows), "wins": sum(r.result == "w" for r in rows), "losses": sum(r.result == "l" for r in rows),
            "draws": sum(r.result == "d" for r in rows), "contribution": sum(r.contribution or 0 for r in rows)}

def domination_delta_checks(before: dict[str, int], after: dict[str, int], rows_before: list[Match], rows_after: list[Match]) -> dict[str, bool]:
    """Career counters and history of one player just before and just after one whole Domination match, nothing else
    being played in between. Only what the match added is compared: Domination matches older than its XP never earned
    any, so the XP of a career cannot be recomputed from its counters."""
    row = rows_after[-1] if rows_after else None
    if row is None or not row.domination or (rows_before + [row])[-MAX_ROWS:] != rows_after:
        print("Domination: the history did not grow by exactly one Domination row")
        return {"domination_one_new_row": False}
    if row.objectives is None or len(row.objectives) != len(OBJECTIVES) or row.gun_game:
        return {"domination_row_complete": False}
    grown = {k: d for k in before.keys() | after.keys() if (d := after.get(k, 0) - before.get(k, 0))}
    wanted = {"matches_played": 1, {"w": "wins", "l": "losses", "d": "draws"}[row.result]: 1, "kills": row.kills, "deaths": row.deaths,
              "assists": row.assists, "contribution": row.contribution or 0, **dict(zip(OBJECTIVES, row.objectives))}
    captures, defences, control_ticks, neutralizations = row.objectives
    # FRixeContribution::ObjectivePoints, RixeScoreboard.h, with Match.Sanitize cap.
    objective_points = min(MAX_CONTRIBUTION, 100 * captures + 50 * defences + 50 * neutralizations + min(control_ticks // 4, 60))
    print(f"Domination: row={row}\n    career grew by {grown}")
    return {
        "domination_one_new_row": True,
        # The game always writes a contribution, and a win or a loss needs a side.
        "domination_row_complete": row.contribution is not None and row.humans >= 1 and (row.side is not None or row.result == "d"),
        "domination_objective_points": row.contribution == objective_points,
        "domination_counters": {k: d for k, d in grown.items() if k.startswith("dom_")} == {f"dom_{k}": v for k, v in wanted.items() if v},
        "domination_xp": grown.get("xp", 0) == XP_PER_KILL * row.kills + XP_PER_MATCH + XP_WIN_BONUS * (row.result == "w"),
        "domination_team_counters_unchanged": not grown.keys() & {*TEAM_COUNTERS, "kills", "deaths", "assists"},
        "domination_gun_game_unchanged": not any(k.startswith("gungame_") for k in grown),
    }


def read_profile(user: Path):
    """(career, rows) of one profile; None when a file is missing, doubled or refused. stored() and career() only print
    for a missing file: here that is never taken for an empty profile."""
    try:
        if any(len(list(user.rglob(name))) != 1 for name in PROFILE_FILES):
            return None
        counters, rows = checked_career(next(user.rglob("Career.txt"))), stored(user)
    except (OSError, ValueError) as error:
        print(f"{user}: {error}")
        return None
    return (counters, rows) if counters and rows else None

def expected_result(code: int, side: int | None) -> str | None:
    """RixeMatch result code (1 red, 2 blue, 3 draw) seen from a side (0 red, 1 blue)."""
    if code == 3:
        return "d"
    return None if side not in (0, 1) or code not in (1, 2) else "w" if code == side + 1 else "l"

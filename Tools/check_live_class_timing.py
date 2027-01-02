"""Read-only observation of class-choice timing in one existing Development proof log.

This never starts Unreal, never prints player/pawn identifiers, and cannot
infer server/RPC timing, exact spawn time, or network correctness. A click
must be explicit and unique; periodic local pawn reports must bracket it.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path
import re

STAMP = r"\[(\d{4}\.\d{2}\.\d{2}-\d{2}\.\d{2}\.\d{2}:\d{3})\]\[\s*\d+\]LogRixeTest: "
HANDS = re.compile(STAMP + r"Hands: .*? pawn=(\d+) local=([01]) alive=([01]) weapon=(\S+) owned=([01]) shown=([01]) arms=([01]) body=([01])(?:\s|$)")
CLICK = re.compile(STAMP + r"rixe\.test\.ui: click (.*?) -> done\s*$")
SAME_LIFE = "OBSERVED_SAME_LIVE_PAWN_CHANGE"
DIFFERENT_LIFE = "OBSERVED_TARGET_ON_DIFFERENT_PAWN"
INCONCLUSIVE = "INCONCLUSIVE"
NATURAL_RESPAWN = "OBSERVED_NATURAL_BOT_RESPAWN_CLASS_CHANGE"
LOG_STAMP = r"\[(\d{4}\.\d{2}\.\d{2}-\d{2}\.\d{2}\.\d{2}:\d{3})\]\[\s*\d+\]"
NAMED_HANDS = re.compile(STAMP + r"Hands: (.*?) pawn=(\d+) local=([01]) alive=([01]) weapon=(\S+) owned=([01]) shown=([01]) arms=([01]) body=([01])(?:\s|$)")
WORLD = re.compile(STAMP + r"Report: world=(\d+) mode=(\S+) map=(\S+) time=\d+ pawn=\S+ team=(-?\d+)")
PLAYERS = re.compile(STAMP + r"Report: players=(\d+) ")
DEATH = re.compile(LOG_STAMP + r"LogRixeScore: Death of (.*?) \(team (\d+)\) by - \(team (\d+)\): outcome 0\.")
PICKUP = re.compile(LOG_STAMP + r"LogRixeWeapon: BP_ShooterCharacter_C_\d+ took (\S+)_\d+: ")
SPAWN = re.compile(LOG_STAMP + r"LogRixeSpawn: Spawn: player team (\d+),")
ARTIFICIAL = re.compile(r"rixe\.test\.(?:hurt|meet|aim|fetch)(?:\s|,|[\"']|$)")



def timestamp(value: str) -> datetime:
    return datetime.strptime(value, "%Y.%m.%d-%H.%M.%S:%f")


@dataclass(frozen=True)
class Sample:
    when: datetime
    pawn: str
    alive: bool
    item: str
    visible_owned: bool


def evaluate(lines, label: str, previous: str, target: str, max_gap=2.5, max_wait=60.0):
    """Return observation and seconds after click, no raw names or paths."""
    if previous == target or max_gap <= 0 or max_wait <= 0:
        return INCONCLUSIVE, None
    pointer = None
    click = None
    before = None
    after = []
    for line in lines:
        trigger = CLICK.search(line)
        if trigger and trigger.group(2) == label:
            if click is not None:
                return INCONCLUSIVE, None
            click = timestamp(trigger.group(1))
            before = pointer
        report = HANDS.search(line)
        if report:
            when, pawn, ours, alive, item, owned, shown, arms, body = report.groups()
            if ours != "1":
                continue
            seen = Sample(timestamp(when), pawn, alive == "1", item, owned == shown == arms == body == "1")
            pointer = seen
            if click is not None and (seen.when - click).total_seconds() <= max_wait:
                after.append(seen)
    if (click is None or before is None or not before.alive or not before.visible_owned
            or before.item != previous or not 0 <= (click - before.when).total_seconds() <= max_gap):
        return INCONCLUSIVE, None
    last = click
    witnessed_dead_or_other_pawn = False
    for seen in after:
        gap = (seen.when - last).total_seconds()
        if not 0 <= gap <= max_gap:
            return INCONCLUSIVE, None
        last = seen.when
        if not seen.alive or seen.pawn != before.pawn:
            witnessed_dead_or_other_pawn = True
        if not seen.alive:
            continue
        if not seen.visible_owned:
            return INCONCLUSIVE, None
        if seen.item == target:
            elapsed = (seen.when - click).total_seconds()
            if seen.pawn == before.pawn and not witnessed_dead_or_other_pawn:
                return SAME_LIFE, elapsed
            if seen.pawn != before.pawn:
                return DIFFERENT_LIFE, elapsed
            return INCONCLUSIVE, None
        if seen.item != previous:
            return INCONCLUSIVE, None
    return INCONCLUSIVE, None


def evaluate_natural(lines, label: str, previous: str, target: str, max_gap=2.5, max_wait=60.0):
    """Strict standalone Development log observation, not proof of Shipping or server authority.

    Allows an intermediate ordinary map pickup only if logged and matched to the
    observed item within the sampling interval. A local natural bot death, an
    old dead pawn sample, a player spawn and a new living target pawn are all
    required. Never emit player names, pawn IDs or source paths.
    """
    if previous == target or max_gap <= 0 or max_wait <= 0:
        return INCONCLUSIVE, None
    prior = click = before = world = roster = click_world = None
    after = []
    deaths = []
    pickups = []
    spawns = []
    for line in lines:
        if ARTIFICIAL.search(line):
            return INCONCLUSIVE, None
        trigger = CLICK.search(line)
        if trigger and trigger.group(2) == label:
            if click is not None:
                return INCONCLUSIVE, None
            click, before = timestamp(trigger.group(1)), prior
            if world is None or roster is None:
                return INCONCLUSIVE, None
            if world[2] != "alone" or roster[1] != 1 or world[4] not in (0, 1):
                return INCONCLUSIVE, None
            if not (0 <= (click - world[0]).total_seconds() <= max_gap and
                    0 <= (click - roster[0]).total_seconds() <= max_gap):
                return INCONCLUSIVE, None
            click_world = world[1:]
        if report := WORLD.search(line):
            when, wid, mode, map_name, team = report.groups()
            world = (timestamp(when), wid, mode, map_name, int(team))
            if click is not None and (world[0] - click).total_seconds() <= max_wait and world[1:] != click_world:
                return INCONCLUSIVE, None
        if report := PLAYERS.search(line):
            roster = (timestamp(report[1]), int(report[2]))
            if click is not None and (roster[0] - click).total_seconds() <= max_wait and roster[1] != 1:
                return INCONCLUSIVE, None
        if click is not None and ("LogRixeMatch: Match restart:" in line or "LogRixeMatch: Warmup start" in line):
            return INCONCLUSIVE, None
        if report := NAMED_HANDS.search(line):
            when, name, pawn, ours, alive, item, owned, shown, arms, body = report.groups()
            if ours == "1":
                seen = Sample(timestamp(when), pawn, alive == "1", item, owned == shown == arms == body == "1")
                prior = (name, seen)
                if click is not None and (seen.when - click).total_seconds() <= max_wait:
                    after.append(prior)
        if click is not None:
            for pattern, out in ((DEATH, deaths), (PICKUP, pickups), (SPAWN, spawns)):
                if event := pattern.search(line):
                    when = timestamp(event[1])
                    if 0 <= (when - click).total_seconds() <= max_wait:
                        out.append((when, *event.groups()[1:]))
    if click is None or before is None or click_world is None:
        return INCONCLUSIVE, None
    owner, previous_pawn = before
    if not previous_pawn.alive or not previous_pawn.visible_owned or previous_pawn.item != previous:
        return INCONCLUSIVE, None
    if not 0 <= (click - previous_pawn.when).total_seconds() <= max_gap:
        return INCONCLUSIVE, None
    team = str(click_world[3])
    matching_deaths = [d[0] for d in deaths if d[1] == owner and d[2] == team and d[3] == str(1 - int(team))]
    if not matching_deaths:
        return INCONCLUSIVE, None
    death = matching_deaths[0]
    last, seen_old, dead_sample = click, False, False
    last_item = previous
    for name, seen in after:
        if name != owner or not 0 <= (seen.when - last).total_seconds() <= max_gap:
            return INCONCLUSIVE, None
        if seen.pawn == previous_pawn.pawn:
            if seen.alive:
                if dead_sample or seen.when >= death or not seen.visible_owned or seen.item == target:
                    return INCONCLUSIVE, None
                if seen.item != last_item and not any(last <= when <= seen.when and item == seen.item for when, item in pickups):
                    return INCONCLUSIVE, None
                seen_old |= seen.item == previous
                last_item = seen.item
            elif seen.when >= death:
                dead_sample = True
            else:
                return INCONCLUSIVE, None
        else:
            if (not seen_old or not dead_sample or not seen.alive or not seen.visible_owned
                    or seen.item != target or seen.when <= death
                    or not any(death < when <= seen.when and side == team for when, side in spawns)):
                return INCONCLUSIVE, None
            return NATURAL_RESPAWN, (seen.when - click).total_seconds()
        last = seen.when
    return INCONCLUSIVE, None


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log", type=Path, required=True)
    parser.add_argument("--click", required=True, help="exact click label from the test script")
    parser.add_argument("--before", required=True, help="expected fictional item class in prior report")
    parser.add_argument("--after", required=True, help="expected reported fictional item class after choice")
    parser.add_argument("--natural-bot-respawn", action="store_true", help="require natural standalone bot death and actual respawn, allowing a logged pickup")
    args = parser.parse_args(argv)
    try:
        with args.log.open(encoding="utf-8-sig", errors="strict") as source:
            evaluator = evaluate_natural if args.natural_bot_respawn else evaluate
            verdict, elapsed = evaluator(source, args.click, args.before, args.after)
    except (OSError, ValueError):
        print(INCONCLUSIVE)
        return 2
    print(verdict if elapsed is None else f"{verdict}; elapsed_after_click={elapsed:.3f}s")
    return 0 if elapsed is not None else 2


if __name__ == "__main__":
    raise SystemExit(main())

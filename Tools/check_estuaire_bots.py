"""Read sampled bot positions in Estuaire -game logs. Never infer a route from kills or tick counts."""
import argparse
from collections import defaultdict
from pathlib import Path
import re

POSITION = re.compile(
    r"Lvl_RixeEstuaire:PersistentLevel\.(BP_ShooterNPC_C_\d+)\.CollisionCylinder\.RelativeLocation"
    r" = \(X=([-\d.]+),Y=([-\d.]+),Z=([-\d.]+)\)")


def observations(text):
    starts = {}
    exits = set()
    lanes = defaultdict(set)
    for name, x, y, z in POSITION.findall(text):
        x, y, z = float(x), float(y), float(z)
        if abs(x) > 2450 and abs(y) < 1320:
            starts.setdefault(name, "RED" if x < 0 else "BLUE")
        if name not in starts:
            continue
        if abs(x) < 2200:
            exits.add(name)
        if name not in exits or abs(x) >= 450:
            continue
        if -1750 < y < -1000 and 355 < z < 440:
            lanes["gallery"].add(name)
        elif y > 940 and 50 < z < 150:
            lanes["quay"].add(name)
        elif -980 < y < 860 and 50 < z < 150:
            lanes["hall"].add(name)
    return {starts[n] for n in exits}, lanes


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    covered = set()
    for log in args.logs:
        text = log.read_text(encoding="utf-8-sig", errors="replace")
        sides, lanes = observations(text)
        print(log.parent.name, sorted(sides), {k: len(v) for k,v in lanes.items()})
        if sides != {"RED", "BLUE"}:
            raise SystemExit(f"{log}: missing observed exits from both sides")
        covered.update(lanes)
    if covered != {"gallery", "quay", "hall"}:
        raise SystemExit(f"insufficient crossing evidence: {sorted(covered)}")

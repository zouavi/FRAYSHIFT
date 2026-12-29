#!/usr/bin/env python3
"""Runs the packaged tests one after the other on one test build and prints one table with the time of each.

    python Tools/packaged_suite.py --build D:/RIXE_Builds/dev-<commit>-aim/Windows [--only sprint,rejoin] [--list]

The build comes from Tools/package_test_build.ps1 (test commands on, never publish it). One at a time: several games
together make the seamless travel wait on this kind of PC and give false failures. A test that fails is run again
twice; the table then says how many runs failed. It stays a failure for the exit code: an unstable test must be read,
not hidden. A run that could not judge (exit code 3, INCONCLUSIVE) is neither: it is run again and counted apart, and a
test that never could judge has not passed. The full output of each run is in --out, with the game logs of the runs that
failed: the next run of the same test writes over them in the build.
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
INCONCLUSIVE = 3  # exit code of a test that could not judge
NEW_FOLDER = "{new folder}"  # replaced by a folder of the run in --out, which does not exist yet
# name: script and options
SUITE = {
    "score": ["match_rules_test.py", "--case", "score", "--tag", "suite_score"],
    "slowscore": ["match_rules_test.py", "--case", "score", "--network", "bad", "--tag", "suite_slowscore"],
    "time": ["match_rules_test.py", "--case", "time", "--tag", "suite_time"],
    "gungame": ["match_rules_test.py", "--case", "gungame", "--aim", "--require-win", "--ladder", "AR,Sniper,Pistol",
                "--time-limit", "600", "--timeout", "300", "--tag", "suite_gungame"],
    "respawn": ["respawn_weapon_test.py"],
    "recap": ["death_recap_test.py"],
    "sprint": ["sprint_test.py"],
    "keys": ["keys_test.py"],
    "motion": ["motion_test.py"],
    "fov": ["fov_test.py"],
    "display": ["display_test.py"],
    "names": ["net_name_test.py"],
    "private": ["net_private_game_test.py"],
    "capacity": ["net_capacity_test.py"],
    "quit": ["net_quit_credit_test.py"],
    "rejoin": ["net_rejoin_test.py"],
    "lobby": ["net_lobby_gungame_test.py"],
    "latejoin": ["packaged_late_join_test.py"],
    "joinrestart": ["packaged_join_restart_test.py", "--logs", NEW_FOLDER],
    "conditions": ["net_conditions_test.py"],
    "moderation": ["net_moderation_test.py", "--logs", NEW_FOLDER],
    "addresses": ["net_address_privacy_test.py", "--logs", NEW_FOLDER],
    "views": ["net_convergence_test.py", "--logs", NEW_FOLDER],
    "restart": ["packaged_listen_restart_test.py"],
    "xp": ["packaged_kill_xp_test.py"],
    "history": ["packaged_match_history_test.py"],
    "colours": ["colours_test.py", "--map", "arena", "--out", NEW_FOLDER],
    "colours_depot": ["colours_test.py", "--map", "depot", "--out", NEW_FOLDER],
    "restore": ["packaged_restore_test.py"],
    "menubackup": ["packaged_menu_backup_test.py"],
    "pings": ["net_pings_test.py"],
}
RERUNS = 2


def chosen(only: str) -> list[str]:
    """The names to run, in the order of SUITE. Raises ValueError for a name that does not exist."""
    wanted = [n.strip() for n in only.split(",") if n.strip()]
    unknown = [n for n in wanted if n not in SUITE]
    if unknown:
        raise ValueError(f"unknown test: {', '.join(unknown)} (known: {', '.join(SUITE)})")
    return [n for n in SUITE if n in wanted] if wanted else list(SUITE)


def verdict(codes: list[int]) -> str:
    """codes: exit code of each run of one test, the first one first."""
    if not codes:
        return "NOT RUN"
    unjudged = codes.count(INCONCLUSIVE)
    judged = len(codes) - unjudged
    if not judged:
        return "INCONCLUSIVE"
    bad = sum(c not in (0, INCONCLUSIVE) for c in codes)
    said = "PASSED" if not bad else "FAILED" if bad == judged else f"UNSTABLE ({bad} of {judged} runs failed)"
    return said + (f" ({unjudged} inconclusive)" if unjudged else "")


def keep_logs(logs: Path, since: float, to: Path) -> int:
    """Copies the game logs written since that time (time.time()) and gives their number."""
    fresh = [log for log in logs.rglob("*.log") if log.stat().st_mtime >= since]
    for log in fresh:
        target = to / log.relative_to(logs)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(log, target)
    return len(fresh)


def filled(options: list[str], folder: Path) -> list[str]:
    """The options of one run, with its own folder where a script asks for a new one."""
    return [str(folder) if o == NEW_FOLDER else o for o in options]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", type=Path, help="Packaged Windows folder of a test build")
    ap.add_argument("--only", default="", help="Names separated by commas (default: all)")
    ap.add_argument("--out", type=Path, help="Folder for the output of each run (default: a new temporary folder)")
    ap.add_argument("--list", action="store_true", help="Print the names and stop")
    args = ap.parse_args()
    if args.list:
        print("\n".join(f"{n}: {' '.join(c)}" for n, c in SUITE.items()))
        return 0
    try:
        names = chosen(args.only)
    except ValueError as e:
        ap.error(str(e))
    if not args.build or not (args.build / "fps" / "Binaries" / "Win64" / "fps.exe").is_file():
        ap.error("--build must be a packaged Windows folder with fps.exe")
    out = args.out or Path(tempfile.mkdtemp(prefix="rixe-suite-"))
    out.mkdir(parents=True, exist_ok=True)
    rows = []
    for name in names:
        script, *options = SUITE[name]
        codes: list[int] = []
        start = time.monotonic()
        while not codes or (codes[0] != 0 and len(codes) <= RERUNS):
            run, began = f"{name}_{len(codes) + 1}", time.time()
            own = filled(options, (out / f"{run}_data_{int(began)}").resolve())
            with open(out / f"{run}.txt", "w", encoding="utf-8") as log:
                codes.append(subprocess.run([sys.executable, str(TOOLS / script), *own, "--build", str(args.build)],
                                            stdout=log, stderr=subprocess.STDOUT, cwd=TOOLS).returncode)
            if codes[-1] != 0:
                keep_logs(args.build / "fps" / "Saved" / "Logs", began, out / f"{run}_logs")
        rows.append((name, verdict(codes)))
        print(f"{name:<12}{verdict(codes):<32}{time.monotonic() - start:5.0f} s", flush=True)
    good = sum(v.startswith("PASSED") for _, v in rows)
    print(f"{good} of {len(rows)} passed (details: {out})")
    return 0 if good == len(rows) else 1


if __name__ == "__main__":
    sys.exit(main())

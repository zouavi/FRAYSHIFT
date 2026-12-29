#!/usr/bin/env python3
"""Encrypted backup restored in another profile, in a packaged Development build (issue #254, one-PC part, Windows).

Two fresh user directories stand for two PCs. The commands are the ones a player types in the chat (`/profil ...`), but
`rixe.test.chat` gives them straight to the code that handles them; each start of the game is a new process, without
picture nor sound, ended without warning like a crash.

  1. first profile: a pseudonym, a friend, a graphics preset, team colours, a field of view and one finished match; a
     favourite server and a blocked name are written before the start, in the format of the game;
  2. it starts again: all that is still there; the player changes a key ("reload" takes the key of "interact"), chooses a
     folder and writes an encrypted backup;
  3. second profile, with its own pseudonym and friend and the shipped keys: the same file is asked three times, with a
     wrong password, then cut short, then whole with the right password. The first two change no file at all; the third
     gives the pseudonym, the friend, the statistics and the keys of the first profile in the same game;
  4. the second profile starts again: it reads the same pseudonym, friend, statistics, keys, graphics and field of view as
     the first one, its files hold the same data, and its own previous files were kept aside;
  5. it erases everything (`/profil effacer confirmer`): the shipped keys are back in the same game;
  6. it starts again, as on the first day: no pseudonym, no friend, no statistics, the shipped settings, and no file of its
     user directory where a name, an identifier or a server of the two profiles can still be read, the logs included.

What it does not prove:
  - the game shows the reason of a refusal on the screen only: here a refusal is the files that did not change, and the
    same command that works a moment later;
  - the servers, the blocked name and the team colours are compared as files, not on the screen;
  - the crosshair and the sounds also travel in the backup: packaged_menu_backup_test.py looks at them, through the menus;
  - the graphics preset and the field of view are values read in the log: no picture is drawn;
  - it is not a second PC: same Windows account, same disk. Issue #254 needs a second physical PC.

Example:
  python Tools/packaged_restore_test.py --build D:/RIXE_Builds/dev-<sha>-aim/Windows
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

from keys_test import LINE as KEYS
from match_rules_test import CAP_FPS, MAP, OVERRIDE, text, wait_for

NAME, FRIEND, SERVER, BLOCKED = "ProfilUn", "AmiCommun", "203.0.113.5:7777\tServeur favori\n", "nombloque\n"
ERASE = "/profil effacer confirmer"
OTHER_NAME, OTHER_FRIEND = "ProfilDeux", "AncienAmi"
FRIEND_ID, OTHER_FRIEND_ID = "a1" * 16, "b2" * 16
# Test values: they only protect the throwaway profiles of this test, and the test log shows them.
PASSWORD, WRONG = "essai-restauration-1", "essai-restauration-2"
MATCH_SECONDS = 30
PRESET, PRESET_NAME, COLOURS, FOV = "high", "Qualité élevée", 3, 100
INCONCLUSIVE = 3  # exit code read by packaged_suite.py
KEY = "Reload E"  # E is the key of "Interact": the warning of the keys tab then names it, so what is read tells the key
SEALED = "RIXE2:"
BAD = re.compile(r"Blueprint Runtime Error|Accessed None|Fatal error|Unhandled Exception|Ensure condition failed"
                 r"|RixeLocalProfile: .*(?:damaged|could not|restored from|save state)")
NOTE = re.compile(r"rixe\.test\.chat (/profil .*?): (.*)")
GRAPHICS = re.compile(r"LogRixeGraphics: Graphics: (.+?) \((saved choice|first start, default preset)\)")
VIEW = re.compile(r"rixe\.test\.fov: value ([\d.]+)")
# What the backup holds, under <user directory>/Saved.
SAME_BYTES = ("RixeLocal/Profile.txt", "RixeLocal/Pseudonym.txt", "RixeLocal/Servers.txt", "RixeSafety/Blocked.txt",
              "SaveGames/RixeColours.sav", "SaveGames/RixeReglages.sav")
DATA = ("RixeLocal", "RixeSafety", "SaveGames")


class TooLate(Exception):
    """The PC stalled: a command ran before this script had done its part, so what follows says nothing about the game."""


def say(line: str) -> None:
    print(line.encode("ascii", "backslashreplace").decode(), flush=True)


def answers(log: str, command: str) -> list[str]:
    """What the game answered to one /profil command, in order."""
    return [m[2].strip() for m in NOTE.finditer(log) if m[1] == command]


def keys(log: str) -> list[tuple[str, str, str]]:
    """(actions that share a key, changed actions, warning) of each reading of the keys tab, in order."""
    return [(m[2], m[3], m[5]) for m in KEYS.finditer(log) if m[1] == "1"]


def career(saved: Path) -> dict[str, int]:
    rows = (line.split("\t") for line in text(saved / "RixeLocal" / "Career.txt").splitlines())
    return {r[1]: int(r[2]) for r in rows if len(r) == 3 and r[0] == "c"}


def friends(saved: Path) -> set[str]:
    return {line for line in text(saved / "RixeLocal" / "Friends.txt").splitlines() if line}


def graphics(saved: Path) -> dict:
    try:
        return json.loads(text(saved / "RixeLocal" / "graphics.json"))
    except ValueError:
        return {}


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else ""


def snapshot(saved: Path) -> dict[str, str]:
    """Every file of the player's data with a digest of its content."""
    return {p.relative_to(saved).as_posix(): digest(p) for d in DATA for p in sorted((saved / d).rglob("*")) if p.is_file()}


def kept_aside(saved: Path, before: dict[str, str]) -> bool:
    """The profile and the friends that a restore replaced are there once each, unchanged, and the pseudonym too."""
    local = saved / "RixeLocal"
    return all([digest(p) for p in local.glob(f"{name}.before-import-*.txt")] == [before.get(f"RixeLocal/{name}.txt", "-")]
               for name in ("Profile", "Friends")) and digest(local / "Pseudonym.txt.bak") == before.get("RixeLocal/Pseudonym.txt", "-")


def identifiers(saved: Path) -> set[str]:
    """The random identifiers of the profile and of the copies kept beside it."""
    return {found for p in (saved / "RixeLocal").glob("Profile*") for found in re.findall(r"\b[0-9a-f]{32}\b", text(p))}


def left_behind(user: Path, *words: str) -> list[str]:
    """The files of a user directory where one of the words can be read, in the name or in the content."""
    wanted = [word.encode(code) for word in words for code in ("utf-8", "utf-16-le")]
    files = [p for p in user.rglob("*") if p.is_file()]
    return sorted(p.relative_to(user).as_posix() for p in files
                  if any(w in data for w in wanted for data in (p.name.encode(), p.read_bytes())))


def cut_short(whole: str) -> str:
    """About 60 % of a backup, cut on a whole base64 group: the text stays well formed, only the content is incomplete."""
    return whole[:len(SEALED) + (len(whole) * 6 // 10 - len(SEALED)) // 4 * 4]


def is_sealed(whole: str, *files: bytes) -> bool:
    """No word of the profile and no given file (raw or in base64, as in the clear text) in the backup, and no pattern."""
    if not whole.startswith(SEALED):
        return False
    try:
        raw = base64.b64decode(whole[len(SEALED):], validate=True)
    except ValueError:
        return False
    words = [w.encode() for w in ("RIXE1", NAME, FRIEND, FRIEND_ID, "203.0.113.5", BLOCKED.strip(), "matches_played", "touches")]
    return len(raw) > 200 and len(zlib.compress(raw, 9)) >= len(raw) and not any(
        word in place for word in (*words, *files, *(base64.b64encode(f) for f in files)) for place in (raw, whole.encode()))


def readings(log: str) -> dict[str, object]:
    """What one start of the game says about the profile (the last answer of each)."""
    said = {what: answers(log, f"/profil {what}") for what in ("pseudo", "liste", "stats")}
    shown, view, tab = GRAPHICS.search(log), VIEW.findall(log), keys(log)
    return {"pseudonym": said["pseudo"][-1] if said["pseudo"] else None, "friends": said["liste"][-1] if said["liste"] else None,
            "statistics": said["stats"][-1] if said["stats"] else None, "graphics": " ".join(shown.groups()) if shown else None,
            "view": view[-1] if view else None, "keys": tab[-1] if tab else None}


def chat(*steps: tuple[int, str]) -> list[str]:
    return [f"rixe.test.chat {delay} {command}" for delay, command in steps]


class Game:
    """One start of the game with a user directory, ended by force when the block is left."""

    def __init__(self, exe: Path, user: Path, log: Path, commands: list[str], *before: str, windowed: bool = False):
        self.log = log
        # Inside the user directory it is the log that the game keeps by itself: that one must go too when all is erased.
        file = "" if user in log.parents else f'-abslog="{log.as_posix()}" '
        # FSR frame interpolation requires a real viewport even when disabled in the graphics menu.
        self.proc = subprocess.Popen(f'"{exe}" fps {" ".join(before)}{"" if windowed else f" -nullrhi -DisablePlugins=FSR {CAP_FPS}"} -nosound -unattended -language=fr '
                                     f'-UserDir="{user.as_posix()}" {file}-ExecCmds="{", ".join(commands)}"')

    def __enter__(self) -> "Game":
        return self

    def __exit__(self, *_: object) -> None:
        if self.proc.poll() is None:
            subprocess.run(["taskkill", "/PID", str(self.proc.pid), "/T", "/F"], capture_output=True)
        self.proc.wait(timeout=30)

    def until(self, what: str, cond, seconds: float = 60) -> None:
        if not wait_for(cond, seconds, self.proc):
            raise RuntimeError(f"{self.log.name}: {what} never came")
        time.sleep(1)

    def answered(self, command: str, nth: int = 1, seconds: float = 120) -> str:
        what = command.replace(PASSWORD, "...").replace(WRONG, "...")
        self.until(f"answer {nth} to {what}", lambda: len(answers(text(self.log), command)) >= nth, seconds)
        return answers(text(self.log), command)[nth - 1]

    def still(self, command: str, count: int) -> None:
        """The delays of the commands are real time and do not wait for this script: call it once its own work is done."""
        time.sleep(1)  # an answer given just before may not be in the file yet
        if len(answers(text(self.log), command)) != count:
            raise TooLate(f"{self.log.name}: the next restore was asked too early")

    def tab(self, nth: int) -> tuple[str, str, str]:
        self.until(f"reading {nth} of the keys tab", lambda: len(keys(text(self.log))) >= nth, 120)
        return keys(text(self.log))[nth - 1]


READ = [*chat((5, "/profil pseudo"), (6, "/profil liste"), (7, "/profil stats")), "rixe.test.fov"]


def scenario(exe: Path, root: Path, timeout: int, checks: dict[str, bool]) -> None:
    """Fills `checks` on the way, so that what was measured is known even when a later step never comes."""
    one, two, folder = root / "one", root / "two", root / "backup"
    for new in (one / "Saved" / "RixeLocal", one / "Saved" / "RixeSafety", two, folder):
        new.mkdir(parents=True)
    a, b = one / "Saved", two / "Saved"
    (a / "RixeLocal" / "Servers.txt").write_text(SERVER, encoding="utf-8", newline="\n")
    (a / "RixeSafety" / "Blocked.txt").write_text(BLOCKED, encoding="utf-8", newline="\n")

    make = [*chat((3, f"/profil pseudo {NAME}"), (4, f"/profil ajouter {FRIEND}~{FRIEND_ID}")), f"rixe.gfx.Preset {PRESET}",
            f"rixe.test.colours {COLOURS}", f"rixe.test.fov {FOV}"]
    with Game(exe, one, root / "1_make.log", make, f"{MAP}?listen", OVERRIDE.format("TimeLimit", MATCH_SECONDS)) as game:
        game.until("a finished match", lambda: career(a).get("matches_played", 0) >= 1, timeout)
        checks["colours_saved"] = f"rixe.test.colours: {COLOURS} asked, save done" in text(game.log)

    save = f"/profil sauvegarder {PASSWORD}"
    with Game(exe, one, root / "2_backup.log", [*READ, f"rixe.test.after 4 rixe.test.keys {KEY}",
                                                f"rixe.test.after 12 rixe.test.chat 0 /profil dossier {folder.as_posix()}",
                                                f"rixe.test.after 14 rixe.test.chat 0 {save}"]) as game:
        game.answered(save)
        game.until("the backup", lambda: any(f.stat().st_size for f in folder.glob("RIXE-Backup-*.rixe")))
    first = readings(text(root / "2_backup.log"))
    whole = next(folder.glob("RIXE-Backup-*.rixe")).read_text(encoding="utf-8-sig").strip()
    say(f"first profile after a restart: {first}")
    say(f"backup: {len(whole)} characters")
    checks |= {
        "first_kept_after_restart": NAME in (first["pseudonym"] or "") and FRIEND in (first["friends"] or "")
        and "matches_played=1" in (first["statistics"] or "") and first["graphics"] == f"{PRESET_NAME} saved choice"
        and first["view"] == f"{FOV:.2f}",
        "first_changed_a_key": bool(first["keys"]) and first["keys"][1] == KEY.split()[0] and "Interact" in first["keys"][0],
        "backup_is_sealed": is_sealed(whole, *((a / f).read_bytes() if (a / f).is_file() else b"" for f in SAME_BYTES)),
    }

    # One path for the three tries: each refused try differs from the accepted one by the password or by the content only.
    given = root / "given.rixe"
    given.write_text(whole, encoding="utf-8")
    wrong, right = (f"/profil restaurer {password} {given.as_posix()}" for password in (WRONG, PASSWORD))
    steps = [*chat((3, f"/profil pseudo {OTHER_NAME}"), (4, f"/profil ajouter {OTHER_FRIEND}~{OTHER_FRIEND_ID}"), (30, "/profil dossier"),
                   (40, wrong), (60, "/profil pseudo"), (70, right), (90, "/profil liste"), (100, right),
                   (120, "/profil pseudo"), (121, "/profil liste"), (122, "/profil stats")),
             "rixe.test.fov", "rixe.test.after 5 rixe.test.keys", "rixe.test.after 125 rixe.test.keys"]
    with Game(exe, two, root / "3_restore.log", steps) as game:
        game.answered("/profil dossier")
        own_keys = game.tab(1)
        before = snapshot(b)
        game.still(wrong, 0)
        name = game.answered("/profil pseudo")
        after_wrong = snapshot(b)
        given.write_text(cut_short(whole), encoding="utf-8")
        game.still(right, 0)
        friend = game.answered("/profil liste")
        after_cut = snapshot(b)
        given.write_text(whole, encoding="utf-8")
        game.still(right, 1)
        live = {"pseudonym": game.answered("/profil pseudo", 2), "friends": game.answered("/profil liste", 2),
                "statistics": game.answered("/profil stats"), "keys": game.tab(2)}
    log = text(root / "3_restore.log")
    shipped = readings(log)
    say(f"second profile before the restore: {name} / {friend} / {own_keys} / {shipped['graphics']} / {shipped['view']}")
    say(f"second profile in the same game: {live}")
    for what, now in (("wrong password", after_wrong), ("cut file", after_cut)):
        if now != before:
            say(f"files changed by the {what}: {sorted(f for f in {*before, *now} if before.get(f) != now.get(f))}")
    checks |= {
        # Said when the background work starts. "Already running" here would mean that the previous try had not ended.
        "three_restores_accepted_to_start": [s.startswith("Chiffrement en cours") for s in answers(log, wrong) + answers(log, right)] == [True] * 3,
        "second_had_its_own": bool(before) and OTHER_NAME in name and OTHER_FRIEND in friend and own_keys == ("", "", "")
        and shipped["graphics"] not in (None, first["graphics"]) and shipped["view"] not in (None, first["view"]),
        "wrong_password_changed_nothing": bool(before) and after_wrong == before,
        "cut_file_changed_nothing": bool(before) and after_cut == before,
    }
    checks |= {f"live_{what}": bool(first[what]) and live[what] == first[what] for what in live}

    with Game(exe, two, root / "4_restored.log", [*READ, "rixe.test.after 4 rixe.test.keys"]) as game:
        game.answered("/profil stats")
        game.tab(1)
        game.until("the field of view", lambda: VIEW.search(text(game.log)))
    second = readings(text(root / "4_restored.log"))
    say(f"second profile after a restart: {second}")
    say(f"kept aside: {sorted(p.name for p in (b / 'RixeLocal').glob('*.before-import-*'))}")
    checks |= {f"same_{what}": bool(first[what]) and second[what] == first[what] for what in first}
    checks |= {f"same_file_{Path(f).stem}": bool(digest(a / f)) and digest(a / f) == digest(b / f) for f in SAME_BYTES}
    checks |= {
        "same_career": bool(career(a)) and career(a) == career(b),
        "same_friends_file": bool(friends(a)) and friends(a) == friends(b),
        "same_graphics_file": bool(graphics(a)) and graphics(a) == graphics(b),
        "previous_files_kept": kept_aside(b, before),
    }

    words = (NAME, OTHER_NAME, FRIEND, OTHER_FRIEND, FRIEND_ID, OTHER_FRIEND_ID, SERVER.split(":")[0], BLOCKED.strip(), *identifiers(b))
    own_log = b / "Logs" / "fps.log"
    checks["two_identifiers_to_erase"] = len(identifiers(b)) == 2
    with Game(exe, two, own_log, [*chat((5, "/profil pseudo"), (6, "/profil liste"), (12, ERASE)), "rixe.test.after 15 rixe.test.keys"]) as game:
        said = game.answered(ERASE)
        erased_keys = game.tab(1)
    shutil.copyfile(own_log, root / "5_erase.log")
    with_names = left_behind(two, *words)
    # The statistics are asked first: the log of the start before this one, which is there until the game replaces it, has none.
    with Game(exe, two, own_log, [*READ, "rixe.test.after 4 rixe.test.keys"]) as game:
        game.answered("/profil stats")
        game.tab(1)
    shutil.copyfile(own_log, root / "6_erased.log")
    last, left = readings(text(root / "6_erased.log")), left_behind(two, *words)
    say(f"erased: {said[:60]} / {erased_keys} / names still in {with_names}, after the next start in {left}")
    say(f"after the erasure and a restart: {last}")
    checks |= {
        "erase_said_all": said.startswith("Toutes vos données"),
        "erase_live_keys": erased_keys == ("", "", ""),
        "erase_left_the_running_log_only": with_names == ["Saved/Logs/fps.log"],
        "erased_profile": all((last[what] or "").startswith("Aucun") for what in ("pseudonym", "friends", "statistics")) and not career(b),
        # The erasure writes the shipped preset in a new file: the next start calls it a saved choice.
        "erased_settings": bool(shipped["view"]) and last["view"] == shipped["view"]
        and last["graphics"] == shipped["graphics"].replace("first start, default preset", "saved choice"),
        "erased_keys": last["keys"] == ("", "", ""),
        "erased_every_file": len(identifiers(b)) == 1 and not left,
    }


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows folder containing fps.exe")
    ap.add_argument("--timeout", type=int, default=300, help="Seconds for the match of the first profile (default 300)")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        print(f"FAILED: {exe} not found", file=sys.stderr)
        return 2
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    root = Path(tempfile.mkdtemp(prefix="frayshift_restore_")).resolve()
    print(f"Local evidence: {root}", flush=True)
    checks: dict[str, bool] = {}
    try:
        scenario(exe, root, args.timeout, checks)
        checks["all_steps_came"] = True
    except TooLate as exc:
        say(f"INCONCLUSIVE: {exc} (logs: {root})")
        if all(checks.values()):
            return INCONCLUSIVE
        checks["all_steps_came"] = False  # what was measured before the stall failed: that counts
    except (RuntimeError, OSError, ValueError) as exc:
        say(f"STEP FAILED: {exc}")
        checks["all_steps_came"] = False
    bad = [f"{log.name}: {line}" for log in sorted(root.glob("*.log")) for line in text(log).splitlines() if BAD.search(line)]
    for line in bad[:10]:
        say("  " + line[:200])
    checks["no_errors"] = not bad
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    ok = all(checks.values())
    print("PASSED" if ok else "FAILED", f"(logs: {root})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

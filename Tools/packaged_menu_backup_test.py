#!/usr/bin/env python3
"""Encrypted backup restored in another profile through the menus, in a packaged Development build (issue 254, one-PC part, Windows).

packaged_restore_test.py gives the `/profil` commands to the code. Here nothing is asked by a command: `rixe.test.ui` clicks the
buttons of the menus with the mouse and types in their text boxes, and only does what a player can do: a button that is covered or
outside the window is a failure. Two fresh user directories stand for two PCs; each start is a new process in a real window.

  1. first profile: one finished match, so that there are statistics;
  2. from the home screen: a key ("reload" takes the key of "interact"), the crosshair, a sound, the pseudonym, a friend, then
     the page "Mes donnees": folder, passphrase, encrypted backup;
  3. second profile, with its own pseudonym and friend: the page "Mes donnees" restores the last backup, first with a wrong
     passphrase (the page says so and no file changes), then with the right one: crosshair, sounds and keys change in the same game;
  4. it starts again: the same crosshair, sounds, keys, statistics, friends and pseudonym as the first profile;
  5. it erases everything with the two clicks of the page;
  6. it starts again, as on the first day, and no file of its user directory still holds a name or an identifier.

What it does not prove: the window that Windows opens to choose a folder is not used (the page takes a typed path); it is not a
second PC.

Example:
  python Tools/packaged_menu_backup_test.py --build D:/RIXE_Builds/dev-<sha>-aim/Windows
"""
from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import packaged_restore_test as restore
from match_rules_test import CAP_FPS, MAP, OVERRIDE, text
from packaged_restore_test import FRIEND, FRIEND_ID, NAME, OTHER_FRIEND, OTHER_FRIEND_ID, OTHER_NAME, PASSWORD, WRONG, say

WINDOW = f"-windowed -ResX=1280 -ResY=720 {CAP_FPS}"
STEP = re.compile(r"rixe\.test\.ui: (.+) -> (done|FAILED)")
READS = re.compile(r"rixe\.test\.ui: reads: (.*)")
PREFS = re.compile(r"rixe\.test\.ui: crosshair (.*)\n.*rixe\.test\.ui: sounds (.*)")
FILES = ("SaveGames/RixeCrosshair.sav", "SaveGames/RixeSounds.sav", "RixeLocal/Profile.txt", "RixeLocal/Pseudonym.txt")
READ_KEYS = "run rixe.test.keys"


def page(name: str, friend: str) -> list[str]:
    """From the play page: the pseudonym, one friend, then the page of the player's data."""
    return ["click #RixeBtnFriends", f"type 1 {name}", "click Enregistrer", f"type 2 {friend}", "click Ajouter", "click Mes données*"]


def ui(*steps: str) -> list[str]:
    return ["rixe.test.ui " + " ; ".join(steps)]


def failed_steps(log: str) -> list[str]:
    return [step for step, said in STEP.findall(log) if said == "FAILED"]


def prefs(log: str) -> list[tuple[str, str]]:
    """(crosshair, sounds) of each `prefs` step, in order."""
    return [(a.strip(), b.strip()) for a, b in PREFS.findall(log)]


def shown(log: str) -> list[str]:
    """The text that ended each `until` step, in order."""
    return [line.strip() for line in READS.findall(log)]


class Game(restore.Game):
    """One start in a real window: the menus need one to be clicked."""

    def done(self, step: str, nth: int = 1, seconds: float = 240) -> None:
        def came() -> bool:
            log = text(self.log)
            if failed_steps(log):
                raise RuntimeError(f"{self.log.name}: the menus refused: {failed_steps(log)[0].replace(PASSWORD, '...')}")
            return STEP.findall(log).count((step, "done")) >= nth
        self.until(f"step {step}", came, seconds)


def scenario(exe: Path, root: Path, timeout: int, checks: dict[str, bool]) -> None:
    one, two, folder = root / "one", root / "two", root / "backup"
    for new in (one, two, folder):
        new.mkdir(parents=True)
    a, b = one / "Saved", two / "Saved"

    with restore.Game(exe, one, root / "1_match.log", [], f"{MAP}?listen", OVERRIDE.format("TimeLimit", restore.MATCH_SECONDS)) as game:
        game.until("a finished match", lambda: restore.career(a).get("matches_played", 0) >= 1, timeout)

    steps = ui("menu", "prefs", "click #TabSettings", "click #TabKeys", "click @Reload", "press E", "click #TabGfx",
               "click #RixeBtnCrosshair", "click Rouge", "click Retour", "click #TabAudio", "click #RixeBtnSounds", "click Son 1",
               "click Retour", "prefs", "click #TabPlay", *page(NAME, f"{FRIEND}~{FRIEND_ID}"),
               f"type 1 {folder.as_posix()}", "click Choisir", "until Dossier de sauvegarde : ", f"type 2 {PASSWORD}",
               "click Sauvegarder", "until Sauvegarde chiffree ecrite", "click Retour", "click Fermer*", READ_KEYS)
    with Game(exe, one, root / "2_backup.log", steps, WINDOW, windowed=True) as game:
        game.done(READ_KEYS)
        first_keys = game.tab(1)
    seen = prefs(text(root / "2_backup.log"))
    shipped, first = seen[0], seen[1]
    whole = next(folder.glob("RIXE-Backup-*.rixe")).read_text(encoding="utf-8-sig").strip()
    say(f"first profile: keys {first_keys}; crosshair {first[0]}; sounds {first[1][:120]}; backup {len(whole)} characters")
    checks |= {
        "crosshair_changed": shipped[0] != "" and first[0] != shipped[0],
        "sounds_changed": shipped[1] != "" and first[1] != shipped[1],
        "key_changed": first_keys[1] == "Reload" and "Interact" in first_keys[0],
        "first_files_there": all(restore.digest(a / f) for f in FILES) and FRIEND in " ".join(restore.friends(a)),
        "backup_is_sealed": restore.is_sealed(whole, *((a / f).read_bytes() for f in FILES if (a / f).is_file())),
    }

    go, again = root / "go", root / "again"
    last = "click Restaurer la dernière"
    steps = ui("menu", *page(OTHER_NAME, f"{OTHER_FRIEND}~{OTHER_FRIEND_ID}"), f"type 1 {folder.as_posix()}", "click Choisir",
               "until Dossier de sauvegarde : ", "prefs", f"file {go.as_posix()}", f"type 2 {WRONG}", last,
               "until Mot de passe incorrect", f"file {again.as_posix()}", f"type 2 {PASSWORD}", last, "until Restaure depuis",
               "prefs", "click Retour", "click Fermer*", READ_KEYS)
    with Game(exe, two, root / "3_restore.log", steps, WINDOW, windowed=True) as game:
        game.done("prefs")
        before = restore.snapshot(b)
        own = restore.friends(b)
        go.touch()
        game.done("until Mot de passe incorrect")
        after_wrong = restore.snapshot(b)
        again.touch()
        game.done(READ_KEYS)
        live_keys = game.tab(1)
    log = text(root / "3_restore.log")
    changed = sorted(f for f in {*before, *after_wrong} if before.get(f) != after_wrong.get(f))
    live = prefs(log)
    say(f"second profile: page said {shown(log)}; files changed by the wrong passphrase: {changed}")
    checks |= {
        "second_had_its_own": OTHER_FRIEND in " ".join(own) and live[0] == shipped,
        "wrong_password_changed_nothing": bool(before) and not changed,
        "live_crosshair_and_sounds": live[1] == first,
        "live_keys": live_keys == first_keys,
        "previous_files_kept": restore.kept_aside(b, before),
    }

    with Game(exe, two, root / "4_restored.log", ui("menu", "prefs", READ_KEYS), WINDOW, windowed=True) as game:
        game.done(READ_KEYS)
        same_keys = game.tab(1)
    checks |= {f"same_file_{Path(f).stem}": bool(restore.digest(a / f)) and restore.digest(a / f) == restore.digest(b / f) for f in FILES}
    checks |= {
        "same_crosshair_and_sounds": prefs(text(root / "4_restored.log")) == [first],
        "same_keys": same_keys == first_keys,
        "same_career": restore.career(a).get("matches_played", 0) >= 1 and restore.career(a) == restore.career(b),
        "same_friends": bool(restore.friends(a)) and restore.friends(a) == restore.friends(b),
    }

    words = (NAME, OTHER_NAME, FRIEND, OTHER_FRIEND, FRIEND_ID, OTHER_FRIEND_ID, *restore.identifiers(b))
    checks["two_identifiers_to_erase"] = len(restore.identifiers(b)) == 2
    # The log that the game keeps by itself, in the user directory: it must go too.
    own_log = b / "Logs" / "fps.log"
    steps = ui("menu", "click #RixeBtnFriends", "click Mes données*", "click Effacer toutes mes données", "until Cliquez une deuxième fois",
               "click Confirmer : effacer définitivement", "until Toutes vos donnees", "prefs", "click Retour", "click Fermer*", READ_KEYS)
    with Game(exe, two, own_log, steps, WINDOW, windowed=True) as game:
        game.done(READ_KEYS)
        erased_keys = game.tab(1)
    shutil.copyfile(own_log, root / "5_erase.log")
    erased = prefs(text(root / "5_erase.log"))
    with Game(exe, two, own_log, ui("menu", "prefs", READ_KEYS), WINDOW, windowed=True) as game:
        game.done(READ_KEYS)
        last_keys = game.tab(1)
    shutil.copyfile(own_log, root / "6_erased.log")
    left = restore.left_behind(two, *words)
    say(f"erased: keys {erased_keys}, then {last_keys}; names left in {left}")
    checks |= {
        "erase_live_settings": erased == [shipped] and erased_keys == ("", "", ""),
        "erased_settings": prefs(text(root / "6_erased.log")) == [shipped] and last_keys == ("", "", ""),
        "erased_profile": not restore.career(b) and not restore.friends(b),
        "erased_every_file": not left,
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
    root = Path(tempfile.mkdtemp(prefix="frayshift_menu_backup_")).resolve()
    print(f"Local evidence: {root}", flush=True)
    checks: dict[str, bool] = {}
    try:
        scenario(exe, root, args.timeout, checks)
        checks["all_steps_came"] = True
    except (RuntimeError, OSError, ValueError, IndexError, StopIteration) as exc:
        say(f"STEP FAILED: {type(exc).__name__} {exc}")
        checks["all_steps_came"] = False
    bad = [f"{log.name}: {line}" for log in sorted(root.glob("*.log")) for line in text(log).splitlines() if restore.BAD.search(line)]
    for line in bad[:10]:
        say("  " + line[:200])
    checks["no_errors"] = not bad
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    ok = all(checks.values())
    print("PASSED" if ok else "FAILED", f"(logs: {root})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

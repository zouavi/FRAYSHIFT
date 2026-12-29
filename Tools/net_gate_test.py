#!/usr/bin/env python3
"""Private-game seat test: a guest kicked by the host cannot come back with the same code and seat. Windows, one PC,
editor binary (compiled editor module).

A listen host creates a connection code for 127.0.0.1 (rixe.test.connecthost). One loopback client joins with it
and is renamed Alice1; the host kicks Alice1 (rixe.test.whenplayer). The client, back on the offline map, joins again
with the same code, hence the same seat: the host must refuse it with RIXE_CODE_KICKED and report one player.
(Same seat while its player is still connected, and every other admission rule: RIXE.ConnectCode.HostAdmission.)

Example:
  python Tools/net_gate_test.py --editor D:/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe
"""
from __future__ import annotations

import argparse
import subprocess
import sys
import time
from pathlib import Path

from match_rules_test import CAP_FPS
from net_moderation_test import BAD, MAPS, PORT, ROOT, REPORT, text, wait_for

KICKED = "Connection code refused: RIXE_CODE_KICKED"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--editor", required=True, type=Path, help="Path of UnrealEditor.exe")
    ap.add_argument("--timeout", type=int, default=300, help="Seconds allowed for each step")
    ap.add_argument("--logs", type=Path, default=ROOT / "Saved" / "Logs", help="Folder for the log files")
    args = ap.parse_args()
    if not args.editor.is_file():
        print(f"FAILED: {args.editor} not found", file=sys.stderr)
        return 2
    logs = args.logs.resolve()
    logs.mkdir(parents=True, exist_ok=True)
    host_log, client_log = logs / "gate_host.log", logs / "gate_client.log"
    for old in (host_log, client_log, logs / "rixe_code.txt"):
        old.unlink(missing_ok=True)
    admin = logs / "gate_admin"
    procs: list[subprocess.Popen] = []
    steps: list[str] = []

    def launch(target: str, cmds: str, log: Path) -> subprocess.Popen:
        line = (f'"{args.editor}" "{ROOT / "fps.uproject"}" {target} -game -nullrhi {CAP_FPS} -nosound '
                f'-unattended -nosteam -port={PORT} -ExecCmds="{cmds}" -abslog="{log}" -RixeAdminDir="{admin}"')
        procs.append(subprocess.Popen(line))
        return procs[-1]

    def players() -> int:
        return max((int(m.group(1)) for m in REPORT.finditer(text(host_log))), default=0)

    try:
        host = launch(MAPS["arena"], "rixe.test.connecthost, rixe.test.report 2, rixe.test.whenplayer Alice1 /kick Alice1", host_log)
        if not wait_for(lambda: "Connection code created" in text(host_log), args.timeout, host):
            raise RuntimeError("the host never created its code")
        launch(MAPS["arena"], "rixe.test.connectjoin 2, rixe.test.rename 1 Alice, rixe.test.connectjoin 90", client_log)
        if not wait_for(lambda: "Removed Alice1." in text(host_log), args.timeout, host):
            raise RuntimeError("Alice was never kicked")
        print("ok: Alice joined with the code and was kicked", flush=True)
        if not wait_for(lambda: KICKED in text(host_log), args.timeout, host):
            raise RuntimeError("the kicked seat was not refused")
        print("ok: the same seat was refused", flush=True)
        time.sleep(10)
    except RuntimeError as exc:
        steps.append(str(exc))
    finally:
        for proc in reversed(procs):
            if proc.poll() is None:
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
        time.sleep(2)
        (logs / "rixe_code.txt").unlink(missing_ok=True)

    h = text(host_log)
    last = REPORT.findall(h)
    checks = {
        "kicked_once": h.count("Removed Alice1.") == 1,
        "same_seat_refused": KICKED in h,
        "alone_again": bool(last) and last[-1][0] == "1",
        "no_errors": not any(BAD.search(t) for t in (h, text(client_log))),
    }
    print(" ".join(f"{k}={v}" for k, v in checks.items()))
    for s in steps:
        print("STEP FAILED: " + s)
    ok = all(checks.values()) and not steps
    print("PASSED" if ok else "FAILED", f"(logs: {host_log}, {client_log})")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

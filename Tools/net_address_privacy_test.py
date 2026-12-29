#!/usr/bin/env python3
"""No player receives the network address of another player. Windows, one PC, packaged Development build.

Players only talk to the host (spec/004): the host sees their addresses, the other players must not. This test does not
trust the code or the logs for that, it reads the traffic. Each client plays through a small UDP relay that has its
own loopback address towards the host, so the host sees two players at two addresses, and the relay keeps every
datagram. The traffic is not encrypted or compressed, so whatever is sent can be found in it:
  * the host accepts Axolotl from 127.91.37.158 and Quetzal from 127.83.142.201;
  * both play and follow a match restart;
  * Quetzal leaves, Ocelot comes from the same address and the host bans her: the address is used by the game here;
  * the address is refused at the next login, and Axolotl, who has another address, stays.
Then the datagrams of each player are searched, at each of the 8 bit positions, for the address of the other one (as
text and as 4 bytes) and for the name of this PC and of its Windows user. The name of the other player must be found
the same way: without it the search proves nothing and the test says so (exit code 3). What the banned and the refused
players received is searched too, for the address of Axolotl.

Not covered: a text cut in two by the end of a datagram, and what a modified host would send.

Example:
  python Tools/net_address_privacy_test.py --build D:/RIXE_Builds/dev-<sha>/Windows
"""
from __future__ import annotations

import argparse
import getpass
import ipaddress
import math
import select
import socket
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

from net_conditions_test import SCRIPT_ERRORS, SHORT_MATCH, count, kill, lines, text
from net_moderation_test import MAPS, all_names, last_names, wait_for
from match_rules_test import CAP_FPS, NULL_RHI_ARGS

ROOT = Path(__file__).resolve().parents[1]
PORT = 7793
INCONCLUSIVE = 3
ADDRESS_A, ADDRESS_B = "127.91.37.158", "127.83.142.201"
NAME_A, NAME_B, NAME_BANNED, NAME_REFUSED = "Axolotl", "Quetzal", "Ocelot", "Pangolin"
REFUSED = "Removed a player from a banned address"


class Relay(threading.Thread):
    """Passes datagrams between one client and the host, and keeps them. The host sees `address`."""

    def __init__(self, address: str, host: tuple[str, int]):
        super().__init__(daemon=True)
        self.host = host
        self.to_client: list[bytes] = []
        self.to_host: list[bytes] = []
        self.front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.front.bind(("127.0.0.1", 0))
        self.back = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.back.bind((address, 0))
        self.port = self.front.getsockname()[1]
        self.stopping = threading.Event()

    def run(self) -> None:
        client = None
        while not self.stopping.is_set():
            for sock in select.select([self.front, self.back], [], [], 0.2)[0]:
                try:
                    data, sender = sock.recvfrom(65535)
                    if sock is self.front:
                        client = sender
                        self.to_host.append(data)
                        self.back.sendto(data, self.host)
                    elif client and sender == self.host:
                        self.to_client.append(data)
                        self.front.sendto(data, client)
                except ConnectionResetError:
                    pass    # Windows: the other side is not there (yet, or any more)
        self.front.close()
        self.back.close()

    def stop(self) -> None:
        self.stopping.set()
        self.join(5)


def occurrences(datagrams: list[bytes], patterns: dict[str, bytes]) -> dict[str, int]:
    """How often each pattern is in the datagrams, at any bit position (Unreal packs bits, the lowest first)."""
    found = dict.fromkeys(patterns, 0)
    for data in datagrams:
        whole = int.from_bytes(data, "little")
        for shift in range(8):
            view = (whole >> shift).to_bytes(len(data), "little")
            for label, pattern in patterns.items():
                found[label] += view.count(pattern)
    return found


def as_text(label: str, value: str) -> dict[str, bytes]:
    return {f"{label} (text)": value.encode("latin-1", "replace"), f"{label} (wide text)": value.encode("utf-16-le")}


def as_address(value: str) -> dict[str, bytes]:
    packed = ipaddress.IPv4Address(value).packed
    return {**as_text(value, value), f"{value} (4 bytes)": packed, f"{value} (4 bytes, reversed)": packed[::-1]}


def this_pc() -> dict[str, bytes]:
    pc, user = socket.gethostname(), getpass.getuser()
    names = {"PC name": pc, "PC name in capitals": pc.upper(), "Windows user": user, "Windows user in capitals": user.upper()}
    return {k: v for label, value in names.items() for k, v in as_text(label, value).items()}


def leaks(datagrams: list[bytes], patterns: dict[str, bytes]) -> tuple[list[str], list[str]]:
    """(certain, doubtful). A short pattern can be in the traffic by chance: a number of matches that chance explains
    proves nothing."""
    positions = 8 * sum(map(len, datagrams))
    certain, doubtful = [], []
    for label, n in occurrences(datagrams, patterns).items():
        if n:
            by_chance = positions / 256 ** len(patterns[label])
            k = min(n, 20)
            chance = by_chance > 1e-6 if n == 1 else by_chance ** k / math.factorial(k) > 1e-4     # that many or more
            (doubtful if chance else certain).append(f"{label}: {n} times ({by_chance:.1g} expected by chance)")
    return certain, doubtful


def judge(player: str, relay: Relay, other_address: str, other_name: str = "") -> tuple[list[str], list[str]]:
    """(problems, reasons to say nothing) for the traffic of one player. "other_name" must be in it, when given."""
    print(f"{player} received {len(relay.to_client)} datagrams, {sum(map(len, relay.to_client)) / 1e6:.1f} MB", flush=True)
    certain, doubtful = leaks(relay.to_client, {**as_address(other_address), **this_pc()})
    sent, sent_doubtful = leaks(relay.to_host, this_pc())
    problems = [f"{player} received {x}" for x in certain] + [f"{player} sent {x}" for x in sent]
    unsure = [f"{player} received {x}" for x in doubtful] + [f"{player} sent {x}" for x in sent_doubtful]
    if other_name:
        control = sum(occurrences(relay.to_client, as_text(other_name, other_name)).values())
        print(f"  the name {other_name} is in them {control} times", flush=True)
        if not control:
            unsure.append(f"the name {other_name} was not found in what {player} received: the search proves nothing")
    return problems, unsure


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", required=True, type=Path, help="Packaged Windows Development folder")
    ap.add_argument("--map", choices=MAPS, default="arena")
    ap.add_argument("--timeout", type=int, default=240, help="Seconds allowed for each step")
    ap.add_argument("--logs", type=Path, default=ROOT / "Saved" / "Logs", help="Parent of the new evidence directory")
    args = ap.parse_args()
    exe = args.build / "fps" / "Binaries" / "Win64" / "fps.exe"
    if not exe.is_file():
        ap.error(f"{exe} not found")
    if b"fps.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq fps.exe"], capture_output=True).stdout:
        print("FAILED: another fps.exe is already running; close it first", file=sys.stderr)
        return 2
    args.logs.mkdir(parents=True, exist_ok=True)
    logs = Path(tempfile.mkdtemp(prefix="addresses_", dir=args.logs.resolve()))
    print(f"Local evidence: {logs}", flush=True)
    procs: list[subprocess.Popen] = []
    relays: list[Relay] = []

    def launch(name: str, target: str, cmds: str, *extra: str) -> subprocess.Popen:
        user = logs / name
        user.mkdir()
        procs.append(subprocess.Popen([str(exe), "fps", target, *NULL_RHI_ARGS, CAP_FPS, "-nosound", "-unattended", "-nosteam",
                                       f"-ExecCmds={cmds}", f"-abslog={log(name)}", f"-UserDir={user}", *extra]))
        return procs[-1]

    def log(name: str) -> Path:
        return logs / f"{name}.log"

    def client(name: str, address: str) -> tuple[subprocess.Popen, Relay]:
        relay = Relay(address, ("127.0.0.1", PORT))
        relay.start()
        relays.append(relay)
        return launch(name, f"127.0.0.1:{relay.port}", f"rixe.test.rename 1 {name}"), relay

    def step(label: str, cond, *alive: subprocess.Popen) -> None:
        if not wait_for(cond, args.timeout, *alive):
            raise RuntimeError(f"not reached: {label}")
        print("ok: " + label, flush=True)

    problems: list[str] = []
    unsure: list[str] = []
    try:
        admin = logs / "admin"
        admin.mkdir()
        host = launch("host", f"{MAPS[args.map]}?listen", f"rixe.test.report 2, rixe.test.whenplayer {NAME_BANNED}1 /ban {NAME_BANNED}1 7j",
                      f"-port={PORT}", SHORT_MATCH, f"-RixeAdminDir={admin}")
        step("host listening", lambda: f"listening on port {PORT}" in text(log("host")), host)
        a, relay_a = client(NAME_A, ADDRESS_A)
        b, relay_b = client(NAME_B, ADDRESS_B)
        step("both players in the match",
             lambda: {f"{NAME_A}1", f"{NAME_B}1"} <= all_names(log("host")) and len(last_names(log("host"))) == 3, host, a, b)
        for address in (ADDRESS_A, ADDRESS_B):
            if address not in text(log("host")):
                raise RuntimeError(f"the host never saw the address {address}")
        travels = {n: count(log(n), "----SeamlessTravel finished") for n in (NAME_A, NAME_B)}
        step("both players followed a match restart",
             lambda: all(count(log(n), "----SeamlessTravel finished") > before for n, before in travels.items()), host, a, b)
        time.sleep(10)
        kill(b)
        relay_b.stop()
        # The game gives back the nickname of the session after a restart (UNREAL.md, "Nicknames"): the name asked by this
        # test is gone, so the two who stay (the host and the other address) are known by the names they have now.
        step("one player left", lambda: len(last_names(log("host"))) == 2, host, a)
        stayed = last_names(log("host"))
        banned, relay_banned = client(NAME_BANNED, ADDRESS_B)
        step("player banned by the host", lambda: f"whenplayer {NAME_BANNED}1: pawn " in text(log("host")), host, a)
        kill(banned)
        relay_banned.stop()
        _, relay_refused = client(NAME_REFUSED, ADDRESS_B)
        step("banned address refused at login", lambda: REFUSED in text(log("host")), host, a)
        step("the player at the other address is still there", lambda: stayed <= last_names(log("host"), after=REFUSED), host, a)
    except RuntimeError as e:
        problems.append(str(e))
    finally:
        for proc in reversed(procs):
            kill(proc)
        for relay in relays:
            relay.stop()

    if not problems:
        for player, relay, other_address, other_name in ((NAME_A, relay_a, ADDRESS_B, NAME_B), (NAME_B, relay_b, ADDRESS_A, NAME_A),
                                                         (NAME_BANNED, relay_banned, ADDRESS_A, ""),
                                                         (NAME_REFUSED, relay_refused, ADDRESS_A, "")):
            bad, doubt = judge(player, relay, other_address, other_name)
            problems += bad
            unsure += doubt
            if other_address in text(log(player)):
                problems.append(f"the log of {player} holds the address {other_address}")
    problems += [f"script error in {p.name}: {ln}" for p in sorted(logs.glob("*.log")) for ln in lines(p, SCRIPT_ERRORS)[:3]]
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
    print("PASSED: no player received the address of the other one, and the name of this PC was not sent")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

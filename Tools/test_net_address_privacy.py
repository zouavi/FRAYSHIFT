"""Regression tests for the search of addresses in the recorded traffic (no game needed)."""
import io
import socket
import unittest
from contextlib import redirect_stdout
from types import SimpleNamespace
from unittest.mock import patch

import net_address_privacy_test as privacy

OTHER = privacy.ADDRESS_B
PATTERNS = privacy.as_address(OTHER)


def packed(content: bytes, shift: int) -> bytes:
    """The content as Unreal writes it after `shift` other bits."""
    return ((int.from_bytes(content, "little") << shift) | (1 << shift) - 1).to_bytes(len(content) + 1, "little")


def traffic(*received: bytes, sent=()) -> SimpleNamespace:
    return SimpleNamespace(to_client=list(received), to_host=list(sent))


class SearchTest(unittest.TestCase):
    def test_finds_every_form_at_every_bit_position(self):
        for label, pattern in PATTERNS.items():
            for shift in range(8):
                found = privacy.occurrences([b"\x00\xff" * 9, packed(b"\x81ab" + pattern + b"\x81", shift)], PATTERNS)
                self.assertEqual(found[label], 1, (label, shift))

    def test_another_address_is_not_a_match(self):
        other = privacy.as_address(privacy.ADDRESS_A)
        self.assertEqual(sum(privacy.occurrences([packed(p, 3) for p in other.values()], PATTERNS).values()), 0)

    def test_one_short_match_in_a_lot_of_traffic_is_doubtful_and_two_are_not(self):
        address = PATTERNS[f"{OTHER} (4 bytes)"]
        noise = [b"\x00" * 1000] * 3000
        certain, doubtful = privacy.leaks([*noise, address], PATTERNS)
        self.assertEqual((len(certain), len(doubtful)), (0, 1))
        certain, doubtful = privacy.leaks([*noise, address, address], PATTERNS)
        self.assertEqual((len(certain), len(doubtful)), (1, 0))

    def test_several_matches_that_chance_explains_are_doubtful(self):
        noise, short = [b"\x00" * 1000] * 1000, {"short": b"\x81\x42\x99"}     # 0.5 expected by chance
        certain, doubtful = privacy.leaks([*noise, *short.values(), *short.values()], short)
        self.assertEqual((len(certain), len(doubtful)), (0, 1))
        certain, doubtful = privacy.leaks([*noise, *(8 * [*short.values()])], short)
        self.assertEqual((len(certain), len(doubtful)), (1, 0))

    def test_one_text_match_is_certain(self):
        certain, doubtful = privacy.leaks([b"\x00" * 1000] * 3000 + [OTHER.encode()], PATTERNS)
        self.assertEqual((len(certain), len(doubtful)), (1, 0))


class JudgeTest(unittest.TestCase):
    def judge(self, relay, other_name="Quetzal"):
        with redirect_stdout(io.StringIO()), patch.object(privacy, "this_pc", lambda: privacy.as_text("PC name", "TESTPC-01")):
            return privacy.judge("A", relay, OTHER, other_name)

    def test_clean_traffic_passes(self):
        self.assertEqual(self.judge(traffic(packed(b"Quetzal1", 5), sent=[b"Axolotl"])), ([], []))

    def test_without_the_other_name_nothing_is_proved(self):
        problems, unsure = self.judge(traffic(b"nothing here"))
        self.assertEqual((len(problems), len(unsure)), (0, 1))

    def test_a_player_who_was_refused_needs_no_name(self):
        self.assertEqual(self.judge(traffic(b"nothing here"), other_name=""), ([], []))
        problems, _ = self.judge(traffic(packed(OTHER.encode(), 2)), other_name="")
        self.assertEqual(len(problems), 1)

    def test_an_address_is_a_failure(self):
        problems, _ = self.judge(traffic(b"Quetzal1", packed(OTHER.encode(), 6)))
        self.assertEqual(len(problems), 1)

    def test_the_pc_name_is_a_failure_in_both_directions(self):
        problems, _ = self.judge(traffic(b"Quetzal1", b"TESTPC-01", sent=[packed(b"TESTPC-01", 1)]))
        self.assertEqual([p.split(" ")[1] for p in problems], ["received", "sent"])


class RelayTest(unittest.TestCase):
    def test_the_host_sees_the_address_of_the_relay_and_both_directions_are_kept(self):
        with (socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as host, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as client):
            host.bind(("127.0.0.1", 0))
            host.settimeout(5)
            client.settimeout(5)
            relay = privacy.Relay(OTHER, host.getsockname())
            relay.start()
            try:
                client.sendto(b"hello", ("127.0.0.1", relay.port))
                data, seen = host.recvfrom(100)
                self.assertEqual((data, seen[0]), (b"hello", OTHER))
                host.sendto(b"welcome", seen)
                self.assertEqual(client.recvfrom(100)[0], b"welcome")
            finally:
                relay.stop()
            self.assertEqual((relay.to_host, relay.to_client), ([b"hello"], [b"welcome"]))


if __name__ == "__main__":
    unittest.main()

"""SYNTHETIC tests of career_file.py: every Career.txt is made here, in temporary folders, none comes from a player.

  python -B -m unittest -v test_career_file
"""
import contextlib
import hashlib
import io
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import career_file
from career_file import MAX_BYTES, MAX_COUNTERS, career_erased, career_so_far, checked_career, saved_career

HEADER = "RIXE-CAREER 1\n"


def sealed(body: str) -> bytes:
    """A text with a right checksum, whatever it says."""
    return (body + "SHA256 " + hashlib.sha256(body.encode()).hexdigest() + "\n").encode()


def career_bytes(counters: dict[str, int]) -> bytes:
    """What the game writes: format v1, counters sorted by name. Also used by the tests of the tools."""
    return sealed(HEADER + "".join(f"c\t{name}\t{value}\n" for name, value in sorted(counters.items())))


class CareerFile(unittest.TestCase):
    COUNTERS = {"xp": 110, "kills": 1, "matches_played": 1}

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.file = Path(folder.name) / "Career.txt"

    def read(self, content: bytes) -> dict[str, int]:
        self.file.write_bytes(content)
        return checked_career(self.file)

    def refused(self, content: bytes, why: str) -> None:
        self.file.write_bytes(content)
        with self.assertRaisesRegex(ValueError, why):
            checked_career(self.file)
        with self.assertRaisesRegex(ValueError, why):
            saved_career(self.file)
        self.assertEqual(career_so_far(self.file), {})
        with contextlib.redirect_stdout(io.StringIO()) as said:
            self.assertFalse(career_erased(self.file))
        self.assertIn("career not erased", said.getvalue())

    def test_valid(self):
        self.assertEqual(self.read(career_bytes(self.COUNTERS)), self.COUNTERS)
        self.assertEqual(saved_career(self.file), self.COUNTERS)
        self.assertEqual(career_so_far(self.file), self.COUNTERS)
        self.assertFalse(career_erased(self.file))

    def test_known_bytes(self):
        """A digest made by sha256sum, so that the writer of these tests is not its own judge."""
        self.assertEqual(self.read(HEADER.encode() + b"SHA256 63c0429e8b769a9247a47f6c33ba9be85ca9c7d4ab93668aef43b747492c4855\n"), {})

    def test_reading_changes_nothing(self):
        content = career_bytes(self.COUNTERS)
        self.read(content)
        saved_career(self.file), career_so_far(self.file), career_erased(self.file)
        self.assertEqual([(p.name, p.read_bytes()) for p in self.file.parent.iterdir()], [("Career.txt", content)])

    def test_checksum_in_capitals_bom_and_no_last_newline(self):
        body, _, digest = career_bytes(self.COUNTERS).rpartition(b"SHA256 ")
        for content in (body + b"SHA256 " + digest.upper(), body + b"SHA256 " + digest.strip(), b"\xef\xbb\xbf" + body + b"SHA256 " + digest):
            self.assertEqual(self.read(content), self.COUNTERS)

    def test_checksum(self):
        good = career_bytes(self.COUNTERS)
        body, _, digest = good.rpartition(b"SHA256 ")
        for content in (good.replace(b"xp\t110", b"xp\t111"), body, body + b"SHA256 \n", body + b"SHA256 " + b"0" * 64 + b"\n",
                        body + b"SHA256 " + digest[:63] + b"\n", good + b"c\txp\t1\n", good[:len(good) // 2], good.replace(b"\n", b"\r\n"),
                        b"", b"\n", digest):
            with self.subTest(content):
                self.refused(content, "checksum")

    def test_plain_counters_of_the_old_fixtures(self):
        self.refused(b"c\tkills\t1\nc\txp\t110\n", "checksum")

    def test_header(self):
        for header in ("", "RIXE-CAREER 0\n", "RIXE-CAREER 2\n", "RIXE-CAREER 1 \n", "RIXE-CAREER\n", "RIXE-MATCHES 1\n", "\n" + HEADER):
            with self.subTest(header):
                self.refused(sealed(header + "c\txp\t110\n"), "header")

    def test_future_formats_never_prove_an_erased_career(self):
        # Match the newly protected game-side future-header fixtures. This is a
        # portable test of the read-only verification tool, not of Unreal recovery.
        cases = (
            (b"RIXE-CAREER 2\nfuture payload", "checksum"),
            (b"RIXE-CAREER 2", "checksum"),
            (sealed("RIXE-CAREER 4294967296\nfuture payload\n"), "header"),
            ("RIXE-CAREER 2\nfuture payload".encode("utf-16"), "codec"),
            (b"RIXE-CAREER 2\n" + b"x" * MAX_BYTES, "size"),
        )
        for content, why in cases:
            with self.subTest(reason=why):
                self.refused(content, why)
                self.assertEqual(self.file.read_bytes(), content)
                self.assertEqual(list(self.file.parent.iterdir()), [self.file])

    def test_lines(self):
        for line in ("c\txp", "c\txp\t1\t2", "v\txp\t1", "C\txp\t1", "c xp 1", "", "c\t\t1", "c\txp\t", "c\tx p\t1", "c\txp\u00e9\t1",
                     "c\txp\t-1", "c\txp\t+1", "c\txp\t1.0", "c\txp\t 1", "c\txp\tmany", "c\txp\t\u0661", "c\txp\t1\r",
                     "c\txp\t1\x0bc\tkills\t2", "c\txp\t1\u2028c\tkills\t2"):
            with self.subTest(line):
                self.refused(sealed(HEADER + line + "\n"), "invalid")

    def test_duplicate(self):
        self.refused(sealed(HEADER + "c\txp\t100\nc\txp\t200\n"), "duplicate")
        self.refused(sealed(HEADER + "c\txp\t100\nc\txp\t100\n"), "duplicate")

    def test_bounds(self):
        most = {"n" * 48: 10**18 - 1, "A_.-9": 0}
        self.assertEqual(self.read(career_bytes(most)), most)
        self.refused(career_bytes({"n" * 49: 1}), "invalid")
        self.refused(career_bytes({"xp": 10**18}), "invalid")
        full = {f"n{i}": i for i in range(MAX_COUNTERS)}
        self.assertEqual(self.read(career_bytes(full)), full)
        self.refused(career_bytes(full | {"one_more": 1}), "limit")

    def test_size(self):
        good = career_bytes(self.COUNTERS)
        # Spaces after the checksum are the only way to a valid file of this size: the longest counters stay far below.
        self.assertEqual(self.read(good + b" " * (MAX_BYTES - len(good))), self.COUNTERS)
        self.refused(good + b" " * (MAX_BYTES - len(good) + 1), "size")

    def test_not_utf8(self):
        self.refused(b"\xff\xfe\x00", "codec")

    def test_missing_is_empty_but_not_checked(self):
        self.assertEqual((saved_career(self.file), career_so_far(self.file)), ({}, {}))
        with self.assertRaises(FileNotFoundError):
            checked_career(self.file)

    def test_erased(self):
        self.assertTrue(career_erased(self.file))
        self.file.write_bytes(career_bytes({}))
        self.assertTrue(career_erased(self.file))
        self.file.write_bytes(career_bytes({"xp": 0}))
        self.assertFalse(career_erased(self.file))
        self.assertFalse(career_erased(self.file.parent / "no such folder" / "Career.txt"))

    def test_unreadable_is_not_missing(self):
        self.file.write_bytes(career_bytes(self.COUNTERS))
        with mock.patch.object(career_file, "checked_career", side_effect=PermissionError("locked")):
            with self.assertRaises(PermissionError):
                saved_career(self.file)
            self.assertEqual(career_so_far(self.file), {})
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertFalse(career_erased(self.file))


if __name__ == "__main__":
    unittest.main()

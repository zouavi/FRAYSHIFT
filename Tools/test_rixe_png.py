import unittest
from pathlib import Path
import tempfile
import zlib
import struct

from rixe_png import write_rgba_png, read_generated_rgba_png


def chunk(kind, payload):
    return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload))


def sample_png(raw, header=None):
    if header is None:
        header = struct.pack(">IIBBBBB", 2, 1, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")


class GeneratedPNGTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.path = Path(self.temp.name) / "scope.png"

    def test_roundtrip(self):
        rgba = bytes(range(16))
        write_rgba_png(self.path, 2, 2, rgba)
        self.assertEqual(read_generated_rgba_png(self.path, 2, 2), rgba)

    def test_wrong_input_size(self):
        with self.assertRaises(ValueError):
            write_rgba_png(self.path, 2, 1, b"")
        with self.assertRaises(ValueError):
            write_rgba_png(self.path, 0, 1, b"")

    def test_reject_crc_and_trailing(self):
        good = sample_png(b"\0" + bytes(range(8)))
        for broken in (good[:-1], good[:-1] + bytes([good[-1] ^ 1]), good + b"x"):
            self.path.write_bytes(broken)
            with self.assertRaises(ValueError):
                read_generated_rgba_png(self.path, 2, 1)

    def test_reject_bad_format_and_dimensions(self):
        self.path.write_bytes(sample_png(b"\0" + bytes(range(8)), struct.pack(">IIBBBBB", 2, 1, 8, 2, 0, 0, 0)))
        with self.assertRaises(ValueError):
            read_generated_rgba_png(self.path, 2, 1)
        self.path.write_bytes(sample_png(b"\0" + bytes(range(8))))
        with self.assertRaises(ValueError):
            read_generated_rgba_png(self.path, 3, 1)

    def test_reject_wrong_scanline_length_and_filter(self):
        for raw in (b"\0" + b"x" * 7, b"\0" + b"x" * 100000, b"\1" + b"x" * 8):
            self.path.write_bytes(sample_png(raw))
            with self.assertRaises(ValueError):
                read_generated_rgba_png(self.path, 2, 1)

    def test_reject_extra_compressed_stream(self):
        header = struct.pack(">IIBBBBB", 2, 1, 8, 6, 0, 0, 0)
        data = zlib.compress(b"\0" + bytes(range(8))) + zlib.compress(b"extra")
        self.path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", data) + chunk(b"IEND", b""))
        with self.assertRaises(ValueError):
            read_generated_rgba_png(self.path, 2, 1)


if __name__ == "__main__":
    unittest.main()

"""Small PNG codec for our own generated 8-bit RGBA texture only.

The writer emits three chunks and unfiltered, non-interlaced scanlines.
The reader is intentionally not a general PNG decoder: it verifies exactly
that format, known dimensions, CRCs and bounded decompression.
"""
from pathlib import Path
import struct
import zlib

_SIGNATURE = b"\x89PNG\r\n\x1a\n"


def _chunk(kind: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def _header(width: int, height: int) -> bytes:
    if not (0 < width <= 8192 and 0 < height <= 8192 and width * height <= 8192 * 1024):
        raise ValueError("invalid generated texture dimensions")
    return struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)


def write_rgba_png(path: Path, width: int, height: int, pixels: bytes) -> None:
    header = _header(width, height)
    stride = width * 4
    if len(pixels) != stride * height:
        raise ValueError("incorrect RGBA byte count")
    rows = b"".join(b"\0" + pixels[i:i + stride] for i in range(0, len(pixels), stride))
    Path(path).write_bytes(
        _SIGNATURE + _chunk(b"IHDR", header) + _chunk(b"IDAT", zlib.compress(rows, 9)) + _chunk(b"IEND", b"")
    )


def read_generated_rgba_png(path: Path, width: int, height: int) -> bytes:
    expected_header = _header(width, height)
    stride = width * 4
    expected_raw = (stride + 1) * height
    # zlib's worst-case overhead is much smaller than this margin. Read a
    # bounded amount, and never inflate beyond the exact expected dimensions.
    limit = expected_raw + 1024 * 1024
    with Path(path).open("rb") as stream:
        png = stream.read(limit + 1)
    if len(png) > limit or not png.startswith(_SIGNATURE):
        raise ValueError("invalid or oversized PNG")
    pos = len(_SIGNATURE)

    def chunk(expected: bytes) -> bytes:
        nonlocal pos
        if pos + 12 > len(png):
            raise ValueError("truncated PNG chunk")
        length, kind = struct.unpack_from(">I4s", png, pos)
        end = pos + 8 + length
        if kind != expected or end + 4 > len(png):
            raise ValueError("unexpected or truncated PNG chunk")
        data = png[pos + 8:end]
        crc, = struct.unpack_from(">I", png, end)
        if zlib.crc32(kind + data) != crc:
            raise ValueError("PNG CRC mismatch")
        pos = end + 4
        return data

    if chunk(b"IHDR") != expected_header:
        raise ValueError("unexpected RGBA PNG dimensions or format")
    compressed = chunk(b"IDAT")
    if chunk(b"IEND") or pos != len(png):
        raise ValueError("unexpected PNG end")
    decoder = zlib.decompressobj()
    raw = decoder.decompress(compressed, expected_raw + 1)
    if len(raw) != expected_raw or not decoder.eof or decoder.unused_data or decoder.unconsumed_tail:
        raise ValueError("unexpected PNG scanline size or compressed stream")
    rows = [raw[i:i + stride + 1] for i in range(0, len(raw), stride + 1)]
    if any(row[0] != 0 for row in rows):
        raise ValueError("unsupported PNG row filter")
    return b"".join(row[1:] for row in rows)

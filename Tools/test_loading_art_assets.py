"""Portable inspection of the owner-approved loading art derivatives."""
import hashlib
import json
from pathlib import Path
import struct
import unittest
from release.audit_pak_provenance import loading_art_records

ROOT = Path(__file__).resolve().parents[1]


def jpeg_dimensions_and_private_metadata(payload):
    """Strict inspect baseline JPEG marker headers before the entropy-coded scan."""
    if not payload.startswith(b"\xff\xd8") or not payload.endswith(b"\xff\xd9"):
        raise ValueError("not a complete JPEG")
    offset = 2
    dimensions = None
    while offset < len(payload):
        if payload[offset] != 255:
            raise ValueError("bad JPEG header")
        offset += 1
        while offset < len(payload) and payload[offset] == 255:
            offset += 1
        marker = payload[offset]
        offset += 1
        if offset + 2 > len(payload):
            raise ValueError("truncated header")
        segment_length = struct.unpack_from(">H", payload, offset)[0]
        if segment_length < 2 or offset + segment_length > len(payload):
            raise ValueError("bad JPEG segment")
        segment = payload[offset + 2:offset + segment_length]
        if marker == 0xDA:
            if dimensions is None:
                raise ValueError("missing frame header")
            return dimensions
        if marker == 0xC0:
            if len(segment) < 6 or segment[0] != 8 or segment[5] != 3:
                raise ValueError("unexpected frame")
            h, w = struct.unpack_from(">HH", segment, 1)
            dimensions = (w, h)
        if marker == 0xFE or 0xE1 <= marker <= 0xEF:
            raise ValueError("private metadata marker")
        if marker == 0xE0 and not segment.startswith(b"JFIF\0"):
            raise ValueError("unexpected APP0 marker")
        offset += segment_length
    raise ValueError("missing scan")


class LoadingArtAssets(unittest.TestCase):
    def test_exact_derivatives_dimensions_and_metadata(self):
        manifest = json.loads((ROOT / 'ASSET_PROVENANCE_MANIFEST.json').read_text(encoding='utf-8-sig'))
        records = loading_art_records(manifest)
        self.assertEqual(len(records), 3)
        self.assertEqual({p.relative_to(ROOT).as_posix() for p in (ROOT / 'Content/Slate/Loading').iterdir()},
                         {record['path'] for record in records.values()})
        src = (ROOT / 'Source/fps/Private/RixeLoadingScreenSubsystem.cpp').read_text(encoding='utf-8')
        for record in records.values():
            path = ROOT / record['path']
            payload = path.read_bytes()
            self.assertEqual(len(payload), record['bytes'])
            self.assertEqual(hashlib.sha256(payload).hexdigest(), record['sha256'])
            self.assertEqual(hashlib.sha1(payload).hexdigest(), record['runtime_sha1'])
            self.assertEqual(jpeg_dimensions_and_private_metadata(payload), (1600, 900))
            self.assertIn(f'TEXT("{path.name}"),{record["bytes"]},TEXT("{record["runtime_sha1"]}")', src)
            self.assertNotEqual(record['sha256'], manifest['loading_art']['sources'][record['source']]['sha256'])

    def test_metadata_injection_is_refused(self):
        payload = (ROOT / 'Content/Slate/Loading/Arena-Ultra.jpg').read_bytes()
        for marker in (0xE1, 0xE2, 0xED, 0xFE):
            tagged = payload[:2] + bytes([255, marker, 0, 5]) + b'foo' + payload[2:]
            with self.assertRaises(ValueError):
                jpeg_dimensions_and_private_metadata(tagged)
        with self.assertRaises(ValueError):
            jpeg_dimensions_and_private_metadata(payload[:-2])


if __name__ == '__main__':
    unittest.main()

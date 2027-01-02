"""Windows ignores case in paths: scan() must report C:/uSeRs/... too. Fictional data, in memory only.

Run: python -B -m unittest test_scan_mixedcase
"""
import hashlib
from io import BytesIO
from itertools import product
import unittest

import verify_release_contents as v

PATH = "Windows user path"
# The 32 ways to write the word, all of them the same folder for Windows.
CASES = ["".join(letters) for letters in product(*((c, c.upper()) for c in "users"))]


def kinds(data):
    return v.scan(BytesIO(data))[0]


def encodings(text):
    """8-bit text, then UTF-16 LE at an even and at an odd offset."""
    wide = text.encode("utf-16-le")
    return {"utf-8": text.encode(), "utf-16 even": wide, "utf-16 odd": b"z" + wide}


class MixedCase(unittest.TestCase):
    def test_every_case_and_encoding(self):
        for word in CASES:
            for sep in ("/", "\\", "\\\\"):
                text = sep.join(("C:", word, "FictionalUser", "file.txt"))
                for name, data in encodings(text).items():
                    with self.subTest(text=text, encoding=name):
                        self.assertEqual(kinds(data), {PATH})

    def test_path_at_end_of_file(self):
        for name, data in encodings("c:\\uSeRs\\FictionalUser").items():
            with self.subTest(encoding=name):
                self.assertEqual(kinds(data), {PATH})

    def test_path_across_two_chunks(self):
        for name, data in encodings("C:/uSeRs/FictionalUser/file.txt").items():
            for before in range(v.CHUNK - len(data) - 1, v.CHUNK + 2):
                with self.subTest(encoding=name, before=before):
                    self.assertEqual(kinds(b"." * before + data), {PATH})

    def test_neutral_accounts_stay_accepted(self):
        for word in ("Users", "users", "USERS", "uSeRs"):
            for user in sorted(v.NEUTRAL_USERS):
                for account in (user.decode(), user.decode().upper(), user.decode().title()):
                    for name, data in encodings(f"C:/{word}/{account}/file.txt").items():
                        with self.subTest(word=word, account=account, encoding=name):
                            self.assertEqual(kinds(data), set())

    def test_neutral_account_does_not_hide_another_one(self):
        for name, data in encodings("C:/uSeRs/Public/a C:/uSeRs/FictionalUser/b").items():
            with self.subTest(encoding=name):
                self.assertEqual(kinds(data), {PATH})

    def test_other_text_stays_accepted(self):
        for text in ("uSeRs", "10 uSeRs online", "/uSeRs/FictionalUser/file.txt", "C:/uSeR/FictionalUser/file.txt",
                     "C:/uSeRsX/FictionalUser/file.txt", "C:/Games/FictionalUser/file.txt"):
            for name, data in encodings(text).items():
                with self.subTest(text=text, encoding=name):
                    self.assertEqual(kinds(data), set())

    def test_secrets_unchanged(self):
        # Built from pieces so that this file itself holds nothing that looks like a secret.
        secrets = {"GitHub token": "gh" + "p_" + "A" * 36, "AWS key": "AK" + "IA" + "A" * 16,
                   "private key": "-----BEGIN " + "PRIVATE KEY-----\nAAAA"}
        for kind, text in secrets.items():
            for name, data in encodings(text).items():
                with self.subTest(kind=kind, encoding=name):
                    self.assertEqual(kinds(data), {kind})
            with self.subTest(kind=kind, with_path=True):
                self.assertEqual(kinds(f"C:/uSeRs/FictionalUser/x {text}".encode()), {kind, PATH})
        # Unlike paths, these formats are case-sensitive.
        for text in (secrets["GitHub token"].replace("gh", "GH"), secrets["AWS key"].lower()):
            self.assertEqual(kinds(text.encode()), set())

    def test_other_results_unchanged(self):
        data = b"C:/uSeRs/FictionalUser/x library/std/src/ VCRUNTIME140.dll"
        self.assertEqual(v.scan(BytesIO(data)), ({PATH}, True, True, hashlib.sha256(data).hexdigest()))
        self.assertEqual(v.scan(BytesIO(b"")), (set(), False, False, hashlib.sha256(b"").hexdigest()))


if __name__ == "__main__":
    unittest.main()

"""Portable checks of the readings of packaged_restore_test.py (no game needed)."""
import base64
import hashlib
import tempfile
import unittest
from pathlib import Path

import packaged_restore_test as restore

LOG = """\
[x]LogRixeGraphics: Graphics: Qualité élevée (saved choice), 0 saved configuration(s)
[x]LogRixeTest: rixe.test.chat /profil pseudo: Votre pseudonyme : ProfilUn
[x]LogRixeTest: rixe.test.chat /profil liste: Amis (1) : AmiCommun
[x]LogRixeTest: rixe.test.chat /profil stats: Progression : matches_played=1, xp=100
[x]LogRixeTest: rixe.test.fov: value 100.00, no view
[x]LogRixeTest: rixe.test.keys: Reload E done
[x]LogRixeTest: rixe.test.keys: shown 1, shared [Interact Reload], changed [Reload], box [E], note [Touches partagées | E : deux actions]
"""


class Readings(unittest.TestCase):
    def test_reads_what_the_game_says(self):
        self.assertEqual(restore.readings(LOG), {
            "pseudonym": "Votre pseudonyme : ProfilUn", "friends": "Amis (1) : AmiCommun",
            "statistics": "Progression : matches_played=1, xp=100", "graphics": f"{restore.PRESET_NAME} saved choice", "view": "100.00",
            "keys": ("Interact Reload", "Reload", "Touches partagées | E : deux actions")})

    def test_nothing_said_is_not_a_reading(self):
        self.assertEqual(set(restore.readings("").values()), {None})

    def test_a_hidden_keys_tab_is_not_a_reading(self):
        self.assertEqual(restore.keys(LOG.replace("shown 1", "shown 0")), [])

    def test_answers_keep_their_order_and_their_command(self):
        log = ("rixe.test.chat /profil restaurer bad-one C:/a/x.rixe: Chiffrement en cours\n"
               "rixe.test.chat /profil restaurer good-one C:/a/x.rixe: Une operation est en cours\n"
               "rixe.test.chat /profil restaurer good-one C:/a/x.rixe: Chiffrement en cours\n")
        self.assertEqual(restore.answers(log, "/profil restaurer good-one C:/a/x.rixe"), ["Une operation est en cours", "Chiffrement en cours"])
        self.assertEqual(restore.answers(log, "/profil restaurer bad-one C:/a/x.rixe"), ["Chiffrement en cours"])


class Backup(unittest.TestCase):
    RANDOM = b"".join(hashlib.sha256(bytes([i])).digest() for i in range(32))

    @staticmethod
    def seal(raw: bytes) -> str:
        return restore.SEALED + base64.b64encode(raw).decode()

    def test_random_bytes_are_sealed(self):
        self.assertTrue(restore.is_sealed(self.seal(self.RANDOM), b"a file"))

    def test_clear_text_is_seen(self):
        for clear in (restore.NAME.encode(), b"matches_played", b"a file", base64.b64encode(b"a file")):
            self.assertFalse(restore.is_sealed(self.seal(self.RANDOM + clear), b"a file"), clear)
        self.assertFalse(restore.is_sealed(self.seal(b"#v1;" * 256)), "a text that repeats itself")
        self.assertFalse(restore.is_sealed(self.seal(self.RANDOM[:100])), "too short to say")
        self.assertFalse(restore.is_sealed(self.seal(self.RANDOM), b""), "a file that is missing or empty was not looked for")
        self.assertFalse(restore.is_sealed(self.seal(self.RANDOM)[:-3]), "not base64")
        self.assertFalse(restore.is_sealed("RIXE1;" + base64.b64encode(self.RANDOM).decode()), "a readable code")

    def test_a_cut_backup_stays_well_formed(self):
        whole = self.seal(self.RANDOM)
        for size in range(len(whole) - 8, len(whole)):
            cut = restore.cut_short(whole[:size])
            self.assertTrue(whole.startswith(cut) and 0 < len(cut) < size)
            self.assertLess(len(base64.b64decode(cut[len(restore.SEALED):], validate=True)), len(self.RANDOM))


class Files(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.saved = Path(folder.name)
        self.local = self.saved / "RixeLocal"
        self.local.mkdir()

    def write(self, name: str, content: str) -> None:
        (self.local / name).write_text(content, encoding="utf-8")

    def test_career_counters(self):
        self.write("Career.txt", "v\t1\nc\tmatches_played\t2\nc\txp\t200\n")
        self.assertEqual(restore.career(self.saved), {"matches_played": 2, "xp": 200})

    def test_missing_files_are_empty(self):
        self.assertEqual((restore.career(self.saved), restore.friends(self.saved), restore.graphics(self.saved)), ({}, set(), {}))
        self.assertEqual(restore.digest(self.local / "Profile.txt"), "")

    def test_snapshot_sees_a_change_a_new_file_and_nothing_else(self):
        self.write("Pseudonym.txt", "A")
        before = restore.snapshot(self.saved)
        self.assertEqual(restore.snapshot(self.saved), before)
        self.write("Pseudonym.txt", "B")
        self.assertNotEqual(restore.snapshot(self.saved), before)
        self.write("Pseudonym.txt", "A")
        self.write("Profile.before-import-20261223-120000.txt", "")
        self.assertNotEqual(restore.snapshot(self.saved), before)

    def test_kept_aside_wants_each_previous_file_once_and_unchanged(self):
        for name in ("Profile", "Friends", "Pseudonym"):
            self.write(f"{name}.txt", f"old {name}")
        before = restore.snapshot(self.saved)
        self.assertFalse(restore.kept_aside(self.saved, before))
        self.write("Profile.before-import-1.txt", "old Profile")
        self.write("Friends.before-import-1.txt", "old Friends")
        self.assertFalse(restore.kept_aside(self.saved, before), "the pseudonym is missing")
        self.write("Pseudonym.txt.bak", "old Pseudonym")
        self.assertTrue(restore.kept_aside(self.saved, before))
        self.write("Friends.before-import-1.txt", "new Friends")
        self.assertFalse(restore.kept_aside(self.saved, before), "not the previous content")
        self.write("Friends.before-import-1.txt", "old Friends")
        self.write("Friends.before-import-2.txt", "old Friends")
        self.assertFalse(restore.kept_aside(self.saved, before), "a refused restore wrote too")

    def test_identifiers_of_the_profile_and_of_its_copies(self):
        self.write("Profile.txt", "0" * 31 + "a\n")
        self.write("Profile.before-import-1.txt", "0" * 31 + "b\n")
        self.write("Friends.txt", "0" * 31 + "c\n")
        self.assertEqual(restore.identifiers(self.saved), {"0" * 31 + "a", "0" * 31 + "b"})

    def test_a_word_left_behind_is_found_in_a_text_a_save_and_a_name(self):
        self.write("Pseudonym.txt", "ProfilNeuf")
        self.assertEqual(restore.left_behind(self.saved, "ProfilUn"), [])
        (self.local / "Pseudonym.txt.bak").write_bytes(b"\x00\xffProfilUn")
        (self.saved / "a.sav").write_bytes("xProfilUn".encode("utf-16-le"))
        (self.saved / "ProfilUn.log").write_bytes(b"")
        self.assertEqual(restore.left_behind(self.saved, "Autre", "ProfilUn"), ["ProfilUn.log", "RixeLocal/Pseudonym.txt.bak", "a.sav"])

    def test_nothing_known_before_is_not_kept(self):
        self.assertFalse(restore.kept_aside(self.saved, {}))


if __name__ == "__main__":
    unittest.main()

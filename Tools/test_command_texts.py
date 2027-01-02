"""Tests of the answers of the typed commands (RixeCommandTexts) in four languages, with invented data.

They read the sources only: they do not prove that the C++ compiles or what the game shows.
"""
import re
import unittest
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[1] / "Source/fps/Private"
LANGUAGES = ("en", "fr", "zh-Hans", "ja")
USERS = ("RixeLocalProfileSubsystem.cpp", "RixeSafetySubsystem.cpp", "RixePrivateCodeSubsystem.cpp")
CELL = re.compile(r'TEXT\("([^"]*)"\)')
USE = re.compile(r'RixeCommandTexts::Get\(TEXT\("([^"]+)"\)\)')
KANA = re.compile("[\u3040-\u30ff]")
HAN = re.compile("[\u4e00-\u9fff]")
ACCENT = re.compile("[\u00c0-\u00ff]")
# Typed by the player and read by the game: never translated.
COMMANDS = re.compile(r"/block|/join|/profil(?: (?:menu|pseudo|ajouter|retirer|importer-chiffre|exporter-chiffre|importer|dossier aucun|dossier"
                      r"|restaurer|effacer confirmer)(?![a-z-]))?")
HELP = ["/profil menu", "pseudo", "code", "ajouter", "retirer", "liste", "stats", "exporter", "importer", "exporter-chiffre",
        "importer-chiffre", "dossier", "sauvegarder", "restaurer", "effacer confirmer"]
TECHNICAL = re.compile(r"\{\d+\}|\bCODE\b|\d+(?:\.\d+){3}(?::\d+)?|[|~\[\]]", re.A)
# The same in every language would be a forgotten translation, except in the list of commands (EN and JA).
SAME_EN_JA = {"Profile.Help"}
# The French shown before this table, which stays the same.
OLD_FRENCH = {
    "Invite.BadAddress": "Adresse invalide : attendu par exemple 203.0.113.5 ou 203.0.113.5:7777.",
    "Join.Usage": "Usage : /join CODE",
    "Block.Usage": "Usage : /block nom",
    "Profile.NoPseudonym": "Aucun pseudonyme choisi. Usage : /profil pseudo NOM",
    "Profile.Pseudonym": "Votre pseudonyme : {0}",
    "Profile.AddUsage": "Usage : /profil ajouter NOM~CODE",
    "Profile.FriendRemoved": "Ami retiré.",
    "Profile.RemoveUsage": "Usage : /profil retirer NOM (ami introuvable ou nom manquant).",
    "Profile.ImportUsage": "Usage : /profil importer CODE (remplace votre identifiant et vos amis).",
    "Profile.Progress": "Progression : ",
    "Profile.EncryptedExportUsage": "Usage : /profil exporter-chiffre MOTDEPASSE (au moins {0} caractères, sans espace).",
    "Profile.EncryptedImportUsage": "Usage : /profil importer-chiffre MOTDEPASSE CODE (remplace votre identifiant et vos amis).",
    "Profile.NoFolder": "Aucun dossier de sauvegarde. Usage : /profil dossier CHEMIN (ou /profil dossier aucun).",
    "Profile.Folder": "Dossier de sauvegarde : {0}",
    "Profile.RestoreUsage": "Usage : /profil restaurer MOTDEPASSE [FICHIER] (sans fichier : la plus récente du dossier ; "
                            "remplace identifiant, amis et progression).",
    "Profile.EraseWarning": "Efface sur ce PC toutes vos données de jeu : identifiant, amis, progression, joueurs bloqués, "
                            "réglages, viseur, journaux et rapports de plantage (pas les sauvegardes de votre dossier externe "
                            "ni les codes copiés ailleurs). Tapez /profil effacer confirmer pour valider.",
    "Profile.Help": "/profil menu | pseudo NOM | code | ajouter NOM~CODE | retirer NOM | liste | stats | exporter | "
                    "importer CODE | exporter-chiffre MOTDEPASSE | importer-chiffre MOTDEPASSE CODE | dossier CHEMIN | "
                    "sauvegarder MOTDEPASSE | restaurer MOTDEPASSE [FICHIER] | effacer confirmer",
}


def read(name):
    return (SOURCE / name).read_text(encoding="utf-8")


def table():
    body = re.search(r"CommandTexts\[\]\[5\] =\s*\{(.*?)\n\t\};", read("RixeCommandTexts.cpp"), re.S).group(1)
    rows = [CELL.findall(line) for line in body.splitlines() if line.strip().startswith("{ TEXT(")]
    return {row[0]: dict(zip(LANGUAGES, row[1:])) for row in rows if len(row) == 5}, len(rows)


class CommandTexts(unittest.TestCase):
    def setUp(self):
        self.texts, self.rows = table()

    def test_table_is_complete(self):
        self.assertEqual(len(self.texts), self.rows)
        self.assertEqual(set(self.texts), set(OLD_FRENCH))
        for key, row in self.texts.items():
            for language in LANGUAGES:
                self.assertTrue(row[language].strip(), (key, language))

    def test_french_did_not_change(self):
        self.assertEqual({key: row["fr"] for key, row in self.texts.items()}, OLD_FRENCH)

    def test_commands_and_values_are_the_same_in_every_language(self):
        for key, row in self.texts.items():
            for language in LANGUAGES:
                for pattern in (COMMANDS, TECHNICAL):
                    self.assertEqual(pattern.findall(row[language]), pattern.findall(row["fr"]), (key, language))
            for usage in ("Usage", "NoFolder", "Warning"):
                if key.endswith(usage):
                    self.assertTrue(COMMANDS.search(row["fr"]), key)
        for language in LANGUAGES:
            parts = self.texts["Profile.Help"][language].split(" | ")
            self.assertEqual([re.match(r"/?[a-z-]+(?: [a-z]+)?", part).group() for part in parts], HELP, language)

    def test_each_column_is_in_its_language(self):
        for key, row in self.texts.items():
            self.assertTrue(row["en"].isascii(), key)
            self.assertFalse(KANA.search(row["zh-Hans"]), key)
            self.assertTrue(HAN.search(row["zh-Hans"]), key)
            self.assertFalse(ACCENT.search(row["zh-Hans"] + row["ja"]), key)
            if key not in SAME_EN_JA:
                self.assertTrue(HAN.search(row["ja"]) or KANA.search(row["ja"]), key)
                self.assertEqual(len(set(row.values())), 4, key)

    def test_filled_with_invented_values(self):
        for key, value in (("Profile.Pseudonym", "Essai"), ("Profile.Folder", "X:/Essai"), ("Profile.EncryptedExportUsage", "99")):
            for language in LANGUAGES:
                text = self.texts[key][language].replace("{0}", value)
                self.assertIn(value, text)
                self.assertNotIn("{", text)

    def test_the_game_uses_every_text_and_only_these(self):
        used = [key for name in USERS for key in USE.findall(read(name))]
        self.assertEqual(sorted(used), sorted(self.texts))

    def test_no_french_literal_left_outside_the_catalogue(self):
        code = "\n".join(read(name) for name in USERS)
        for key, text in OLD_FRENCH.items():
            start = text.split("{0}")[0]
            self.assertNotIn(f'TEXT("{start}', code, key)

    def test_filled_texts_are_formatted(self):
        code = "\n".join(read(name) for name in USERS)
        for key, row in self.texts.items():
            formatted = f'FString::Format(RixeCommandTexts::Get(TEXT("{key}")), {{' in code
            self.assertEqual(formatted, "{0}" in row["fr"], key)


class LanguagesOfTheUnrealTest(unittest.TestCase):
    """The Unreal test RIXE.CommandTexts.Languages writes its expected texts itself: they must be those of the table."""

    def setUp(self):
        self.texts, _ = table()
        self.code = read("RixeCommandTextsTests.cpp")
        cases = re.search(r"const FCase Cases\[\] =\s*\{(.*?)\n\t\};", self.code, re.S).group(1)
        self.cases = [CELL.findall(line) for line in cases.splitlines() if line.strip().startswith("{ TEXT(")]

    def test_expected_texts_are_those_of_the_table(self):
        self.assertEqual([case[0] for case in self.cases], list(LANGUAGES))
        for language, join, profile, name in self.cases:
            self.assertEqual(join, self.texts["Join.Usage"][language])
            self.assertEqual(profile, self.texts["Profile.AddUsage"][language])
            self.assertEqual(name, self.texts["Profile.Pseudonym"][language].replace("{0}", "Essai-1"))

    def test_join_usage_is_the_only_text_moved_in_the_join_command(self):
        code = read("RixePrivateCodeSubsystem.cpp")
        start = code.index('if (Cmd == TEXT("/join"))')
        branch = code[start:code.index("\n\t}", start)]
        self.assertEqual(USE.findall(branch), ["Join.Usage"])
        self.assertRegex(branch, r'if \(Parts\.Num\(\) < 2\)\s*\{\s*OutNote = RixeCommandTexts::Get\(TEXT\("Join\.Usage"\)\);\s*return true;')


if __name__ == "__main__":
    unittest.main()

import json
from pathlib import Path
import tempfile
import unittest

import localization_inventory as loc


class LocalizationInventoryTests(unittest.TestCase):
    def test_literal_macros_ignore_comments_and_strings(self):
        code = '''#define LOCTEXT_NAMESPACE "Panel"
// LOCTEXT("Ignored", "No")
/* NSLOCTEXT("Ignored", "No", "No") */
a = LOCTEXT("Title", "Deux " "mots"); b = NSLOCTEXT("Other", "Save", "Écrire");
c = FText::FromString(TEXT("Prêt")); d = FText::FromString(variable);
#undef LOCTEXT_NAMESPACE
'''
        keys, unresolved, hardcoded, calls = loc.scan(code)
        self.assertEqual(keys, [("Panel", "Title", "Deux mots", 4), ("Other", "Save", "Écrire", 4)])
        self.assertEqual(unresolved, [])
        self.assertEqual(hardcoded, [{"line": 5, "text": "Prêt"}])
        self.assertEqual(calls, 2)

    def test_po_context_preserves_translation_and_comments(self):
        entry = '#. Translator note\n#: Source/file.cpp(1)\nmsgctxt "Menu,Title"\nmsgid "Prêt"\nmsgstr "Ready"\n'
        self.assertEqual(loc.normalize_po("#. Key:\tTitle\n" + entry), entry)
        self.assertEqual(loc.normalize_po(entry), entry)
        self.assertEqual(loc.normalize_po("#. Key: Title\n"), "#. Key: Title\n")
        with self.assertRaisesRegex(ValueError, "disagree"):
            loc.normalize_po("#. Key: Other\n" + entry)

    def test_unresolved_macro_is_reported(self):
        _, unresolved, _, _ = loc.scan('LOCTEXT("Title", "Text")\nNSLOCTEXT("N", dynamic, "Text")')
        self.assertEqual(len(unresolved), 2)

    def test_conflicting_source_rejected_and_tests_excluded(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / 'Source/fps'
            source.mkdir(parents=True)
            (source/'A.cpp').write_text('NSLOCTEXT("N", "K", "A")', encoding='utf-8')
            (source/'FeatureTests.cpp').write_text('NSLOCTEXT("N", "K", "Conflict")', encoding='utf-8')
            self.assertEqual(len(loc.build(root)['keys']), 1)
            (source/'B.cpp').write_text('NSLOCTEXT("N", "K", "B")', encoding='utf-8')
            with self.assertRaisesRegex(ValueError, 'conflicting source'):
                loc.build(root)

    def test_draft_key_and_placeholder_validation(self):
        inventory = {'keys': [{'namespace': 'N', 'text_id': 'K', 'fr_source': '{0} : prêt'}]}
        loc.validate_drafts(inventory, {'N,K': {'en': '{0}: ready', 'zh-Hans': '{0}：就绪'}})
        with self.assertRaisesRegex(ValueError, 'placeholder mismatch'):
            loc.validate_drafts(inventory, {'N,K': {'en': 'ready', 'zh-Hans': '{0}：就绪'}})
        with self.assertRaisesRegex(ValueError, 'invalid draft entry'):
            loc.validate_drafts(inventory, {'N,Unknown': {'en': 'hello', 'zh-Hans': '你好'}})

    def test_manual_unreal_targets(self):
        for name in ("FRAYSHIFT_Gather.ini", "FRAYSHIFT_Compile.ini"):
            text = (loc.ROOT / "Config/Localization" / name).read_text(encoding="utf-8")
            lines = text.splitlines()
            self.assertIn("NativeCulture=fr", lines)
            self.assertEqual([line for line in lines if line.startswith("CulturesToGenerate=")],
                             ["CulturesToGenerate=fr", "CulturesToGenerate=en", "CulturesToGenerate=zh-Hans", "CulturesToGenerate=ja"])
            self.assertIn("SourcePath=Content/Localization/FRAYSHIFT", lines)
            self.assertIn("DestinationPath=Content/Localization/FRAYSHIFT", lines)

    def test_lobby_drafts_keep_mask_and_distinct_readiness(self):
        drafts = json.loads((loc.ROOT / loc.DRAFT).read_text(encoding="utf-8"))
        for culture in ("en", "zh-Hans", "ja"):
            self.assertIn("RIXE-••••-{0}", drafts["RixeLobbyPanel,MaskedCode"][culture])
            self.assertNotEqual(drafts["RixeLobbyPanel,Ready"][culture], drafts["RixeLobbyPanel,NotReady"][culture])

    def test_repository_snapshot_and_drafts(self):
        inventory = loc.build(loc.ROOT)
        self.assertEqual(inventory, json.loads((loc.ROOT / loc.INVENTORY).read_text(encoding='utf-8')))
        loc.validate_drafts(inventory, json.loads((loc.ROOT / loc.DRAFT).read_text(encoding='utf-8')))


if __name__ == '__main__':
    unittest.main()

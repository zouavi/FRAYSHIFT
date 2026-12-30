"""Check the UE import against the C++ inventory and native asset texts."""
import json
import unittest

import localization_inventory as loc


ROOT = loc.ROOT / "Content/Localization/FRAYSHIFT"


def archive(language):
    data = json.loads((ROOT / language / "FRAYSHIFT.archive").read_bytes())
    result = {}
    for group in [data, *data.get("Subnamespaces", [])]:
        for entry in group.get("Children", []):
            key = group["Namespace"] + "," + entry["Key"]
            if key in result:
                raise ValueError(f"duplicate localization key {key}")
            result[key] = (entry["Source"]["Text"], entry["Translation"]["Text"])
    return result


class GameLocalizationTests(unittest.TestCase):
    def test_import_and_resources(self):
        native = archive("fr")
        translations = json.loads((loc.ROOT / loc.DRAFT).read_text(encoding="utf-8"))
        self.assertTrue(any(key.startswith(",") for key in native), "asset gather missing")
        self.assertGreater((ROOT / "FRAYSHIFT.locmeta").stat().st_size, 0)
        for language in ("fr", "en", "zh-Hans", "ja"):
            items = archive(language)
            self.assertEqual(items.keys(), native.keys())
            self.assertGreater((ROOT / language / "FRAYSHIFT.locres").stat().st_size, 0)
            for key, (source, text) in items.items():
                self.assertEqual(source, native[key][0], key)
                self.assertTrue(text.strip(), key)
                self.assertCountEqual(loc.PLACEHOLDER.findall(source), loc.PLACEHOLDER.findall(text), key)
                if language == "fr":
                    self.assertEqual(text, source, key)
                elif key in translations:
                    self.assertEqual(text, translations[key][language], key)
            for item in loc.build(loc.ROOT)["keys"]:
                key = item["namespace"] + "," + item["text_id"]
                self.assertEqual(items[key][0], item["fr_source"], key)
                self.assertIn(key, translations)

    def test_game_defaults(self):
        config = (loc.ROOT / "Config/DefaultGame.ini").read_text(encoding="utf-8").splitlines()
        for line in ("Language=en", "+LocalizationPaths=%GAMEDIR%Content/Localization/FRAYSHIFT",
                     "InternationalizationPreset=EFIGSCJK", "+CulturesToStage=fr", "+CulturesToStage=zh-Hans", "+CulturesToStage=ja"):
            self.assertIn(line, config)

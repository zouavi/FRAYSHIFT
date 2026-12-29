"""Offline geometry contracts for the Depot generation tools. No editor or Blender required."""
import ast
import hashlib
import json
from pathlib import Path
import unittest

TOOLS = Path(__file__).parent


def read(name):
    return (TOOLS / name).read_text(encoding="utf-8-sig")


def layout():
    # Evaluate only the pure part of the layout. Never start the editor generator.
    code = read("rixe_mapgen.py").split("def load(path):", 1)[0].replace("import unreal", "")
    scope = {}
    exec(compile(code, "rixe_mapgen.py", "exec"), scope)
    return scope


class DepotTest(unittest.TestCase):
    def test_match_layout(self):
        data = layout()
        team = data["TEAM_SIDE"]
        parts = data["SHARED"] + team + list(map(data["rotate"], team))
        original = ([{k: v for k, v in p.items() if k != "mat"} for p in parts],
                    data["SPAWNS"], data["EXITS"], [p["label"] for p in parts if p["mat"] == "team"])
        self.assertEqual(len(parts), 230)
        self.assertEqual(len(data["SPAWNS"]) * 2, 12)
        # From 3e9f900 before replacing the yard. Includes pitch, primitive, size and transforms.
        self.assertEqual(hashlib.sha256(json.dumps(original, sort_keys=True).encode()).hexdigest(),
                         "a743b63fdd79be2bffcfe56f31d5aa30c2393ad7c54ff55e44262632a7e4db56")

    def test_model_inventory(self):
        data = layout()
        models = ast.parse(read("rixe_hall_models.py"))
        table = next(n.value for n in models.body if isinstance(n, ast.Assign)
                     and getattr(n.targets[0], "id", None) == "MODELS")
        placed = {p["label"] for p in data["TEAM_SKIN"] + data["SHARED_SKIN"]}
        self.assertEqual(placed, {ast.literal_eval(k) for k in table.keys})
        self.assertEqual(len(placed), 34)
        for part in data["TEAM_SKIN"]:
            other = data["rotate"](part)
            self.assertEqual((other["x"], other["y"], other["z"]), (-part["x"], -part["y"], part["z"]))

    def test_model_quality(self):
        module = ast.parse(read("rixe_hall_import.py"))
        detail = next(ast.literal_eval(n.value) for n in module.body if isinstance(n, ast.Assign)
                      and getattr(n.targets[0], "id", None) == "DETAIL")
        # The six live Shading values are covered by RIXE.GraphicsPresets.Mapping.
        self.assertEqual([detail[q] for q in (0, 1, 2, 3, 3, 4)], [2, 2, 1, 0, 0, 0])


if __name__ == "__main__":
    unittest.main()
